#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_random.h"

static const char *TAG = "FNAF_GAME";

#define LCD_RS GPIO_NUM_13
#define LCD_E GPIO_NUM_14
#define LCD_D4 GPIO_NUM_15
#define LCD_D5 GPIO_NUM_16
#define LCD_D6 GPIO_NUM_17
#define LCD_D7 GPIO_NUM_19

#define BUZZER_PIN GPIO_NUM_4
#define BUZZER_TIMER LEDC_TIMER_1
#define BUZZER_CHANNEL LEDC_CHANNEL_1
#define BUZZER_MAX_DUTY ((1U << 10) - 1)
#define BUZZER_MIN_FREQ 80 // sub ~77 Hz LEDC (10 biti, clk 80MHz) nu mai poate genera frecventa

#define LDR_ADC_CHAN ADC_CHANNEL_6
#define JOYSTICK_ADC_CHAN ADC_CHANNEL_7
#define JOYSTICK_SW GPIO_NUM_32

#define US_TRIG GPIO_NUM_5
#define US_ECHO GPIO_NUM_18

#define LDR_THRESHOLD 2000 // Nivel lanterna
#define ULTRASONIC_HAND_CM 10.0f
#define ULTRASONIC_RELEASE_CM 13.0f
#define ULTRASONIC_MISS_LIMIT 3

#define US_NO_ECHO (-1.0f)
#define US_SKIP (-2.0f)

#define SCREEN_REFRESH_MS 150
#define FULL_REFRESH_MS 400 // redesenare completa periodica in joc (anti-desincronizare LCD)
#define CGRAM_RELOAD_MS 5000
#define HALL_DOOR_REQUIRED_MS 2000 // cat trebuie tinuta usa inchisa ca sa alunge Bonnie/Chica
#define HALL_AT_DOOR_WAIT_MS 10000 // cat timp poate sta la usa (deschisa) inainte sa ataca

// --- Sezonul "haos controlat": ultimele secunde ale noptii ---
#define FINALE_MS 30000               // ultimele 30 s reale ale noptii
#define FINALE_AGGRESSION_BONUS 5     // +5 la nivelul de agresivitate (din 20)
#define FINALE_INTERVAL_PERCENT 70    // zaruri cu 30% mai dese
#define FINALE_COOLDOWN_PERCENT 70    // pauze mai scurte dupa retragere (Bonnie, Chica, Foxy)

// --- Miscari pacalitoare: apar de la aceasta ora ---
#define DECEPTION_FROM_HOUR 4

// --- Baterie: usa dulapului tinuta inchisa degeaba costa jumatate din costul lanternei ---
#define CLOSET_WASTE_DRAIN_PERCENT 50

adc_oneshot_unit_handle_t adc1_handle;

enum class GameState
{
    MENU,
    INTRO,
    PLAYING,
    WIN,
    DEATH_ANIMATION
};
GameState currentState = GameState::MENU;

enum ViewPosition
{
    VIEW_LEFT,
    VIEW_CENTER,
    VIEW_RIGHT
};
ViewPosition currentView = VIEW_CENTER;

bool leftDoorClosed = false;
bool rightDoorClosed = false;
bool closetClosed = false;
bool flashlightOn = false;
bool handDetected = false;
int handMissCount = 0;
uint32_t lastUsPoll = 0;

int menuSelection = 0;
bool lastJoyLeft = false;
bool lastJoyRight = false;
bool lastJoyBtn = false;

uint32_t gameStartTime = 0;
int currentHour = 0;
uint32_t lastLcdUpdate = 0;
uint32_t lastFullRefresh = 0;
uint32_t lastCgramReload = 0;

#define BATTERY_MAX_ROWS 5
int batteryRows = BATTERY_MAX_ROWS;
uint32_t batteryAccum2x = 0; // consum acumulat, in unitati dublate (lanterna = 2/ms, usa degeaba = 1/ms)
bool finaleActive = false;   // true in ultimele FINALE_MS ale noptii
uint32_t lastGameTick = 0;

// ==========================================
// --- DIFICULTATE (DEMO / FULL) ---
// ==========================================
// Toti parametrii care difera intre moduri sunt aici, intr-un singur loc.
struct Difficulty
{
    const char *introLabel;      // textul de pe ecranul de intro (16 caractere)
    uint32_t timePerHourMs;      // cat dureaza o ora de joc
    uint32_t batteryDrainMs;     // cat timp de lanterna scade un rand de baterie
    int foxyActivateHour;        // de la ce ora apare Foxy
    uint32_t foxyWindowMs;       // cat timp are jucatorul sa inchida dulapul
    uint32_t foxyRequiredMs;     // cat timp trebuie tinuta usa dulapului inchisa
    uint32_t foxyCooldownMs;     // pauza dupa ce Foxy a fost alungat
    int bonnieActivateHour;      // de la ce ora apare Bonnie
    int chicaActivateHour;       // de la ce ora apare Chica
    uint32_t hallIntervalPercent;// 100 = zarurile lui Bonnie/Chica la intervalul de baza; mai mare = mai rare
    uint32_t hallCooldownMinMs;  // pauza minima dupa ce Bonnie/Chica se retrag
    uint32_t hallCooldownMaxMs;  // pauza maxima
};

// DEMO: ca pana acum (Bonnie si Chica de la ora 1, Foxy de la ora 2).
// FULL: introducere treptata - Bonnie ora 0, Chica ora 1, Foxy ora 2; zaruri mai rare (ora e de 4x mai lunga).
const Difficulty DIFF_DEMO = {
    "NIGHT DEMO      ", 15000, 12000,
    2, 12000, 3000, 15000,
    1, 1, 100, 3000, 8000};
const Difficulty DIFF_FULL = {
    "NIGHT FULL      ", 60000, 40000,
    2, 8000, 2000, 10000,
    0, 1, 200, 2000, 5000};
const Difficulty *diff = &DIFF_DEMO;

// Foxy
enum FoxyState
{
    FOXY_INACTIVE,
    FOXY_HIDING,
    FOXY_IN_CLOSET,
    FOXY_COOLDOWN
};
FoxyState foxyState = FOXY_INACTIVE;
uint32_t foxyStateTimer = 0;
uint32_t foxyDoorClosedTimer = 0;
const uint32_t FOXY_INITIAL_DELAY_MS = 3000;

uint32_t randomize_time(uint32_t baseMs, int percentVariation)
{
    uint32_t variation = baseMs * percentVariation / 100;
    uint32_t minMs = baseMs - variation;
    uint32_t maxMs = baseMs + variation;
    return minMs + (esp_random() % (maxMs - minMs + 1));
}

// Numar aleator in intervalul [minMs, maxMs]
uint32_t randomRange(uint32_t minMs, uint32_t maxMs)
{
    return minMs + (esp_random() % (maxMs - minMs + 1));
}

// Bonnie & Chica
enum HallPhase
{
    HALL_INACTIVE,
    HALL_FAR,
    HALL_MID,
    HALL_AT_DOOR
};
struct HallAnimatronic
{
    HallPhase phase;
    uint32_t phaseTimer;
    uint32_t doorClosedTimer;
    uint32_t lastBreathTime;
    uint32_t retreatAtTime;
    uint32_t phaseTarget;   // INACTIVE: cat asteapta inainte de aparitie; AT_DOOR: cat timp are pana ataca
    uint32_t nextRollAt;    // momentul urmatorului "zar"
    bool isLeft;
    int farCol, midCol, atDoorCol;
    uint32_t rollIntervalMs;       // intervalul de baza dintre zaruri
    uint8_t aggression[6];         // sansa (din 20) sa se miste la un zar, pe orele 0..5
    uint8_t fakePct, stepBackPct, rushPct; // miscari pacalitoare (de la DECEPTION_FROM_HOUR)
    uint32_t footstepFreq, breathFreq;
};
// Tonuri clar diferite: Bonnie = grav, Chica = ascutit.
// Bonnie: constant si metodic (zaruri dese, agresivitate in crestere lenta, putine pacaleli).
// Chica: imprevizibila (zaruri mai rare dar agresivitate mai mare spre final, multe pacaleli).
HallAnimatronic bonnie = {
    HALL_INACTIVE, 0, 0, 0, 0, 0, 0, true,
    3, 5, 6,
    2000, {6, 7, 8, 9, 10, 11},
    10, 15, 10,
    180, 260};
HallAnimatronic chica = {
    HALL_INACTIVE, 0, 0, 0, 0, 0, 0, false,
    15, 13, 12,
    3000, {5, 7, 9, 11, 13, 14},
    20, 10, 20,
    440, 560};

void resetHall(HallAnimatronic &a, uint32_t now, uint32_t startMinMs, uint32_t startMaxMs);

// ==========================================
// --- NON-BLOCKING BUZZER ---
// ==========================================
struct BuzzerNote
{
    uint32_t freq;
    uint32_t dur;
};
#define BQ_SIZE 32
BuzzerNote bq[BQ_SIZE];
int bq_head = 0, bq_tail = 0, bq_count = 0;
uint32_t bq_note_start = 0;
bool bq_playing = false;

void buzzer_queue_note(uint32_t freq, uint32_t durMs)
{
    if (bq_count >= BQ_SIZE)
        return;
    bq[bq_tail].freq = freq;
    bq[bq_tail].dur = durMs;
    bq_tail = (bq_tail + 1) % BQ_SIZE;
    bq_count++;
}

// FIX 4: goleste coada si opreste imediat sunetul curent
void buzzer_clear()
{
    bq_head = bq_tail = bq_count = 0;
    bq_playing = false;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

void queue_footsteps(uint32_t freq)
{
    buzzer_queue_note(freq, 70);
    buzzer_queue_note(0, 50);
    buzzer_queue_note(freq, 70);
    buzzer_queue_note(0, 50);
    buzzer_queue_note(freq, 70);
}

void queue_breathing(uint32_t freq)
{
    buzzer_queue_note(freq, 250); // inhale
    buzzer_queue_note(0, 150);
    buzzer_queue_note(freq * 4 / 5, 300); // exhale (80% din frecventa)
}

void buzzer_tick(uint32_t now)
{
    if (bq_playing)
    {
        if (now - bq_note_start >= bq[bq_head].dur)
        {
            ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
            bq_head = (bq_head + 1) % BQ_SIZE;
            bq_count--;
            bq_playing = false;
        }
    }
    if (!bq_playing && bq_count > 0)
    {
        if (bq[bq_head].freq > 0)
        {
            // FIX 2: frecventa minima + verificam rezultatul (altfel buzzerul
            // ramanea pe ultima frecventa valida cand ledc_set_freq esuea)
            uint32_t f = bq[bq_head].freq;
            if (f < BUZZER_MIN_FREQ)
                f = BUZZER_MIN_FREQ;
            esp_err_t r = ledc_set_freq(LEDC_LOW_SPEED_MODE, BUZZER_TIMER, f);
            if (r != ESP_OK)
            {
                ESP_LOGW(TAG, "ledc_set_freq(%u) a esuat: %s", (unsigned)f, esp_err_to_name(r));
            }
            ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, BUZZER_MAX_DUTY / 2);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
        }
        else
        {
            ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
        }
        bq_note_start = now;
        bq_playing = true;
    }
}

// ==========================================
// --- CARACTERE CUSTOM ---
// ==========================================
#define CHAR_CLOCK 0
#define CHAR_BATTERY 1
#define CHAR_CHILD 2
#define CHAR_BONNIE 3
#define CHAR_CHICA 4
#define CHAR_FOXY 5
#define CHAR_DOOR_L 6
#define CHAR_DOOR_R 7
#define CHAR_TOMBSTONE 6
#define CHAR_GHOST 7

#define GLYPH_BATTERY CHAR_BATTERY
#define GLYPH_CLOCK CHAR_CLOCK
#define GLYPH_CHILD CHAR_CHILD
#define GLYPH_BONNIE CHAR_BONNIE
#define GLYPH_CHICA CHAR_CHICA
#define GLYPH_FOXY CHAR_FOXY
#define GLYPH_DOOR_L CHAR_DOOR_L
#define GLYPH_DOOR_R CHAR_DOOR_R
#define GLYPH_TOMBSTONE CHAR_TOMBSTONE
#define GLYPH_GHOST CHAR_GHOST

// Win / Death
enum Killer
{
    KILLER_FOXY,
    KILLER_BONNIE,
    KILLER_CHICA
};
Killer lastKiller = KILLER_FOXY;

uint32_t winStartTime = 0;
int deathKillerCol = 6; // redenumit din deathFoxyCol
uint32_t lastDeathMove = 0;
uint32_t deathAnimationStart = 0;
uint32_t lastDeathCgramReload = 0;

// Helper: returneaza glyph-ul ucigasului curent
uint8_t getKillerGlyph()
{
    switch (lastKiller)
    {
    case KILLER_BONNIE:
        return GLYPH_BONNIE;
    case KILLER_CHICA:
        return GLYPH_CHICA;
    case KILLER_FOXY:
    default:
        return GLYPH_FOXY;
    }
}

static const uint8_t clockChar[8] = {
    0b00000, 0b00000, 0b01110, 0b11011,
    0b11011, 0b11101, 0b01110, 0b00000};
static const uint8_t bonnieChar[8] = {
    0b00000, 0b01010, 0b01010, 0b01110,
    0b10101, 0b11111, 0b01110, 0b00000};
static const uint8_t chicaChar[8] = {
    0b01010, 0b00100, 0b01110, 0b10101,
    0b11111, 0b10001, 0b11011, 0b01110};
static const uint8_t foxyChar[8] = {
    0b10001, 0b11011, 0b01110, 0b11111,
    0b11101, 0b11111, 0b01110, 0b01110};
static const uint8_t childChar[8] = {
    0b01110, 0b11111, 0b10101, 0b10101,
    0b01110, 0b11111, 0b01110, 0b01010};
static const uint8_t doorRChar[8] = {
    0b00000, 0b00000, 0b00000, 0b00000,
    0b00000, 0b00110, 0b01100, 0b11000};
static const uint8_t doorLChar[8] = {
    0b00000, 0b00000, 0b00000, 0b00000,
    0b00000, 0b01100, 0b00110, 0b00011};
static const uint8_t ghostChar[8] = {
    0b01110, 0b11111, 0b10101, 0b11111,
    0b11111, 0b01110, 0b00110, 0b00011};
static const uint8_t tombstoneChar[8] = {
    0b00000, 0b01110, 0b11111, 0b11011,
    0b10001, 0b11011, 0b11011, 0b11111};

// ==========================================
// --- LCD ---
// ==========================================
void lcd_strobe()
{
    gpio_set_level(LCD_E, 1);
    esp_rom_delay_us(1);
    gpio_set_level(LCD_E, 0);
    esp_rom_delay_us(50);
}
void lcd_send_nibble(uint8_t nibble)
{
    gpio_set_level(LCD_D4, (nibble >> 0) & 0x01);
    gpio_set_level(LCD_D5, (nibble >> 1) & 0x01);
    gpio_set_level(LCD_D6, (nibble >> 2) & 0x01);
    gpio_set_level(LCD_D7, (nibble >> 3) & 0x01);
    lcd_strobe();
}
void lcd_send_byte(uint8_t data, uint8_t rs)
{
    gpio_set_level(LCD_RS, rs);
    lcd_send_nibble(data >> 4);
    lcd_send_nibble(data & 0x0F);
}
void lcd_cmd(uint8_t cmd) { lcd_send_byte(cmd, 0); }
void lcd_data(uint8_t data) { lcd_send_byte(data, 1); }

void lcd_init()
{
    vTaskDelay(pdMS_TO_TICKS(50));
    lcd_send_nibble(0x03);
    vTaskDelay(pdMS_TO_TICKS(5));
    lcd_send_nibble(0x03);
    vTaskDelay(pdMS_TO_TICKS(1));
    lcd_send_nibble(0x03);
    lcd_send_nibble(0x02);
    lcd_cmd(0x28);
    lcd_cmd(0x0C);
    lcd_cmd(0x06);
    lcd_cmd(0x01);
    vTaskDelay(pdMS_TO_TICKS(2));
}
void lcd_set_cursor(uint8_t col, uint8_t row)
{
    uint8_t address = (row == 0) ? 0x00 : 0x40;
    lcd_cmd(0x80 | (address + col));
}
static inline void lcd_char_pause() { vTaskDelay(pdMS_TO_TICKS(1)); }

void lcd_print(const char *str)
{
    while (*str)
    {
        lcd_data((uint8_t)*str++);
        lcd_char_pause();
    }
}

void lcd_create_char(uint8_t slot, const uint8_t pattern[8])
{
    if (slot >= 8)
        return;
    lcd_cmd(0x40 | (slot << 3));
    esp_rom_delay_us(200);
    for (int i = 0; i < 8; i++)
    {
        lcd_data(pattern[i] & 0x1F);
        esp_rom_delay_us(1000);
    }
    lcd_cmd(0x80);
    esp_rom_delay_us(200);
}

void lcd_load_battery(int n)
{
    if (n < 0)
        n = 0;
    if (n > BATTERY_MAX_ROWS)
        n = BATTERY_MAX_ROWS;

    uint8_t pat[8];
    memset(pat, 0, sizeof(pat));

    bool isFull = (n >= BATTERY_MAX_ROWS);

    pat[0] = 0b01110;
    pat[1] = isFull ? 0b01110 : 0b01010;
    for (int i = 0; i < 5; i++)
    {
        int row = 6 - i;
        pat[row] = (i < n) ? 0b11111 : 0b10001;
    }

    pat[7] = 0b11111;

    lcd_create_char(CHAR_BATTERY, pat);
}

void lcd_load_all_chars()
{
    lcd_create_char(CHAR_CLOCK, clockChar);
    lcd_create_char(CHAR_CHILD, childChar);
    lcd_create_char(CHAR_BONNIE, bonnieChar);
    lcd_create_char(CHAR_CHICA, chicaChar);
    lcd_create_char(CHAR_FOXY, foxyChar);
    lcd_create_char(CHAR_DOOR_L, doorLChar);
    lcd_create_char(CHAR_DOOR_R, doorRChar);
    lcd_load_battery(batteryRows);
}

void renderBuffer(const uint8_t f[2][16])
{
    for (uint8_t row = 0; row < 2; row++)
    {
        lcd_set_cursor(0, row);
        for (uint8_t col = 0; col < 16; col++)
        {
            lcd_data(f[row][col]);
            lcd_char_pause();
        }
    }
}

// ==========================================
// --- BUZZER, ADC, ULTRASONIC ---
// ==========================================
void init_buzzer()
{
    ledc_timer_config_t t = {};
    t.speed_mode = LEDC_LOW_SPEED_MODE;
    t.timer_num = BUZZER_TIMER;
    t.duty_resolution = LEDC_TIMER_10_BIT;
    t.freq_hz = 2000;
    t.clk_cfg = LEDC_AUTO_CLK;
    ledc_timer_config(&t);

    ledc_channel_config_t c = {};
    c.gpio_num = BUZZER_PIN;
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.channel = BUZZER_CHANNEL;
    c.timer_sel = BUZZER_TIMER;
    c.duty = 0;
    c.hpoint = 0;
    ledc_channel_config(&c);
}

void init_adc()
{
    adc_oneshot_unit_init_cfg_t i = {};
    i.unit_id = ADC_UNIT_1;
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&i, &adc1_handle));
    adc_oneshot_chan_cfg_t c = {};
    c.atten = ADC_ATTEN_DB_12;
    c.bitwidth = ADC_BITWIDTH_DEFAULT;
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, LDR_ADC_CHAN, &c));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, JOYSTICK_ADC_CHAN, &c));
}

void init_ultrasonic()
{
    gpio_config_t io = {};
    io.pin_bit_mask = (1ULL << US_TRIG);
    io.mode = GPIO_MODE_OUTPUT;
    gpio_config(&io);
    io.pin_bit_mask = (1ULL << US_ECHO);
    io.mode = GPIO_MODE_INPUT;
    gpio_config(&io);
    gpio_set_level(US_TRIG, 0);
}

float get_distance_cm()
{
    if (gpio_get_level(US_ECHO) == 1)
        return US_SKIP;
    gpio_set_level(US_TRIG, 0);
    esp_rom_delay_us(2);
    gpio_set_level(US_TRIG, 1);
    esp_rom_delay_us(10);
    gpio_set_level(US_TRIG, 0);
    const int64_t TIMEOUT_US = 10000;
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(US_ECHO) == 0)
    {
        if (esp_timer_get_time() - start > TIMEOUT_US)
            return US_NO_ECHO;
    }
    int64_t echo_start = esp_timer_get_time();
    while (gpio_get_level(US_ECHO) == 1)
    {
        if (esp_timer_get_time() - echo_start > TIMEOUT_US)
            return US_NO_ECHO;
    }
    int64_t echo_end = esp_timer_get_time();
    return (float)(echo_end - echo_start) / 58.0f;
}

void updateHandDetection()
{
    float d = get_distance_cm();
    if (d == US_SKIP)
        return;
    if (d > 0.0f && d < ULTRASONIC_HAND_CM)
    {
        handDetected = true;
        handMissCount = 0;
    }
    else if (d < 0.0f || d >= ULTRASONIC_RELEASE_CM)
    {
        if (++handMissCount >= ULTRASONIC_MISS_LIMIT)
        {
            handDetected = false;
            handMissCount = ULTRASONIC_MISS_LIMIT;
        }
    }
}

// ==========================================
// --- MENIU ---
// ==========================================
void updateMenu()
{
    int joy_x = 0;
    adc_oneshot_read(adc1_handle, JOYSTICK_ADC_CHAN, &joy_x);
    bool btn_pressed = (gpio_get_level(JOYSTICK_SW) == 0);
    bool joyLeft = (joy_x < 1000);
    bool joyRight = (joy_x > 3000);

    if (joyLeft && !lastJoyLeft)
    {
        menuSelection = 0;
        buzzer_queue_note(1000, 30);
    }
    if (joyRight && !lastJoyRight)
    {
        menuSelection = 1;
        buzzer_queue_note(1000, 30);
    }

    uint32_t now = esp_timer_get_time() / 1000;
    if (now - lastLcdUpdate > SCREEN_REFRESH_MS)
    {
        lastLcdUpdate = now;
        lcd_set_cursor(0, 0);
        lcd_print("FNAF4 ESP32 VER ");
        lcd_set_cursor(0, 1);
        if (menuSelection == 0)
            lcd_print("> DEMO   FULL   ");
        else
            lcd_print("  DEMO > FULL   ");
    }

    if (btn_pressed && !lastJoyBtn)
    {
        buzzer_queue_note(2000, 30);
        diff = (menuSelection == 0) ? &DIFF_DEMO : &DIFF_FULL;
        lcd_cmd(0x01);
        vTaskDelay(pdMS_TO_TICKS(5));
        currentState = GameState::INTRO;
    }
    lastJoyLeft = joyLeft;
    lastJoyRight = joyRight;
    lastJoyBtn = btn_pressed;
}

void returnToMenu()
{
    lcd_cmd(0x01);
    vTaskDelay(pdMS_TO_TICKS(5));
    currentState = GameState::MENU;
    menuSelection = 0;
    lastLcdUpdate = 0;
    int joy_x = 0;
    adc_oneshot_read(adc1_handle, JOYSTICK_ADC_CHAN, &joy_x);
    lastJoyLeft = (joy_x < 1000);
    lastJoyRight = (joy_x > 3000);
    lastJoyBtn = (gpio_get_level(JOYSTICK_SW) == 0);
}

// ==========================================
// --- HARTA ---
// ==========================================
#define COL_SEP 2
#define COL_HALL_L_A 4
#define COL_HALL_L_B 7
#define COL_CLOSET_DOOR_L 8
#define COL_CENTER 9
#define COL_CLOSET_DOOR_R 10
#define COL_HALL_R_A 11
#define COL_HALL_R_B 14
#define COL_HALL_DOOR_L 6
#define COL_HALL_DOOR_R 12

uint8_t frame[2][16];
uint8_t lastFrame[2][16];
bool lastFrameValid = false;

void buildFrame()
{
    memset(frame, ' ', sizeof(frame));
    frame[0][0] = GLYPH_BATTERY;
    frame[1][0] = GLYPH_CLOCK;
    frame[1][1] = '0' + currentHour;
    frame[0][COL_SEP] = '|';
    frame[1][COL_SEP] = '|';

    for (int c = COL_HALL_L_A; c <= COL_HALL_L_B; c++)
        frame[0][c] = '_';
    for (int c = COL_HALL_R_A; c <= COL_HALL_R_B; c++)
        frame[0][c] = '_';

    // --- DULAP ---
    if (closetClosed)
    {
        frame[0][COL_CENTER] = '_';
        frame[0][COL_CLOSET_DOOR_L] = '_';
        frame[0][COL_CLOSET_DOOR_R] = '_';
    }
    else
    {
        frame[0][COL_CLOSET_DOOR_L] = GLYPH_DOOR_L;
        frame[0][COL_CLOSET_DOOR_R] = GLYPH_DOOR_R;
        if (flashlightOn && currentView == VIEW_CENTER)
        {
            if (foxyState == FOXY_IN_CLOSET)
            {
                frame[0][COL_CENTER] = GLYPH_FOXY;
            }
            else
            {
                frame[0][COL_CENTER] = '*'; // dulap gol
            }
        }
    }

    // --- USI HOL ---
    frame[1][COL_HALL_DOOR_L] = leftDoorClosed ? '|' : GLYPH_DOOR_L;
    frame[1][COL_HALL_DOOR_R] = rightDoorClosed ? '|' : GLYPH_DOOR_R;

    // --- COPILUL ---
    int childCol = COL_CENTER;
    if (currentView == VIEW_LEFT)
        childCol = 7;
    else if (currentView == VIEW_RIGHT)
        childCol = 11;
    frame[1][childCol] = GLYPH_CHILD;

    // --- BONNIE / CHICA / HOL GOL ---
    if (flashlightOn)
    {
        if (currentView == VIEW_LEFT)
        {
            if (bonnie.phase == HALL_FAR)
            {
                frame[1][bonnie.farCol] = GLYPH_BONNIE;
            }
            else if (bonnie.phase == HALL_MID)
            {
                frame[1][bonnie.midCol] = GLYPH_BONNIE;
            }
            else if (bonnie.phase != HALL_AT_DOOR)
            {
                frame[1][4] = '*'; // hol stang gol
            }
        }
        else if (currentView == VIEW_RIGHT)
        {
            if (chica.phase == HALL_FAR)
            {
                frame[1][chica.farCol] = GLYPH_CHICA;
            }
            else if (chica.phase == HALL_MID)
            {
                frame[1][chica.midCol] = GLYPH_CHICA;
            }
            else if (chica.phase != HALL_AT_DOOR)
            {
                frame[1][14] = '*'; // hol drept gol
            }
        }
    }
}

void renderIfChanged(uint32_t now, bool force = false)
{
    bool changed = !lastFrameValid || memcmp(frame, lastFrame, sizeof(frame)) != 0;
    if (!changed && !force)
        return;
    if (!force && (now - lastLcdUpdate < 30))
        return;
    lastLcdUpdate = now;
    memcpy(lastFrame, frame, sizeof(frame));
    lastFrameValid = true;
    renderBuffer(frame);
}

// ==========================================
// --- WIN ---
// ==========================================
void renderWinFrame()
{
    uint8_t f[2][16];
    memset(f, ' ', sizeof(f));
    memcpy(&f[0][3], "6:00 AM", 7);
    f[1][7] = GLYPH_CHILD;
    renderBuffer(f);
}

void triggerWin()
{
    currentState = GameState::WIN;
    buzzer_clear(); // FIX 4: nu lasam pasi/respiratii vechi sa strice jingle-ul
    lcd_cmd(0x01);
    vTaskDelay(pdMS_TO_TICKS(5));
    buzzer_queue_note(2000, 150);
    buzzer_queue_note(0, 100);
    buzzer_queue_note(2000, 150);
    buzzer_queue_note(0, 100);
    buzzer_queue_note(2000, 150);
    buzzer_queue_note(0, 100);
    buzzer_queue_note(2000, 150);
    winStartTime = esp_timer_get_time() / 1000;
    lastLcdUpdate = winStartTime - SCREEN_REFRESH_MS;
    renderWinFrame();
}

void updateWin()
{
    uint32_t now = esp_timer_get_time() / 1000;
    if (now - lastLcdUpdate > SCREEN_REFRESH_MS)
    {
        lastLcdUpdate = now;
        renderWinFrame();
    }
    if (now - winStartTime > 4000)
        returnToMenu();
}

// ==========================================
// --- DEATH ANIMATION ---
// ==========================================
void buildDeathFrame(uint8_t f[2][16])
{
    memset(f, ' ', 2 * 16);
    uint8_t killerGlyph = getKillerGlyph();

    if (deathKillerCol < 8)
    {
        f[1][9] = GLYPH_CHILD;
        f[1][deathKillerCol] = killerGlyph;
    }
    else
    {
        // Ucigasul ajunge langa copil -> devine mormant, fantoma deasupra
        f[1][8] = killerGlyph;
        f[1][9] = GLYPH_TOMBSTONE;
        f[0][9] = GLYPH_GHOST;
    }
}

void renderDeathFrame()
{
    uint8_t f[2][16];
    buildDeathFrame(f);
    renderBuffer(f);
}

void triggerGameOver(Killer k)
{
    lastKiller = k;
    currentState = GameState::DEATH_ANIMATION;
    buzzer_clear(); // FIX 4: jumpscare-ul nu trebuie sa astepte dupa pasi/respiratii ramase
    deathKillerCol = 6;
    lastDeathMove = esp_timer_get_time() / 1000;
    deathAnimationStart = lastDeathMove;
    lastLcdUpdate = lastDeathMove;
    lastDeathCgramReload = 0;

    lcd_cmd(0x01);
    vTaskDelay(pdMS_TO_TICKS(10));

    lcd_create_char(CHAR_TOMBSTONE, tombstoneChar);
    vTaskDelay(pdMS_TO_TICKS(5));
    lcd_create_char(CHAR_GHOST, ghostChar);
    vTaskDelay(pdMS_TO_TICKS(5));

    lcd_set_cursor(0, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
    renderDeathFrame();
}

void updateDeathAnimation()
{
    uint32_t now = esp_timer_get_time() / 1000;

    // Reload periodic tombstone/ghost + killer glyph (anti-garble)
    if (now - lastDeathCgramReload > 500)
    {
        lastDeathCgramReload = now;
        lcd_create_char(CHAR_TOMBSTONE, tombstoneChar);
        lcd_create_char(CHAR_GHOST, ghostChar);
        // Reload killer glyph pentru siguranta
        if (lastKiller == KILLER_FOXY)
            lcd_create_char(CHAR_FOXY, foxyChar);
        if (lastKiller == KILLER_BONNIE)
            lcd_create_char(CHAR_BONNIE, bonnieChar);
        if (lastKiller == KILLER_CHICA)
            lcd_create_char(CHAR_CHICA, chicaChar);
    }

    if (deathKillerCol < 8 && (now - lastDeathMove >= 1000))
    {
        lastDeathMove = now;
        deathKillerCol++;
        renderDeathFrame();
        lastLcdUpdate = now;
        if (deathKillerCol >= 8)
            buzzer_queue_note(100, 500);
        return;
    }

    if (now - lastLcdUpdate > SCREEN_REFRESH_MS)
    {
        lastLcdUpdate = now;
        renderDeathFrame();
    }

    if (deathKillerCol >= 8 && (now - deathAnimationStart > 4000))
    {
        returnToMenu();
    }
}

// ==========================================
// --- INTRO ---
// ==========================================
void startIntro()
{
    lcd_set_cursor(0, 0);
    lcd_print(diff->introLabel);
    lcd_set_cursor(0, 1);
    lcd_print("12:00 AM        ");

    // wait non-blocking, ca buzzer-ul sa functioneze corect
    uint32_t start = esp_timer_get_time() / 1000;
    while (esp_timer_get_time() / 1000 - start < 2000)
    {
        buzzer_tick(esp_timer_get_time() / 1000);
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    lcd_cmd(0x01);
    vTaskDelay(pdMS_TO_TICKS(5));

    currentHour = 0;
    batteryRows = BATTERY_MAX_ROWS;
    batteryAccum2x = 0;
    finaleActive = false;
    flashlightOn = false;
    currentView = VIEW_CENTER;
    leftDoorClosed = false;
    rightDoorClosed = false;
    closetClosed = false;
    handDetected = false;
    handMissCount = 0;
    lastJoyBtn = (gpio_get_level(JOYSTICK_SW) == 0);

    foxyState = FOXY_INACTIVE;
    foxyStateTimer = 0;
    foxyDoorClosedTimer = 0;

    // Pornire intarziata si DIFERITA pentru fiecare animatronic (Bonnie 4-12 s, Chica 6-14 s)
    uint32_t nowMs = esp_timer_get_time() / 1000;
    resetHall(bonnie, nowMs, 4000, 12000);
    resetHall(chica, nowMs, 6000, 14000);

    buzzer_clear();

    lcd_load_all_chars();

    lastFrameValid = false;
    currentState = GameState::PLAYING;
    gameStartTime = esp_timer_get_time() / 1000;
    lastGameTick = gameStartTime;
    lastLcdUpdate = 0;
    lastFullRefresh = gameStartTime;
    lastCgramReload = gameStartTime;
    lastUsPoll = 0;
}

// ==========================================
// --- FOXY ---
// ==========================================
void updateFoxy(uint32_t now, uint32_t dt)
{
    if (currentHour < diff->foxyActivateHour)
    {
        foxyState = FOXY_INACTIVE;
        return;
    }
    if (foxyState == FOXY_INACTIVE)
    {
        foxyState = FOXY_HIDING;
        foxyStateTimer = now;
        foxyDoorClosedTimer = 0;
        return;
    }
    uint32_t elapsed = now - foxyStateTimer;
    switch (foxyState)
    {
    case FOXY_HIDING:
        // In finalul noptii Foxy nu intra in dulap cat timp Bonnie sau Chica sunt la usa (nu ne luam tripla amenintare)
        if (elapsed >= FOXY_INITIAL_DELAY_MS &&
            !(finaleActive && (bonnie.phase == HALL_AT_DOOR || chica.phase == HALL_AT_DOOR)))
        {
            foxyState = FOXY_IN_CLOSET;
            foxyStateTimer = now;
            foxyDoorClosedTimer = 0;
        }
        break;
    case FOXY_IN_CLOSET:
        if (closetClosed)
            foxyDoorClosedTimer += dt;
        else
            foxyDoorClosedTimer = 0;
        if (foxyDoorClosedTimer >= diff->foxyRequiredMs)
        {
            foxyState = FOXY_COOLDOWN;
            foxyStateTimer = now;
            foxyDoorClosedTimer = 0;
        }
        else if (elapsed >= diff->foxyWindowMs)
        {
            triggerGameOver(KILLER_FOXY);
        }
        break;
    case FOXY_COOLDOWN:
    {
        uint32_t cooldown = diff->foxyCooldownMs;
        if (finaleActive)
            cooldown = cooldown * FINALE_COOLDOWN_PERCENT / 100;
        if (elapsed >= cooldown)
        {
            foxyState = FOXY_HIDING;
            foxyStateTimer = now;
        }
        break;
    }
    default:
        break;
    }
}

// ==========================================
// --- BONNIE & CHICA ---
// ==========================================
// Modelul "zar" (ca in jocul original): la intervale usor diferite de fiecare data,
// animatronicul da cu zarul; daca iese mai putin decat nivelul lui de agresivitate (din 20),
// face o miscare. Nivelul creste cu ora si e diferit pentru Bonnie si Chica.

// Programeaza urmatorul zar, la un interval cu variatie de +-35%
void scheduleNextRoll(HallAnimatronic &a, uint32_t now)
{
    uint32_t interval = a.rollIntervalMs * diff->hallIntervalPercent / 100;
    if (finaleActive)
        interval = interval * FINALE_INTERVAL_PERCENT / 100;
    a.nextRollAt = now + randomize_time(interval, 35);
}

// Zarul: true cu probabilitatea (nivel / 20)
bool hallRollSucceeds(const HallAnimatronic &a)
{
    int hour = (currentHour > 5) ? 5 : currentHour;
    int level = a.aggression[hour];
    if (finaleActive)
        level += FINALE_AGGRESSION_BONUS;
    if (level > 20)
        level = 20;
    return (int)(esp_random() % 20) < level;
}

// Reseteaza un animatronic la inceputul noptii; prima aparitie dupa un timp aleator.
void resetHall(HallAnimatronic &a, uint32_t now, uint32_t startMinMs, uint32_t startMaxMs)
{
    a.phase = HALL_INACTIVE;
    a.phaseTimer = now;
    a.doorClosedTimer = 0;
    a.lastBreathTime = 0;
    a.retreatAtTime = 0;
    a.phaseTarget = randomRange(startMinMs, startMaxMs);
    scheduleNextRoll(a, now);
}

// Animatronicul se retrage si asteapta o pauza aleatoare (mai scurta in finalul noptii).
void scheduleRetreat(HallAnimatronic &a, uint32_t now)
{
    uint32_t cdMin = diff->hallCooldownMinMs;
    uint32_t cdMax = diff->hallCooldownMaxMs;
    if (finaleActive)
    {
        cdMin = cdMin * FINALE_COOLDOWN_PERCENT / 100;
        cdMax = cdMax * FINALE_COOLDOWN_PERCENT / 100;
    }
    a.phase = HALL_INACTIVE;
    a.phaseTimer = now;
    a.phaseTarget = randomRange(cdMin, cdMax);
    a.retreatAtTime = 0;
    a.doorClosedTimer = 0;
    scheduleNextRoll(a, now);
}

// Animatronicul ajunge la usa. Returneaza false daca e blocat (in final, cat timp Foxy e in dulap).
bool enterDoor(HallAnimatronic &a, uint32_t now)
{
    if (finaleActive && foxyState == FOXY_IN_CLOSET)
        return false;
    a.phase = HALL_AT_DOOR;
    a.phaseTimer = now;
    a.phaseTarget = HALL_AT_DOOR_WAIT_MS;
    a.doorClosedTimer = 0;
    a.lastBreathTime = 0;
    return true;
}

// O miscare reusita la zar. De la DECEPTION_FROM_HOUR poate fi o pacaleala:
//  - pasi falsi: se aude sunet, dar nu se misca nimic
//  - rush: de la capatul holului sare direct la usa (sare peste faza de mijloc)
//  - pas inapoi: din mijloc se intoarce la capat (dar tot se aud pasi)
void hallMove(HallAnimatronic &a, uint32_t now)
{
    if (currentHour >= DECEPTION_FROM_HOUR)
    {
        uint32_t r = esp_random() % 100;
        uint32_t fakeEnd = a.fakePct;
        uint32_t rushEnd = fakeEnd + a.rushPct;
        uint32_t backEnd = rushEnd + a.stepBackPct;

        if (r < fakeEnd)
        {
            queue_footsteps(a.footstepFreq);
            return;
        }
        if (r < rushEnd && a.phase == HALL_FAR)
        {
            if (enterDoor(a, now))
                queue_footsteps(a.footstepFreq);
            return;
        }
        if (r >= rushEnd && r < backEnd && a.phase == HALL_MID)
        {
            a.phase = HALL_FAR;
            a.phaseTimer = now;
            queue_footsteps(a.footstepFreq);
            return;
        }
    }

    // Miscare normala
    if (a.phase == HALL_FAR)
    {
        a.phase = HALL_MID;
        a.phaseTimer = now;
        queue_footsteps(a.footstepFreq);
    }
    else
    {
        enterDoor(a, now);
    }
}

void updateHallAnimatronic(HallAnimatronic &a, uint32_t now, uint32_t dt)
{
    bool lookingAtHall = (a.isLeft && currentView == VIEW_LEFT) ||
                         (!a.isLeft && currentView == VIEW_RIGHT);
    bool doorClosed = a.isLeft ? leftDoorClosed : rightDoorClosed;
    int activateHour = a.isLeft ? diff->bonnieActivateHour : diff->chicaActivateHour;

    switch (a.phase)
    {
    case HALL_INACTIVE:
        // Cat timp nu e ora lui, tinem cronometrul resetat - astfel intarzierea
        // aleatoare se numara DE LA activare, nu din start.
        if (currentHour < activateHour)
        {
            a.phaseTimer = now;
            break;
        }
        if (now - a.phaseTimer > a.phaseTarget && now >= a.nextRollAt)
        {
            scheduleNextRoll(a, now);
            if (hallRollSucceeds(a))
            {
                a.phase = HALL_FAR;
                a.phaseTimer = now;
                queue_footsteps(a.footstepFreq);
            }
        }
        break;

    case HALL_FAR:
    case HALL_MID:
        // Lanterna pe hol il alunga dupa 800 ms
        if (lookingAtHall && flashlightOn)
        {
            if (a.retreatAtTime == 0)
            {
                a.retreatAtTime = now + 800;
            }
        }
        if (a.retreatAtTime > 0 && now >= a.retreatAtTime)
        {
            scheduleRetreat(a, now);
            break;
        }
        // Zar pentru urmatoarea miscare (doar daca nu se retrage)
        if (a.retreatAtTime == 0 && now >= a.nextRollAt)
        {
            scheduleNextRoll(a, now);
            if (hallRollSucceeds(a))
            {
                hallMove(a, now);
            }
        }
        break;

    case HALL_AT_DOOR:
        // Death by flashlight (door must be open)
        if (lookingAtHall && flashlightOn && !doorClosed)
        {
            triggerGameOver(a.isLeft ? KILLER_BONNIE : KILLER_CHICA);
            return;
        }
        if (doorClosed)
        {
            a.doorClosedTimer += dt;
            if (a.doorClosedTimer >= HALL_DOOR_REQUIRED_MS)
            {
                scheduleRetreat(a, now);
                break;
            }
        }
        else
        {
            a.doorClosedTimer = 0;
            if (now - a.phaseTimer > a.phaseTarget)
            {
                triggerGameOver(a.isLeft ? KILLER_BONNIE : KILLER_CHICA);
                return;
            }
        }
        if (lookingAtHall && (now - a.lastBreathTime > 2000))
        {
            a.lastBreathTime = now;
            queue_breathing(a.breathFreq);
        }
        break;
    }
}

// ==========================================
// --- JOC ---
// ==========================================
void updateGame()
{
    uint32_t now = esp_timer_get_time() / 1000;
    uint32_t dt = now - lastGameTick;
    lastGameTick = now;

    int joyX = 0;
    adc_oneshot_read(adc1_handle, JOYSTICK_ADC_CHAN, &joyX);
    if (joyX < 1000)
        currentView = VIEW_LEFT;
    else if (joyX > 3000)
        currentView = VIEW_RIGHT;
    else
        currentView = VIEW_CENTER;

    int ldrValue = 0;
    adc_oneshot_read(adc1_handle, LDR_ADC_CHAN, &ldrValue);
    flashlightOn = (ldrValue > LDR_THRESHOLD) && (batteryRows > 0);

    if (now - lastUsPoll > 100)
    {
        lastUsPoll = now;
        updateHandDetection();
    }
    closetClosed = (currentView == VIEW_CENTER) && handDetected;

    bool btnPressed = (gpio_get_level(JOYSTICK_SW) == 0);
    leftDoorClosed = (currentView == VIEW_LEFT) && btnPressed;
    rightDoorClosed = (currentView == VIEW_RIGHT) && btnPressed;

    // Baterie: lanterna costa 1x. Usa dulapului tinuta inchisa DEGEABA (Foxy nu e in dulap)
    // costa CLOSET_WASTE_DRAIN_PERCENT din asta (50% = jumatate). Acumulam in unitati dublate,
    // ca sa evitam fractii: lanterna = 2 unitati/ms, usa degeaba = 1 unitate/ms.
    if (batteryRows > 0)
    {
        uint32_t units = 0;
        if (flashlightOn)
            units += 2 * dt;
        if (closetClosed && foxyState != FOXY_IN_CLOSET)
            units += 2 * dt * CLOSET_WASTE_DRAIN_PERCENT / 100;
        batteryAccum2x += units;
        if (batteryAccum2x >= 2 * diff->batteryDrainMs)
        {
            batteryAccum2x -= 2 * diff->batteryDrainMs;
            batteryRows--;
            lcd_load_battery(batteryRows);
        }
    }

    uint32_t elapsed = now - gameStartTime;
    if (elapsed >= diff->timePerHourMs)
    {
        gameStartTime = now;
        currentHour++;
        if (currentHour >= 6)
        {
            triggerWin();
            return;
        }
    }

    // Finalul noptii: ultimele FINALE_MS (reale) sunt mai intense, dar tinute in frau
    int32_t nightLengthMs = 6 * (int32_t)diff->timePerHourMs;
    int32_t nightElapsedMs = currentHour * (int32_t)diff->timePerHourMs + (int32_t)(now - gameStartTime);
    finaleActive = (nightLengthMs - nightElapsedMs) <= (int32_t)FINALE_MS;

    updateFoxy(now, dt);
    if (currentState != GameState::PLAYING)
        return;

    updateHallAnimatronic(bonnie, now, dt);
    if (currentState != GameState::PLAYING)
        return;

    updateHallAnimatronic(chica, now, dt);
    if (currentState != GameState::PLAYING)
        return;

    // CGRAM reload redus (5s)
    if (now - lastCgramReload > CGRAM_RELOAD_MS)
    {
        lastCgramReload = now;
        lcd_load_all_chars();
        lastFrameValid = false; // force redraw after reload
    }

    buildFrame();

    // FIX 5: pe langa redesenarea la schimbare, fortam o redesenare completa
    // la fiecare FULL_REFRESH_MS - LCD-ul are nevoie de refresh constant.
    bool forceRefresh = (now - lastFullRefresh >= FULL_REFRESH_MS);
    if (forceRefresh)
        lastFullRefresh = now;
    renderIfChanged(now, forceRefresh);
}

// ==========================================
// --- MAIN ---
// ==========================================
extern "C" void app_main(void)
{
    gpio_config_t lcd_io = {};
    lcd_io.pin_bit_mask = (1ULL << LCD_RS) | (1ULL << LCD_E) |
                          (1ULL << LCD_D4) | (1ULL << LCD_D5) |
                          (1ULL << LCD_D6) | (1ULL << LCD_D7);
    lcd_io.mode = GPIO_MODE_OUTPUT;
    gpio_config(&lcd_io);

    gpio_config_t sw_io = {};
    sw_io.pin_bit_mask = (1ULL << JOYSTICK_SW);
    sw_io.mode = GPIO_MODE_INPUT;
    sw_io.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&sw_io);

    init_adc();
    init_buzzer();
    init_ultrasonic();
    lcd_init();

    while (true)
    {
        uint32_t now = esp_timer_get_time() / 1000;
        buzzer_tick(now);
        switch (currentState)
        {
        case GameState::MENU:
            updateMenu();
            break;
        case GameState::INTRO:
            startIntro();
            break;
        case GameState::PLAYING:
            updateGame();
            break;
        case GameState::WIN:
            updateWin();
            break;
        case GameState::DEATH_ANIMATION:
            updateDeathAnimation();
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}