# Homework 7: Five Nights at Freddy's 4 - ESP32 Hardware Edition

## Project Overview
For this homework, I designed and implemented a hardware-based adaptation of the popular horror game **Five Nights at Freddy's 4**, using the ESP32 and native ESP-IDF. I chose this specific game since I have been a FNAF fan since the first game came out and I tought it might bring out the most fun out of this homework given the hardware limitations. In addition, I think any fan would love to play the game with real life feedback from sensors kinda like the VR version. The project simulates the core mechanics of the game: managing limited resources (flashlight) while monitoring audio cues to survive until 6 AM. 

To make the game playable in a live demonstration, the in-game time is scaled down: **1 in-game hour equals 15 real seconds**. The game features a minimalist map (the player's room, two doors, and a closet) and custom-made characters for the animatronics (Bonnie, Chica, and Foxy) and the player (Crying Child).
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
*  Our only tool is the flashlight which is activated with real light shone on the photoresistor. First we have to choose using the joystick out difficulty level and duration of the game and then hit the button for start. 
*  From the centre we can view the closet where Foxy may appear, when he does(using the flashlight) we have to shut the doors in his face to make him go away by putting out hand in front of the ultrasonic sensor. By using the joy stick to go either left of right we can view the halls where Bonnie and Chica roam. Here, the sound is crucial, we have to firstly listen for their footsteps, they may be at the end of the hall or right at our door. If while standing at the door we hear the breathing sound we MUST close the door and NOT shine our light to defend our butts. If there is no breathing we can still check with the flashlight to see if something is lurking at the end of the hall, which will make them go back where they came from. We have to use these tactics until the clock strikes 6 AM, when dawn comes and shines its light in the horrid dark of the house, ending our nightmare(only for now...). 
*  After either a succesful or tragic run we can replay by going back to the start menu.

## Game Mechanics & Hardware Controls
The game maps the physical hardware components directly to the game's mechanics:
*   **The Flashlight (Photoresistor):** The player uses a real flashlight over the LDR to simulate checking the halls and the closet. Light scares away Bonnie and Chica, but if they are too close, it might mean you're toast.
*   **Looking Around (Joystick X-Axis):** Moving the joystick left or right moves the player from the center (closet) to the left or right hall.
*   **Closing Doors (Joystick Button):** Pressing the joystick button closes the door on the currently viewed hall.
*   **Foxy in the Closet (HC-SR04 Ultrasonic Sensor):** When Foxy is in the closet, the player must place their hand in front of the ultrasonic sensor to "close the closet door" and block him for 2 seconds.
*   **Audio Cues (Buzzer):** The buzzer is crucial for survival. It plays:
    *   *Breathing sounds:* When an animatronic is at your door (listen closely and close the door without using the light).
    *   *Footsteps:* When an animatronic moves.
    *   *Jumpscare / Game Over:* When you fail to block an attack.
    *   *Victory/ 6AM:* When you manage to stay alive for the whole night. It is the classic buzzer alarm of a digital clock.
*   **The Clock (7-Segment Display):** Displays the current in-game hour (from 0 to 6). Surviving until 6 AM means winning the game. The display is exactly what an actual clock would use, adding a fine touch to the mechanic.

## Hardware Requirements
*   ESP32 Development Board
*   1x Photoresistor (LDR) + 10kΩ resistor (for the voltage divider)
*   1x HC-SR04 Ultrasonic Sensor (for Foxy)
*   1x Analog Joystick (X-axis and SW button)
*   1x 74HC595 Shift Register + 7-Segment Display (for the clock)
*   1x Passive Buzzer
*   LEDs (optional, for visual feedback on doors/animatronics)
*   Breadboard, jumper wires, and appropriate current-limiting resistors.

## Screen layout
![layout](./media/layout.png)
