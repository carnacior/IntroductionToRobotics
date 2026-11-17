# Homework 6: Three-Floor Elevator Controller

For this homework, I built an event-driven three-floor elevator control system using the ESP32 and native ESP-IDF. The system responds to physical floor requests, simulates door operations and movement, and provides visual and audible feedback. It uses a queue to remember requests received while the elevator is busy and services them afterward in a first-in-first-out manner. I used DeepSeek to help refine the FreeRTOS state machine, the non-blocking queue logic, and the hardware abstraction for the shift register.

## Hardware Connections
*   **74HC595 Shift Register (Single-digit Display):**
    *   Data (DS): GPIO 18
    *   Shift Clock (SHCP): GPIO 19
    *   Latch (STCP): GPIO 21
    *   *Note: The display is common-cathode, and I used 1kΩ current-limiting resistors for the segments.*
*   **Floor Request Buttons (Internal Pull-ups enabled):**
    *   Floor 1: GPIO 32
    *   Floor 2: GPIO 33
    *   Floor 3: GPIO 25
*   **LEDs (with 220Ω resistors):**
    *   Request F1: GPIO 26
    *   Request F2: GPIO 27
    *   Request F3: GPIO 14
    *   Movement Indicator: GPIO 13
*   **Passive Buzzer:** GPIO 4 with 220Ω resistor(driven via LEDC/PWM)
*   **100nF Ceramic Decoupling Capacitor** on the VCC and GND for stability

## Circuit Schematic & Photos
![Circuit Schematic](./media/schematic.png)
![Breadboard](./media/breadboard.png)
![Assembled Circuit](./media/image.jpeg)

## Video Demonstration
[Click here to watch the video demonstration](https://youtu.be/FYEzOrHsEo0?si=QwYXEwu-tekSTcN0)

## Elevator Mechanics & Controls
*   **Initial State:** The elevator starts at Floor 1, stationary, with doors open. The display shows `1`.
*   **Floor Requests:** Pressing buttons 1, 2, or 3 registers a request in the queue and lights up the corresponding LED along with its corresponding sound cue. If the elevator is busy, requests are saved and serviced after the current journey.
*   **Movement Simulation:** Once a target is set, doors "close" (simulated via state delay). The elevator moves floor by floor (e.g., 1 -> 2 -> 3), updating the display at each step and blinking the movement LED.
*   **Arrival:** When the target is reached, doors "open", an arrival tone plays, the request LED turns off, and the elevator enters the IDLE state.

## Key Design Decisions & Implementation Details

### 1. Safe GPIO Selection
I deliberately avoided using certain ESP32 pins to ensure reliable booting and operation. I avoided GPIO 6-11 (connected to internal SPI flash), GPIO 0, 2, 5, 12, and 15 (bootstrapping pins where external hardware can prevent the board from booting), and GPIO 34-39 (input-only pins that cannot drive LEDs or the buzzer). The chosen pins are standard, safe GPIOs that support the required input, digital output, and PWM functionalities.

### 2. Event-Driven State Machine & Non-Blocking Logic
The system is built around a robust `enum class ElevatorState` (`IDLE_DOORS_OPEN`, `DOORS_CLOSING`, `MOVING_UP`, `MOVING_DOWN`, `DOORS_OPENING`). Instead of blocking the processor with `vTaskDelay` for long durations, the main loop ticks every 20ms to increment a `stateTicks` counter. This ensures the display remains continuously refreshed, the movement LED blinks smoothly, and button presses are constantly polled without freezing the system.

### 3. Request Queue Management (FIFO)
To handle multiple requests while the elevator is moving, I implemented a simple First-In-First-Out array-based queue (`requestQueue[3]`). The `enqueueRequest()` function prevents duplicate entries and ignores requests for the floor the elevator is already at. Upon reaching a destination, the queue shifts left (`requestQueue[i] = requestQueue[i + 1]`), popping the serviced floor and clearing its corresponding LED.

### 4. Bitwise Display Control & Shift Register
All display segment encoding is handled via `uint8_t` bitmasks. The `writeDisplay()` function manually bit-bangs the 74HC595 by shifting out the bits from MSB to LSB using bitwise operators (`(pattern >> i) & 0x01`). No external seven-segment libraries were used, ensuring full control over the shift register's latch and clock signals.

### 5. Non-Blocking Debouncing (FreeRTOS)
Instead of using Arduino's `millis()`, I utilized native ESP-IDF FreeRTOS functions (`xTaskGetTickCount()`). The buttons are polled in the main loop, and edge detection (checking if `lastBtn == 1` and `currentBtn == 0`) is combined with a 50-tick (50ms) debounce window. This prevents multiple accidental triggers from a single press.

### 6. Audio & Visual Feedback
The passive buzzer is controlled via the ESP32's LEDC hardware timer. It generates distinct non-blocking tones for door closing (double beep) and floor arrival (single long beep). The movement LED uses a toggle variable updated every 250ms based on tick counts, creating a continuous blink effect only when the elevator state is `MOVING_UP` or `MOVING_DOWN`.

### Bonus - Shift Register usage
As the last homework included using a shift register along with a 7-segment display, I found it easier to reuse the concept here too. This way I can reduce the number of wires and preserve valuable GPIO pins on the ESP32. A standard 7-segment display requires 7 or 8 dedicated GPIOs to drive the segments directly, whereas the 74HC595 only requires 3 pins (Data, Latch, and Clock). This is crucial for this project, as it leaves plenty of free pins for the three floor buttons, the four LEDs, and the buzzer without running out of GPIOs.

Furthermore, it results in a much cleaner and more organized breadboard layout, as the 8 wires from the display connect locally to the shift register, keeping the wiring from crossing the entire board. Finally, it provides easy scalability; if I ever wanted to upgrade to a multi-digit display, I could simply daisy-chain another 74HC595 using the exact same 3 ESP32 pins.

From a software perspective, it also creates a neat hardware abstraction layer. By using the writeDisplay() function with bitwise operations, the main game logic doesn't need to know anything about the physical wiring; it just sends an 8-bit pattern, making the code highly modular and easy to port to other projects.
