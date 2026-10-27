# Homework 3: Fan Control and Status Panel

For this homework I built a simplified fan control and status panel using the ESP32. I used DeepSeek to help me refine the code logic (the bonus part for hysteresis adn smoothing) and to troubleshoot when the code seemed a bit off. The entire project is implemented on a single, fixed circuit without requiring any rewiring between tasks.

## Hardware & Pinout
*   **Built-in LED (Heartbeat):** GPIO 2
*   **External LED (Fan output):** GPIO 18 (via 220Ω resistor)
*   **Potentiometer (Speed control):** GPIO 34 (powered at 3.3V)
*   **RGB LED (Status):** Common Cathode - R: GPIO 25, G: GPIO 26, B: GPIO 27 (each via 220Ω resistor)
*   **Passive Buzzer (Sound):** GPIO 23 (via 220Ω resistor)

## Circuit Schematic and breadboard
![Circuit Schematic](./media/schematic.png)
![Assembled Circuit](./media/breadboard.png)

## Assembled Circuit
![Assembled Circuit](./media/poza1.jpeg)
![Assembled Circuit](./media/poza2.jpeg)
![Assembled Circuit](./media/poza3.jpeg)

## Video Demonstration
[Click here to watch the video demonstration]([LINK_AICI_LA_VIDEO](https://youtu.be/mvbWHAaVKR8))

## Features & Implementation
*   **System Heartbeat:** The built-in LED blinks every 250ms using `millis()`, independently of the rest of the code.
*   **Fan Speed Control:** `analogRead()` reads the potentiometer (0-4095) and uses `map()` to control the external LED's PWM (0-255).
*   **RGB Status Indicator:** The ADC range is divided into three zones. Lower third = Blue, middle third = Yellow, upper third = Red.
*   **Sound Notifications:** Alittle musical sound cue plays only when the potentiometer *enters* the upper third zone. It is non-blocking and doesn't repeat while staying in the zone.
*   **Serial Debugging:** Prints the ADC value, the mapped PWM value, and the current status level every 500ms.
*   **Bonus (Smoothing & Hysteresis):** To prevent flickering at zone boundaries, the ADC reading is averaged over 10 samples. Additionally, a `buffer` of 50 is used for the thresholds (hysteresis) so the state only changes when the value clearly crosses into the next zone. I also made the sound of the buzzer something similar to what an electrical appliance would make, mainly a washing machine, ignoring the tone of the buzzer which is a bit aggresvie compared to a real life example.
