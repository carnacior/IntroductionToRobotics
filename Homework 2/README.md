# Homework 2: Basic Electrical Circuits
Fot this homework I used DeepSeek to help me reasses my calculations as I have missed a few comas here and there. For each task I designed the circuit in Falstad (screenshot and text file), wrote the calculations on paper, noted the component values and the required values and concise explanations.

## Task 1
**Components used:** 
*   A 5V DC power source
*   Two 100 Ohm Resistors
*   A red LED

![Task 1 Circuit](./images/figure1.png)

![Task 1 Math](./images/math1.jpeg)

**Results:**
*   Current = 16mA
*   Voltage drop = 1,6V
*   Dissipated power = 0,0256W
*   1,6 * 2 + 3,2 = 5V (KVL)

## Task 2
**Components used:** 
*   A 9V DC power source
*   Branch 1: A 660 Ohm resistor and a red LED
*   Branch 2: A 520 Ohm resistor and a red LED

![Task 2 Circuit](./images/figure2.png)

![Task 2 Math](./images/math2.jpeg)

**Results:**
*   I1 (660Ω) = 10.9mA
*   I2 (520Ω) = 13.8mA
*   Total current (KCL) = 24.7mA
*   P1 = 78.48 mW (0.078W)
*   P2 = 99.36 mW (0.099W)
*   7.2V + 1.8V = 9V (KVL)

## Task 3
**Components used:** 
*   A 12V DC power source
*   A push button
*   Two 220 Ohm resistors
*   Two 100µF capacitors
*   A red LED

I used the values from the second course as the requirements are similar. After a first look, I’ve noticed that the parallel capacitor circuit takes longer to charge and discharge them into the led, as for the in series one, the situation is the opposite for both phenomena. 
I chose the 50% threshold as there are pretty similar values in both charts at exactly 0.7 t. After experimenting in Falstad the timers actually came out very close to the written result, the only little exception being the parallel discharge one. 

Parallel circuit:
![Task 3 Circuit](./images/figure3.png)

Series circuit:
![Task 4 Circuit](./images/figure4.png)

![Task 3 Math](./images/math3.jpeg)

![Task 4 Math](./images/math4.jpeg)

**Falstad statistics:**

**Parallel charge**

![](./images/ss11.png)
![](./images/ss12.png)

**Parallel discharge**

According to my calculations this should've lasted for around 62ms but here it did for almost 77.

![](./images/ss21.png)
![](./images/ss22.png)
![](./images/ss23.png)
![](./images/ss24.png)

**Series charge**

![](./images/ss31.png)
![](./images/ss32.png)

**Series discharge**

![](./images/ss41.png)
![](./images/ss42.png)
![](./images/ss43.png)
![](./images/ss44.png)

**Results (Calculations):**

*   **Parallel Configuration (\(C_{eq} = 200\mu F\)):**
    *   C_eq1 = 200µF
    *   t_charge = 44ms
    *   t_discharge = 88ms
    *   Time to 6V (Charge 0 -> 6) = 30.8ms
    *   Time to 6V (Discharge 12 -> 6) = 61.6ms

*   **Series Configuration (\(C_{eq} = 50\mu F\)):**
    *   C_eq2 = 50µF
    *   t_charge = 11ms
    *   t_discharge = 22ms
    *   Time to 6V (Charge 0 -> 6)  = 7.7ms
    *   Time to 6V (Discharge 12 -> 6) = 15.4ms


## Bonus
I modified the last circuit by adding a wire after R1 that leads right before the LED. After turning the power on the current on that wire flows towards the capacitors, but after they reach their maximum capacity it starts flowing the opposite way. Since now there is a shorter way for the current to flow from the capacitors to the LED, when the button is released I observed that it fades out much quicker as there are no resistor limiting it.


![](./images/bonus1.png)

![](./images/bonus2.png)

