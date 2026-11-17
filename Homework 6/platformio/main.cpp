#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ELEVATOR";

// pini

//shift register
constexpr gpio_num_t SR_DATA_PIN = GPIO_NUM_18;
constexpr gpio_num_t SR_LATCH_PIN = GPIO_NUM_19;
constexpr gpio_num_t SR_CLOCK_PIN = GPIO_NUM_21;
// butoane
constexpr gpio_num_t BTN_F1 = GPIO_NUM_32;
constexpr gpio_num_t BTN_F2 = GPIO_NUM_33;
constexpr gpio_num_t BTN_F3 = GPIO_NUM_25;
//leduri
constexpr gpio_num_t LED_REQ_F1 = GPIO_NUM_26;
constexpr gpio_num_t LED_REQ_F2 = GPIO_NUM_27;
constexpr gpio_num_t LED_REQ_F3 = GPIO_NUM_14;
constexpr gpio_num_t LED_MOVING = GPIO_NUM_13; 
//buzzer
constexpr gpio_num_t BUZZER_PIN = GPIO_NUM_4;

//functionare buzzer
constexpr ledc_timer_t BUZZER_TIMER = LEDC_TIMER_1;
constexpr ledc_channel_t BUZZER_CHANNEL = LEDC_CHANNEL_1;
constexpr uint32_t BUZZER_MAX_DUTY = (1U << 10) - 1;

//cele 3 cifre care pot fi afisate pe 7 segment display
constexpr uint8_t DIGIT_1 = 0b01100000;
constexpr uint8_t DIGIT_2 = 0b11011010;
constexpr uint8_t DIGIT_3 = 0b11110010;

// starile liftului
enum class ElevatorState {
    IDLE_DOORS_OPEN,
    DOORS_CLOSING,
    MOVING_UP,
    MOVING_DOWN,
    DOORS_OPENING
};
ElevatorState currentState = ElevatorState::IDLE_DOORS_OPEN;

int currentFloor = 1;// incepem fara destinatie
int targetFloor = 0; 
int stateTicks = 0;

const int DOOR_ACTION_TIME_MS = 1500;//cat dureaza sa se deschida/inchida usa
const int TRAVEL_TIME_MS = 1500;//cat dureaza sa schimbi un etaj

// coada de cereri
int requestQueue[3];
int queueSize = 0;

// debouncing
int lastBtnF1 = 1, lastBtnF2 = 1, lastBtnF3 = 1;
TickType_t lastDebounceF1 = 0, lastDebounceF2 = 0, lastDebounceF3 = 0;
const TickType_t DEBOUNCE_DELAY = pdMS_TO_TICKS(50);

// blinking(LED alb)
TickType_t lastBlinkTime = 0;
const TickType_t BLINK_INTERVAL = pdMS_TO_TICKS(250);
bool blinkState = false;

// Functii-------------------------------------------------------------------------------
void writeDisplay(uint8_t pattern) {
    gpio_set_level(SR_LATCH_PIN, 0);
    for (int i = 7; i >= 0; i--) {
        gpio_set_level(SR_CLOCK_PIN, 0);
        gpio_set_level(SR_DATA_PIN, (pattern >> i) & 0x01);
        gpio_set_level(SR_CLOCK_PIN, 1);
    }
    gpio_set_level(SR_LATCH_PIN, 1);
}

void initBuzzer() {
    ledc_timer_config_t timer_cfg = {};
    timer_cfg.speed_mode = LEDC_LOW_SPEED_MODE;
    timer_cfg.timer_num = BUZZER_TIMER;
    timer_cfg.duty_resolution = LEDC_TIMER_10_BIT;
    timer_cfg.freq_hz = 2000; 
    timer_cfg.clk_cfg = LEDC_AUTO_CLK;
    ledc_timer_config(&timer_cfg);

    ledc_channel_config_t chan_cfg = {};
    chan_cfg.gpio_num = BUZZER_PIN;
    chan_cfg.speed_mode = LEDC_LOW_SPEED_MODE;
    chan_cfg.channel = BUZZER_CHANNEL;
    chan_cfg.timer_sel = BUZZER_TIMER;
    chan_cfg.duty = 0;
    chan_cfg.hpoint = 0;
    ledc_channel_config(&chan_cfg);
}

void playTone(int freq, int duration_ms) {
    ledc_set_freq(LEDC_LOW_SPEED_MODE, BUZZER_TIMER, freq);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, BUZZER_MAX_DUTY / 2);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
    vTaskDelay(pdMS_TO_TICKS(duration_ms));
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

void configureOutputs() {
    gpio_config_t io_conf = {};
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.pin_bit_mask = (1ULL << SR_DATA_PIN) | (1ULL << SR_LATCH_PIN) | (1ULL << SR_CLOCK_PIN) |
                            (1ULL << LED_REQ_F1) | (1ULL << LED_REQ_F2) | (1ULL << LED_REQ_F3) |
                            (1ULL << LED_MOVING);
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    gpio_set_level(LED_REQ_F1, 0);
    gpio_set_level(LED_REQ_F2, 0);
    gpio_set_level(LED_REQ_F3, 0);
    gpio_set_level(LED_MOVING, 0);
}

void configureButtons() {
    gpio_config_t btn_conf = {};
    btn_conf.mode = GPIO_MODE_INPUT;
    btn_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    btn_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    btn_conf.intr_type = GPIO_INTR_DISABLE;
    btn_conf.pin_bit_mask = (1ULL << BTN_F1) | (1ULL << BTN_F2) | (1ULL << BTN_F3);
    ESP_ERROR_CHECK(gpio_config(&btn_conf));
}

// afisare status in consola
void printStatus() {
    ESP_LOGI(TAG, "=== ELEVATOR STATUS ===");
    ESP_LOGI(TAG, "Current Floor: %d", currentFloor);
    if (queueSize > 0) {
        ESP_LOGI(TAG, "Destination:   Floor %d", requestQueue[0]);
        char queueStr[50] = "";
        for (int i = 0; i < queueSize; i++) {
            char temp[10];
            sprintf(temp, "F%d ", requestQueue[i]);//formatam elementul din coada ca string si salvam in temp, ca Fceva
            strcat(queueStr, temp);
        }
        ESP_LOGI(TAG, "Pending Reqs:  %s", queueStr);
    } else {
        ESP_LOGI(TAG, "Destination:   None");
        ESP_LOGI(TAG, "Pending Reqs:  None");
    }
    ESP_LOGI(TAG, "=======================");
}

// adaugare in coada
void enqueueRequest(int floor) {
    if (currentFloor == floor) {
        ESP_LOGW(TAG, "Already at Floor %d. Ignoring request.", floor);
        return;
    }
    for (int i = 0; i < queueSize; i++) {
        if (requestQueue[i] == floor) {
            ESP_LOGI(TAG, "Floor %d is already in the queue.", floor);
            return;
        }
    }
    if (queueSize < 3) {
        requestQueue[queueSize] = floor;
        queueSize++;
        if (floor == 1) gpio_set_level(LED_REQ_F1, 1);
        if (floor == 2) gpio_set_level(LED_REQ_F2, 1);
        if (floor == 3) gpio_set_level(LED_REQ_F3, 1);
        ESP_LOGI(TAG, "Floor %d added to queue.", floor);
        printStatus();
    }
}

void readButtons() {
    TickType_t currentTime = xTaskGetTickCount();
    int btnF1 = gpio_get_level(BTN_F1);
    int btnF2 = gpio_get_level(BTN_F2);
    int btnF3 = gpio_get_level(BTN_F3);

    if (btnF1 == 0 && lastBtnF1 == 1 && (currentTime - lastDebounceF1) > DEBOUNCE_DELAY) {
        lastDebounceF1 = currentTime; enqueueRequest(1);
    }
    if (btnF2 == 0 && lastBtnF2 == 1 && (currentTime - lastDebounceF2) > DEBOUNCE_DELAY) {
        lastDebounceF2 = currentTime; enqueueRequest(2);
    }
    if (btnF3 == 0 && lastBtnF3 == 1 && (currentTime - lastDebounceF3) > DEBOUNCE_DELAY) {
        lastDebounceF3 = currentTime; enqueueRequest(3);
    }
    lastBtnF1 = btnF1; lastBtnF2 = btnF2; lastBtnF3 = btnF3;
}

// program pirncipal
extern "C" void app_main(void) {
    ..initializam tot
    configureOutputs();
    configureButtons();
    initBuzzer();
    
    //prima afisare
    ESP_LOGI(TAG, "Elevator initialized at Floor 1");
    writeDisplay(DIGIT_1);
    printStatus();
    
    //sunet de incepere
    playTone(1000, 150);
    vTaskDelay(pdMS_TO_TICKS(100));
    playTone(1500, 150);

    while (true) {
        readButtons(); 

        // blinking
        if (currentState == ElevatorState::MOVING_UP || currentState == ElevatorState::MOVING_DOWN) {
            TickType_t now = xTaskGetTickCount();
            if (now - lastBlinkTime >= BLINK_INTERVAL) {
                lastBlinkTime = now;
                blinkState = !blinkState;
                gpio_set_level(LED_MOVING, blinkState);
            }
        } else {
            gpio_set_level(LED_MOVING, 0);
            blinkState = false; 
        }

        switch (currentState) {
            case ElevatorState::IDLE_DOORS_OPEN:
                if (queueSize > 0) {
                    targetFloor = requestQueue[0]; // luam primul element din coada
                    stateTicks = 0;
                    currentState = ElevatorState::DOORS_CLOSING;
                    ESP_LOGI(TAG, "New target: Floor %d. Doors closing...", targetFloor);
                    playTone(1200, 100);
                    vTaskDelay(pdMS_TO_TICKS(80));
                    playTone(1200, 100);
                }
                break;

            case ElevatorState::DOORS_CLOSING:
                stateTicks += 20;
                if (stateTicks >= DOOR_ACTION_TIME_MS) {
                    stateTicks = 0;
                    if (currentFloor < targetFloor) {
                        currentState = ElevatorState::MOVING_UP;
                        ESP_LOGI(TAG, "Doors closed. Moving UP to %d", targetFloor);
                    } else {
                        currentState = ElevatorState::MOVING_DOWN;
                        ESP_LOGI(TAG, "Doors closed. Moving DOWN to %d", targetFloor);
                    }
                }
                break;

            case ElevatorState::MOVING_UP:
            case ElevatorState::MOVING_DOWN:
                stateTicks += 20;
                if (stateTicks >= TRAVEL_TIME_MS) {
                    stateTicks = 0;
                    if (currentState == ElevatorState::MOVING_UP) currentFloor++;
                    else currentFloor--;

                    if (currentFloor == 1) writeDisplay(DIGIT_1);
                    else if (currentFloor == 2) writeDisplay(DIGIT_2);
                    else if (currentFloor == 3) writeDisplay(DIGIT_3);

                    ESP_LOGI(TAG, "Passing Floor %d", currentFloor);

                    if (currentFloor == targetFloor) {
                        currentState = ElevatorState::DOORS_OPENING;
                        ESP_LOGI(TAG, "Arrived at Floor %d. Doors opening...", currentFloor);
                        playTone(1500, 300); 
                    }
                }
                break;

            case ElevatorState::DOORS_OPENING:
                stateTicks += 20;
                if (stateTicks >= DOOR_ACTION_TIME_MS) {
                    stateTicks = 0;
                    
                    // scoatem etajul din coada
                    for (int i = 0; i < queueSize - 1; i++) {
                        requestQueue[i] = requestQueue[i + 1];
                    }
                    queueSize--;
                    
                    // stingem ledul etajului
                    if (currentFloor == 1) gpio_set_level(LED_REQ_F1, 0);
                    if (currentFloor == 2) gpio_set_level(LED_REQ_F2, 0);
                    if (currentFloor == 3) gpio_set_level(LED_REQ_F3, 0);
                    
                    ESP_LOGI(TAG, "Doors open. Request for Floor %d cleared.", currentFloor);
                    printStatus();
                    
                    currentState = ElevatorState::IDLE_DOORS_OPEN;
                }
                break;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}