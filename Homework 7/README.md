# Homework 7: Five Nights at Freddy's 4 - ESP32 Hardware Edition

## Project Overview
For this homework, I designed and implemented a hardware-based adaptation of the popular horror game **Five Nights at Freddy's 4**, using the ESP32 and native ESP-IDF. I chose this specific game since I have been a FNAF fan since the first game came out and I thought it might bring out the most fun out of this homework given the hardware limitations. In addition, I think any fan would love to play the game with real life feedback from sensors kinda like the VR version. The project simulates the core mechanics of the game: managing limited resources (flashlight battery) while monitoring audio cues to survive until 6 AM.

To make the game playable in a live demonstration, the in-game time is scaled down: **in DEMO mode 1 in-game hour equals 15 real seconds**, while the **FULL mode** uses 60 real seconds per hour. The demo can be taken as a tutorial as well. The game features a minimalist map (the player's room, two hall doors, and a closet) and custom-made characters for the animatronics (Bonnie, Chica, and Foxy) and the player (Crying Child).

I used Claude (Anthropic) as a coding assistant during development, mainly for code reviews, the LCD refresh strategy, the non-blocking buzzer queue and the dice-based animatronic AI. I wrote and tested the game on my own hardware, and I designed the map, the characters and the game rules myself.

<div align="center">
  <table>
    <tr>
      <td align="center"><img src="./media/foxy.png" width="120"><br>Foxy</td>
      <td align="center"><img src="./media/cc.png" width="120"><br>Crying Child</td>
    </tr>
    <tr>
      <td align="center"><img src="./media/bonnie.png" width="120"><br>Bonnie</td>
      <td align="center"><img src="./media/chica.png" width="120"><br>Chica</td>
    </tr>
  </table>
</div>

## Objective
*  Like all the games, you have to survive against haunted animatronics in an absurdly inconvenient way. In our scaled down game we are the Crying Child, a kid terrified by real life animatronics who is constantly bullied by his older brother, therefore having nightly nightmares about them. In those nightmares we have to fend against the three animatronics: Bonnie, Chica and Foxy.
*  Our only tool is the flashlight which is activated with real light shone on the photoresistor. First we have to choose using the joystick the difficulty level and game duration (DEMO or FULL), then hit the button for start.
*  From the centre we can view the closet where Foxy may appear, when he does (using the flashlight) we have to shut the doors in his face to make him go away by putting our hand in front of the ultrasonic sensor. By using the joystick to go either left or right we can view the halls where Bonnie and Chica roam. Here, the sound is crucial, we have to firstly listen for their footsteps, they may be at the end of the hall or right at our door. If while standing at the door we hear the breathing sound we MUST close the door and NOT shine our light to defend our butts. If there is no breathing we can still check with the flashlight to see if something is lurking at the end of the hall, which will make them go back where they came from. We have to use these tactics until the clock strikes 6 AM, when dawn comes and shines its light in the horrid dark of the house, ending our nightmare (only for now...).
*  After either a successful or tragic run we are sent back to the start menu, from where we can replay.

## Hardware Connections
*   **16x2 LCD (HD44780, 4-bit mode):**
    *   RS: GPIO 13
    *   E (Enable): GPIO 14
    *   D4: GPIO 15
    *   D5: GPIO 16
    *   D6: GPIO 17
    *   D7: GPIO 19
    *   *Note: RW is permanently connected to GND (write-only), the contrast (V0) is set with a potentiometer, and the backlight is powered through a current-limiting resistor. The LCD itself is powered from 5V.*
*   **Passive Buzzer:** GPIO 4 (driven via LEDC/PWM)
*   **Photoresistor (LDR):** GPIO 34 (ADC1 channel 6)
    *   *Voltage divider: LDR between 3.3V and GPIO 34, 10kΩ resistor between GPIO 34 and GND.*
*   **Joystick (powered from 3.3V):**
    *   X-axis (VRx): GPIO 35 (ADC1 channel 7)
    *   Button (SW): GPIO 32 (internal pull-up enabled)
*   **HC-SR04 Ultrasonic Sensor (powered from 5V):**
    *   TRIG: GPIO 5
    *   ECHO: GPIO 18, through a voltage divider (2.2kΩ in series, 3.3kΩ to GND) so the ESP32 never sees 5V

## Circuit Schematic & Photos
![Circuit Schematic](./circuit/schematic.png)
![Breadboard](./circuit/breadboard.png)
![Assembled Circuit](./media/poza.jpeg)

## Video Demonstration
[Click here to watch the video demonstration](https://youtu.be/4DckNHdQGEw)

## Game Design

### Screen layout
The 16x2 LCD is split into a small HUD on the left and the map on the right (see the sketch below).

![layout](./media/layout.png)

```
col: 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15
r0 : B . | . _ _ _ _ / F \  _  _  _  _  .
r1 : C h | N . . D . . K .  .  D  .  .  H
```
*   **B** = flashlight battery, **C** = clock icon, **h** = current hour (0-6), **|** = separator
*   **N / H / F** = Bonnie / Chica / Foxy, **K** = the Crying Child, **D** = hall doors (half-open)
*   The child moves between the center (closet view) and the two halls (columns 7 and 11) when the joystick is moved.
*   Doors are drawn half-open by default and become straight lines when closed.
*   Animatronics are only drawn while the flashlight is shining toward them, otherwise their place stays empty.

### Game States
`MENU -> INTRO -> PLAYING -> WIN or DEATH_ANIMATION -> MENU`
*   **Menu:** joystick left/right selects DEMO or FULL, the joystick button starts the night.
*   **Intro:** a short "NIGHT DEMO / 12:00 AM" card.
*   **Playing:** the actual game, from 12 AM to 6 AM.
*   **Win:** the 6:00 AM screen with the child and the digital alarm clock sound.
*   **Death animation:** the animatronic that got us walks towards the child and turns into a tombstone with a ghost above it, accompanied by the jumpscare sound.

### Difficulty Modes
| | DEMO | FULL |
|---|---|---|
| Length of one hour | 15 s | 60 s |
| Bonnie activates at | hour 1 | hour 0 |
| Chica activates at | hour 1 | hour 1 |
| Foxy activates at | hour 2 | hour 2 |
| Flashlight time per battery row | 12 s | 40 s |
| Foxy: time to react / door hold time | 12 s / 3 s | 8 s / 2 s |
| Hall animatronics' dice | normal | twice as slow (hours are 4x longer) |

FULL introduces the animatronics gradually (Bonnie first, then Chica, then Foxy), so the first minutes teach the mechanics before the pressure builds up.

## Game Mechanics & Hardware Controls
The game maps the physical hardware components directly to the game's mechanics:
*   **The Flashlight (Photoresistor):** The player shines a real flashlight on the LDR to light up the current view. Light reveals Bonnie, Chica or Foxy if they are in front of us. Light scares away Bonnie and Chica if they are far away (after being lit for about 0.8 s), but if they are already at the door, using the light while the door is open means you're toast. The flashlight only works while the battery has charge.
*   **Looking Around (Joystick X-Axis):** Moving the joystick left or right moves the player from the center (closet) to the left or right hall.
*   **Closing Doors (Joystick Button):** Holding the joystick button closes the door on the currently viewed hall. If an animatronic is at that door, keeping it closed for 2 seconds makes it leave.
*   **Foxy in the Closet (HC-SR04 Ultrasonic Sensor):** When Foxy is in the closet, the player must hold a hand closer than 10 cm to the ultrasonic sensor to "close the closet door" and keep it closed long enough to send him away. If we are too slow, he attacks.
*   **Battery (HUD):** The battery has 5 rows and loses one every few seconds of flashlight use. Closing the closet door when Foxy is not even there also costs battery, at half the flashlight's rate, so spamming it is a bad idea.
*   **Audio Cues (Buzzer):** The buzzer is crucial for survival. It plays:
    *   *Footsteps:* When an animatronic moves. Bonnie has a low pitch and Chica a high pitch, so the player can tell which side the danger comes from.
    *   *Breathing sounds:* When an animatronic is at your door (listen closely and close the door without using the light).
    *   *Jumpscare / Game Over:* When you fail to block an attack.
    *   *Victory / 6 AM:* When you manage to stay alive for the whole night. It is the classic buzzer alarm of a digital clock.
    *   *Menu feedback:* Short beeps when moving through the menu and starting the game.
*   **Late-game tricks:** From hour 4, Bonnie and Chica start to cheat: fake footsteps without moving, stepping back after approaching, or rushing straight from the end of the hall to the door. In the **last 30 real seconds** of the night they become more aggressive, for a tense but manageable finale.

## Hardware Requirements
*   ESP32 Development Board
*   1x 16x2 LCD (HD44780) + contrast potentiometer
*   1x Photoresistor (LDR) + 10kΩ resistor (for the voltage divider)
*   1x HC-SR04 Ultrasonic Sensor (for Foxy) + 2.2kΩ and 3.3kΩ resistors (echo voltage divider)
*   1x Analog Joystick (X-axis and SW button)
*   1x Passive Buzzer
*   Breadboard, jumper wires, and appropriate current-limiting resistors.

## Key Design Decisions & Implementation Details

### 1. Safe GPIO Selection
The LCD uses six output pins, the buzzer one PWM pin, and the ultrasonic sensor one output and one input. The LDR and the joystick axis use **GPIO 34 and 35**, which are input-only pins on ADC1, so they are a perfect fit for analog reads (ADC1 also stays usable if Wi-Fi is ever enabled). I avoided GPIO 6-11 (internal flash). GPIO 15 (LCD D4) and GPIO 5 (HC-SR04 TRIG) are bootstrapping pins that are only sampled at reset; the connected inputs do not force a conflicting level at that moment, and the board boots normally.

### 2. A Bit-Banged 4-bit LCD Driver
I implemented the HD44780 4-bit protocol by hand with GPIO calls: each byte is sent as two nibbles with an Enable pulse, with a 1 ms pause after each written character. My LCD loses sync easily without it, so the game never draws only on change: every screen is rebuilt in a 2x16 **frame buffer** and written to the LCD in full at a constant rate (150 ms on the menu, death and win screens, and a forced full redraw every 400 ms during gameplay). Between those refreshes, the screen is also redrawn immediately when the frame changes, so doors and the child react without noticeable delay. The custom characters are also reloaded periodically as a safety net.

### 3. Custom Character Memory Budget
The LCD can store only 8 custom 5x8 characters at once. They are allocated as: clock, battery, child, Bonnie, Chica, Foxy and two door characters (left and right). To make everything fit:
*   The **battery** uses a single slot which is rewritten whenever the charge level drops, instead of using one slot per level.
*   In the death animation the two **door slots are reused** for the tombstone and the ghost, since doors are not drawn on that screen.

### 4. Non-Blocking Architecture
The main loop ticks every 20 ms and calls the update function of the current state. All game timing (hours, battery, animatronic dice, door timers, Foxy windows) is based on `esp_timer_get_time()` timestamps and elapsed-time checks, never on long delays. The **buzzer is non-blocking** too: sounds are queued as notes in a 32-slot ring buffer (frequency + duration, with frequency 0 for silence) and a `buzzer_tick()` function, called on every loop iteration, switches the LEDC output to the next note when the current one is over. This way footsteps, breathing and the victory alarm never freeze the game. The queue is cleared when a night starts and when the game ends, so old sounds never leak into the jingles. The only short blocking parts are the LCD's per-character pauses and the ultrasonic measurement, which is polled with a short timeout (see the limitations below).

### 5. Sensor Integration
*   **Photoresistor:** the 12-bit ADC value is compared with a threshold to decide whether the flashlight is on, and the flashlight is forced off when the battery is empty.
*   **Ultrasonic sensor:** measured every 100 ms. To avoid flickering, the closet door uses *hysteresis* and *debouncing*: it closes immediately when a hand is closer than 10 cm, but it only reopens after 3 consecutive readings without a hand (or farther than 13 cm). A measurement is skipped if the ECHO pin is still high from the previous one. This way a single missed reading cannot reset Foxy's timer.
*   **Joystick:** thresholds with dead zones for the X axis; the button is read as a *held* control for the doors and with edge detection in the menu. When returning to the menu, the stored "last" input states are synchronized with the real ones, so a button that is still held cannot start a new game by itself.

### 6. Foxy: A Timed State Machine
Foxy uses the states `INACTIVE -> HIDING -> IN_CLOSET -> COOLDOWN`. When he enters the closet, the player has a limited time window to hold the door closed (by hand over the sensor) for a continuous required time. The hold timer resets if the door opens. If the window runs out, the jumpscare starts; if the player succeeds, Foxy goes on cooldown and returns later.

### 7. Bonnie & Chica: A Dice-Based AI
Instead of fixed timers, each hall animatronic makes a "dice roll" at slightly random intervals (the interval varies by +-35% every time). If the roll comes out under their *aggression level* (a value out of 20 that grows with the hour and differs for each character), they make a move through the phases `INACTIVE -> FAR -> MID -> AT_DOOR`. This is similar to how the original games work and it makes the sequences feel organic instead of mechanical. Bonnie is steady and methodic (frequent rolls, slow growth in aggression), while Chica is unpredictable (rarer rolls, but higher aggression late in the night, and more fakes). When an animatronic is at the door it has 10 seconds before attacking, and it leaves if the door is held closed for 2 seconds.

### 8. Deceptive Moves & the Finale
From hour 4, a successful roll can turn into a trick: fake footsteps with no movement, a step back from the middle of the hall, or a rush from the far end straight to the door. During the last 30 real seconds of the night the animatronics roll more often and with a higher aggression level, but to keep the finale manageable, Foxy is not allowed to enter the closet while a hall animatronic is at the door (and the other way around).

### 9. A Single Difficulty Table
All the parameters that differ between DEMO and FULL (hour length, battery drain, activation hours, Foxy timings, dice speed and cooldowns) live in one `Difficulty` struct instance per mode. The rest of the code reads from the selected one, so balancing the game means editing one table instead of searching for scattered conditions.

### 10. Resource Management
The flashlight battery adds a real decision to every light use. Foxy's closet door also costs battery when it is closed for nothing, which stops the player from simply holding a hand over the sensor all night. The consumption is accumulated in doubled units, so the half cost of the closet door needs no floating point.

### Known Limitations
*   Each full LCD redraw takes about 35 ms because of the per-character pauses.
*   The ultrasonic measurement is polled (busy-waiting with a short timeout) instead of using interrupts or the RMT peripheral.
*   The light threshold is fixed, so it may need to be changed for a different room's lighting.

## Bonus Features
Following the bonus ideas from the assignment, the project includes:
*   **More complex gameplay:** three different enemy types with different counters (Foxy's timed closet mechanic against Bonnie's and Chica's door-and-light mechanics), a resource that makes choices matter, and deceptive moves in the late game.
*   **Levels / increasing difficulty:** the night is split into six hours with growing aggression for Bonnie and Chica, gradual introduction of the animatronics in FULL mode, and an intense final 30 seconds.
*   **Multiple game modes:** DEMO (fast, also works as a tutorial) and FULL (a longer, gradually building night), selectable from the start menu.
*   **Advanced sounds:** a non-blocking note queue producing context-dependent audio: different pitches for each animatronic's footsteps and breathing, the jumpscare sound, the victory alarm and menu feedback.
*   **Advanced graphics:** dynamic CGRAM updates (the battery drains by rewriting its slot, door slots are reused for the tombstone and ghost) and a custom death animation for each animatronic.
*   **Other original features:** the closet door wasting battery, the Foxy/hall animatronics fairness rule in the finale, and the late-game tricks.
