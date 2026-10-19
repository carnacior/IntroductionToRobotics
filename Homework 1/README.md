# Homework 1: Basic Electrical Circuits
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



**Results (Calculations):**

*   **Parallel Configuration (\(C_{eq} = 200\mu F\)):**
    *   \(\tau_{charge} = 220\Omega \times 200\mu F = 44ms\)
    *   \(\tau_{discharge} = 440\Omega \times 200\mu F = 88ms\)
    *   Time to 6V (Charge) = \(0.7 \times 44ms\) = **30.8ms**
    *   Time to 6V (Discharge) = \(0.7 \times 88ms\) = **61.6ms**

*   **Series Configuration (\(C_{eq} = 50\mu F\)):**
    *   \(\tau_{charge} = 220\Omega \times 50\mu F = 11ms\)
    *   \(\tau_{discharge} = 440\Omega \times 50\mu F = 22ms\)
    *   Time to 6V (Charge) = \(0.7 \times 11ms\) = **7.7ms**
    *   Time to 6V (Discharge) = \(0.7 \times 22ms\) = **15.4ms**
