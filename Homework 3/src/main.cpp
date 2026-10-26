#include <Arduino.h>

const int builtinLedPin = 2; //led intern - heartbeat
const int fanLedPin = 18;    // led extern - ventilator
const int potPin = 34;       // potentiometru
const int buzzerPin = 23;    // buzzer
const int redPin = 25;       // rgb rosu
const int greenPin = 26;     // rgb verde
const int bluePin = 27;      // rgb albastru

const int buffer = 50; //optimizare
int currentZone = 0; 
int previousZone = 0;
const int threshold1 = 1365;
const int threshold2 = 2730; 

bool commonAnode = false; 

//timing
unsigned long previousMillisHeartbeat = 0;
const unsigned long intervalHeartbeat = 250; //heartbeat la 250ms

unsigned long previousMillisSerial = 0;
const unsigned long intervalSerial = 500;    // printat in serial monitor rezonabil

unsigned long previousMillisBuzzer = 0;
bool isBuzzing = false;

bool heartbeatState = LOW;
bool wasInRedZone = false; // pentru cand ajungem in zona rosie


void setColor(int r, int g, int b) { //functie pentru eficientizare la culori rgb
  if (commonAnode) { 
    r = 255 - r; 
    g = 255 - g; 
    b = 255 - b; 
  }
  analogWrite(redPin, r);
  analogWrite(greenPin, g);
  analogWrite(bluePin, b);
}

int readPotSmooth() {
  long sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(potPin);
  }
  return sum / 10;
}


void setup() {
  pinMode(builtinLedPin, OUTPUT);
  pinMode(fanLedPin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  pinMode(redPin, OUTPUT);
  pinMode(greenPin, OUTPUT);
  pinMode(bluePin, OUTPUT);
  
  Serial.begin(115200);
  delay(1000);// delay la pornine deoarece nu se conecteaza instant la monitor, optim dam reset cand e totul in loc ca sa vedem exact de la inceput
  Serial.println("--- Fan Control System Started ---");
}

void loop() {
  unsigned long currentMillis = millis();//timpul curent o singura data pentru toti 
  int potValue = readPotSmooth();// dam valoare la potentiometru - am facut media a 10 valori pentru a diminua sunetul de pe citire

  int pwmValue = map(potValue, 0, 4095, 0, 255);// o mapam mai departe
  
  analogWrite(fanLedPin, pwmValue);

  if (currentZone == 0) {
    if (potValue > threshold1 + buffer) {// in albastru verificam daca urcam
      currentZone = 1;
    }
  } 
  else if (currentZone == 1) {
    if (potValue > threshold2 + buffer) { // in galben verificam daca coboram sau urcam
      currentZone = 2;
    } else if (potValue < threshold1 - buffer) {
      currentZone = 0;
    }
  } 
  else if (currentZone == 2) {
    if (potValue < threshold2 - buffer) {// in rosu verificam daca coboram
      currentZone = 1;
    }
  }
  
  // impart 4095 in 3 parti egale, cam 1365
  String level = "";
  if (currentZone == 0) {
    setColor(0, 0, 255); // blue
    level = "LOW (Blue)";
  } else if (currentZone == 1) {
    setColor(255, 255, 0); // yellow
    level = "MEDIUM (Yellow)";
  } else if (currentZone == 2) {
    setColor(255, 0, 0); // red
    level = "HIGH (Red)";
    
    if (previousZone != 2) {// sunet doar cand intram in zona rosie
      tone(buzzerPin, 100, 80); 
      tone(buzzerPin, 0, 10); 
      tone(buzzerPin, 150, 80); 
      tone(buzzerPin, 0, 10); 
      tone(buzzerPin, 200, 80); 
      tone(buzzerPin, 0, 200); 
      tone(buzzerPin, 300, 200); 
      tone(buzzerPin, 0, 10); 
      tone(buzzerPin, 400, 200); 

      previousMillisBuzzer = currentMillis;
      isBuzzing = true;
    }
  }

  if (isBuzzing && (currentMillis - previousMillisBuzzer >= 880)) {
    noTone(buzzerPin);
    isBuzzing = false;
  }

  if (currentMillis - previousMillisHeartbeat >= intervalHeartbeat) {
    previousMillisHeartbeat = currentMillis;
    heartbeatState = !heartbeatState;
    digitalWrite(builtinLedPin, heartbeatState);
  }

  if (currentMillis - previousMillisSerial >= intervalSerial) {
    previousMillisSerial = currentMillis;
    
    Serial.print("ADC: ");
    Serial.print(potValue);
    Serial.print(" | PWM: ");
    Serial.print(pwmValue);
    Serial.print(" | Level: ");
    Serial.println(level);
  }

  previousZone = currentZone;
}