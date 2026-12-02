# Homework 7: Five Nights at Freddy's 4 - ESP32 Hardware Edition

## 📌 Project Overview
For this homework, I designed and implemented a hardware-based adaptation of the popular horror game **Five Nights at Freddy's 4**, using the ESP32 and native ESP-IDF. The project simulates the core mechanics of the game: managing limited resources (flashlight and doors) while monitoring audio cues to survive until 6 AM. 

To make the game playable in a live demonstration, the in-game time is scaled down: **1 in-game hour equals 15 real seconds**. The game features a minimalist map (the player's room, two diagonal doors, and a closet) and custom-made characters for the animatronics (Bonnie, Chica, and Foxy).

## 🎮 Game Mechanics & Hardware Controls
The game maps the physical hardware components directly to the game's mechanics:
*   **The Flashlight (LDR / Photoresistor):** The player uses a real flashlight over the LDR to simulate checking the halls. Light scares away Bonnie and Chica, but if they are too close, the light won't save you.
*   **Looking Around (Joystick X-Axis):** Moving the joystick left or right changes the player's view from the center (closet) to the left or right hall.
*   **Closing Doors (Joystick Button):** Pressing the joystick button closes the door on the currently viewed hall.
*   **Foxy in the Closet (HC-SR04 Ultrasonic Sensor):** When Foxy is in the closet, the player must place their hand in front of the ultrasonic sensor to "close the closet door" and block him.
*   **Audio Cues (Buzzer):** The buzzer is crucial for survival. It plays:
    *   *Breathing sounds:* When an animatronic is at your door (listen closely and close the door without using the light).
    *   *Footsteps:* When an animatronic moves.
    *   *Jumpscare / Game Over:* When you fail to block an attack.
*   **The Clock (7-Segment Display):** Displays the current in-game hour (from 0 to 6). Surviving until 6 AM means winning the game.

## 🛠️ Hardware Requirements
*   ESP32 Development Board
*   1x Photoresistor (LDR) + 10kΩ resistor (for the voltage divider)
*   1x HC-SR04 Ultrasonic Sensor (for Foxy)
*   1x Analog Joystick (X-axis and SW button)
*   1x 74HC595 Shift Register + 7-Segment Display (for the clock)
*   1x Passive Buzzer
*   LEDs (optional, for visual feedback on doors/animatronics)
*   Breadboard, jumper wires, and appropriate current-limiting resistors.

## 🧠 Key Design Decisions
*   **Minimalist Map & Diagonal Doors:** The game view is centered, with the two hallway doors angled diagonally, mimicking the iconic layout of FNaF 4.
*   **Audio-Driven Gameplay:** Instead of relying purely on visual feedback, the player must use the buzzer's audio cues (specifically the breathing sound) to know when an animatronic is at the door.
*   **Non-Blocking Architecture:** The game uses FreeRTOS and `millis()`/`xTaskGetTickCount()` to ensure that the timer, audio, sensor reading, and display multiplexing all run concurrently without freezing the game loop.
*   **AI Movement:** Each animatronic has a specific behavior pattern. Bonnie and Chica approach from the halls, while Foxy tries to enter through the closet.

## 📸 Media & Demonstration
*(To be added later)*
*   Circuit Schematic
*   Assembled Circuit Photo
*   Video Demonstration
