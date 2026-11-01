# Homework 4: Smart Lamp Controller

For this homework, I implemented the Smart Lamp Controller from Laboratory 3. The system uses a single pushbutton to cycle through five operating modes (OFF, DIM, FULL, BLINK, and a bonus BREATHE mode) and features a non-blocking system heartbeat. I used DeepSeek to help me structure the interrupt-assisted polling logic and to debug a deadlock issue related to the state validation flags.

## Hardware Connections
*   **Pushbutton:** GPIO 21 (configured as `INPUT_PULLUP`, active-LOW, connected to GND)
*   **External LED (Lamp):** GPIO 18 (via 220Ω resistor)
*   **Built-in LED (Heartbeat):** GPIO 2

## Circuit Schematic
![Circuit Schematic](./images/schematic.png)

## Breadboard
![Circuit Schematic](./images/poza.jpeg)
![Circuit Schematic](./images/breadboard.png)

## Video Demonstration
[Click here to watch the video demonstration]([LINK_AICI_LA_VIDEO](https://youtu.be/GkLoSPVKxRM?si=TaVwrkWhzuAg7oK2))

## Key Design Decisions & Implementation Details

### 1. Operating Modes & State Machine
The lamp uses an `enum` (`LampMode`) to store its state. A short press advances the mode using a modulo operation `(currentMode + 1) % 5`. 
*   OFF = 0 PWM
*   DIM = 64 PWM (~25%)
*   FULL = 255 PWM (100%)
*   BLINK = Toggles between 0 and 255 every 500ms.
*   BREATHE (Bonus) = Smoothly fades up and down using PWM.

### 2. Non-Blocking Timing
There are no `delay()` calls in the `loop()`. The BLINK mode, the BREATHE mode, and the system heartbeat are entirely driven by `millis()`. This ensures that the button remains highly responsive and the heartbeat continues independently of the lamp's state.

### 3. Debouncing & Short/Long Press Detection
The button is debounced in software using a 30ms window. 
*   **Short Press:** Detected upon button *release*, provided a long press was not handled.
*   **Long Press:** If the button is held for `>= 1000ms`, the lamp is immediately forced to `OFF`. A boolean flag (`longPressHandled`) ensures that releasing the button after a long press does not trigger a mode change.

### 4. Interrupt-Assisted Button Handling (Checkpoint 4)
Instead of constantly polling the GPIO, a `FALLING` edge interrupt is attached to GPIO 21. 
*   The ISR (`handleButtonInterrupt`) is kept extremely short and marked with `IRAM_ATTR`; it only sets a `volatile bool buttonInterrupted` flag.
*   To prevent a deadlock (where the debounce timer would never finish because the interrupt flag was cleared before the state was validated), I introduced a `checkingButton` boolean. 
*   The main `loop()` only reads the GPIO if `buttonInterrupted` is true or if the button is currently held down (`buttonState == LOW`).

### 5. Bonus: Breathing Effect
Added a new mode that gradually increases and decreases the LED brightness. It uses a `fadeAmount` variable that flips its sign when `breathBrightness` hits the limits (0 or 255). The timing is handled by `millis()` every 30ms, keeping the main loop completely non-blocking.
