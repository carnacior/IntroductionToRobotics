# Homework 5: Stop the Counter!

For this homework, I built a reaction-based game using the ESP32, a 74HC595 shift register, a four-digit seven-segment display, and a joystick. The game displays a target number, and the player must start a countdown from 9999 and stop it as close to the target as possible. I used DeepSeek to help refine the non-blocking state machine, the real randomization for the value and to play the winning and losing songs.

## Hardware Connections
*   **74HC595 Shift Register:**
    *   Data (DS): GPIO 23
    *   Shift Clock (SHCP): GPIO 18
    *   Latch (STCP): GPIO 22
*   **Display Digits (D1-D4):** GPIO 25, 26, 27, 33
*   **Joystick:**
    *   X-axis (VRx): GPIO 34 (used for UP/DOWN)
    *   Y-axis (VRy): GPIO 35 (unused in this game)
    *   Button (SW): GPIO 32
*   **Passive Buzzer:** GPIO 19 (via 220Ω resistor)

## Circuit Schematic & Photos
![Circuit Schematic](./media/schematic.png)
![Breadboard](./media/breadboard.png)
![Assembled Circuit](./media/poza1.jpeg)
![Assembled Circuit2](./media/poza2.jpeg)

## Video Demonstration
[Click here to watch the video demonstration](https://youtu.be/0rNg3cKINfA?si=JXTzwE6HwE5Fy9aF)

## Game Mechanics & Controls
*   **Initial State:** The game starts with a random target number displayed (e.g., `5.000`).
*   **Start (Joystick UP):** Starts the countdown from `9.999`.
*   **Stop (Joystick Button):** Freezes the countdown. The game calculates the absolute error and prints it to the Serial Monitor.
*   **Reset (Joystick DOWN):** Resets the game to the initial state and generates a new random target.

## Key Design Decisions & Implementation Details

### 1. State Machine & Non-Blocking Logic
The game uses an `enum` (`GameState`) to manage its phases: `STATE_IDLE`, `STATE_COUNTING`, and `STATE_STOPPED`. There are no `delay()` calls in the `loop()`. All timing operations (the countdown at 1ms intervals, the joystick polling at 50ms, and the display multiplexing at 2ms) are handled independently using `millis()`. This ensures the display remains continuously refreshed and the button is always responsive.

### 2. Display Formatting & Leading Zeros
To meet the requirements, leading zeros are suppressed (e.g., `0042` is displayed as blank, blank, `4`, `2`). The value `0` is still displayed as a single visible digit. This is implemented in the `updateDisplay()` function using a `leadingZero` boolean flag.

### 3. Bitwise Display Control & Decimal Point (Bonus)
All display manipulation is done using bitwise operations on `uint8_t` patterns. To simulate a real timer (e.g., `5.000`), the Decimal Point (DP) is illuminated using a bitmask. The DP corresponds to bit 0, so we use the bitwise OR operator (`|`) to set it without altering the rest of the digit's segments: 
`displayBuffer[0] = byteEncodings[digit] | 0b00000001;`

### 4. Random Targets (Bonus)
To make the game replayable, the target number is randomized between 1000 and 8000 at startup and on every reset. The `randomSeed()` function is initialized using the floating analog noise from the joystick's X-axis, ensuring a different sequence of random numbers every time the board is powered on.

### 5. Non-Blocking Audio Feedback (Bonus)
The game features a non-blocking sound system. If the player stops with an error of less than 50, a "Win" melody is played. Otherwise, a "Lose" melody is played. The audio is driven by a `millis()`-based state machine (`updateMelody()`), which plays notes sequentially without blocking the countdown or the display refresh. Still, when the notes are being played we can notice a subtle flicker on the display, since there are only 4 notes in each song, this remains acceptable and playable, we can even view it as a more amplified effect of the song.
