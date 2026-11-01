#include <Arduino.h>

//pini
const int buttonPin = 21;
const int ledPin = 18;
const int builtinLedPin = 2; 

//moduri
enum LampMode { MODE_OFF, MODE_DIM, MODE_FULL, MODE_BLINK, MODE_BREATHE };
LampMode currentMode = MODE_OFF;

//debounce
const unsigned long debounceDelay = 30;
int lastReading = HIGH;
int buttonState = HIGH;
unsigned long lastDebounceTime = 0;

//long press
unsigned long pressStartTime = 0;
bool longPressHandled = false;
const unsigned long longPressDuration = 1000;

//blink
unsigned long previousMillisBlink = 0;
const unsigned long intervalBlink = 500;
int blinkState = 0;

//breathe
unsigned long previousMillisBreathe = 0;
const unsigned long intervalBreathe = 30; //cat de repede
int breathBrightness = 0;
int fadeAmount = 5; //cu cat creste la fiecare pas

//heartbeat
unsigned long previousMillisHeartbeat = 0;
const unsigned long intervalHeartbeat = 500;
bool heartbeatState = LOW;

//interrupt
volatile bool buttonInterrupted = false;
bool checkingButton = false; 

void IRAM_ATTR handleButtonInterrupt() {
  buttonInterrupted = true; 
}

void setup() {
  pinMode(buttonPin, INPUT_PULLUP);
  pinMode(ledPin, OUTPUT);
  pinMode(builtinLedPin, OUTPUT); //setez pinii
  
  Serial.begin(115200);
  
  lastReading = digitalRead(buttonPin);
  buttonState = lastReading;
  lastDebounceTime = millis();

  attachInterrupt(digitalPinToInterrupt(buttonPin), handleButtonInterrupt, FALLING);
}

void loop() {
  unsigned long currentTime = millis();
  
  //citire si debounce
  if (buttonInterrupted) {
    buttonInterrupted = false;
    checkingButton = true; 
    lastDebounceTime = currentTime;
    lastReading = digitalRead(buttonPin);
  }

  if (checkingButton || buttonState == LOW) {
    int reading = digitalRead(buttonPin);
    
    if (reading != lastReading) {
      lastDebounceTime = currentTime;
    }
    
    if (currentTime - lastDebounceTime >= debounceDelay) { //stare valida
      if (reading != buttonState) {
        buttonState = reading;
        
        if (buttonState == LOW) { 
          pressStartTime = currentTime; //incepem cronometrarea pentru long press
          longPressHandled = false; 
        } 
        else if (buttonState == HIGH) { 
          if (!longPressHandled) {
            currentMode = (LampMode)((currentMode + 1) % 5);
            
            if (currentMode == MODE_BLINK) 
            {
              previousMillisBlink = currentTime;
              blinkState = 0;
              analogWrite(ledPin, blinkState);
            } 
            else if (currentMode == MODE_BREATHE) {
              previousMillisBreathe = currentTime;
              breathBrightness = 0;
              fadeAmount = 5; //incepem de la 0 si mergem in sus
            }
            
            Serial.print("Short press. Mode: ");
            switch (currentMode) {
              case MODE_OFF:     Serial.println("OFF");     break;
              case MODE_DIM:     Serial.println("DIM");     break;
              case MODE_FULL:    Serial.println("FULL");    break;
              case MODE_BLINK:   Serial.println("BLINK");   break;
              case MODE_BREATHE: Serial.println("BREATHE"); break;
            }
          }
        }
      }
      checkingButton = false; 
    }
    lastReading = reading; 
  }

  //verificare long press
  if (buttonState == LOW && !longPressHandled) {
    if (currentTime - pressStartTime >= longPressDuration) {
      currentMode = MODE_OFF;
      longPressHandled = true; 
      Serial.println("Long press detected! Forced to OFF.");
    }
  }

  //cele 5 cazuri
  switch (currentMode) {
    case MODE_OFF:
      analogWrite(ledPin, 0);
      break;
    case MODE_DIM:
      analogWrite(ledPin, 64);
      break;
    case MODE_FULL:
      analogWrite(ledPin, 255);
      break;
    case MODE_BLINK:
      if (currentTime - previousMillisBlink >= intervalBlink) {
        previousMillisBlink = currentTime;
        if (blinkState == 0) blinkState = 255;
        else blinkState = 0;
        analogWrite(ledPin, blinkState);
      }
      break;
      
    case MODE_BREATHE:
      if (currentTime - previousMillisBreathe >= intervalBreathe) {
        previousMillisBreathe = currentTime;
        
        breathBrightness += fadeAmount; //crestem / scadem luminozitatea
        
        if (breathBrightness <= 0 || breathBrightness >= 255) {
          fadeAmount = -fadeAmount;
        }
        
        if (breathBrightness < 0) breathBrightness = 0; // ne asiguram ca nu depasim
        if (breathBrightness > 255) breathBrightness = 255;
        
        analogWrite(ledPin, breathBrightness);
      }
      break;
  }

  //heartbeat
  if (currentTime - previousMillisHeartbeat >= intervalHeartbeat) {
    previousMillisHeartbeat = currentTime;
    heartbeatState = !heartbeatState;
    digitalWrite(builtinLedPin, heartbeatState);
  }
}
//toate sunt in ifuri separate in loop pentru a putea functiona corect