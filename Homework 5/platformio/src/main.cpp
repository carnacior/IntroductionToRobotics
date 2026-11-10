#include <Arduino.h>

//shift register
const uint8_t dataPin = 23;   
const uint8_t clockPin = 18;  
const uint8_t latchPin = 22;  

//display
const uint8_t displayDigits[4] = {25, 26, 27, 33};
const uint8_t displayCount = 4;
const bool COMMON_ANODE = false; 

const uint8_t DIGIT_ON  = COMMON_ANODE ? HIGH : LOW;
const uint8_t DIGIT_OFF = COMMON_ANODE ? LOW  : HIGH;

//joystick si buzzer
const uint8_t joystickXPin  = 34;
const uint8_t joystickYPin  = 35;
const uint8_t joystickSWPin = 32;
const uint8_t buzzerPin     = 19; 

//segmente
const uint8_t byteEncodings[10] = {
  0b11111100, 
  0b01100000, 
  0b11011010, 
  0b11110010, 
  0b01100110,
  0b10110110, 
  0b10111110, 
  0b11100000, 
  0b11111110, 
  0b11110110
};
const uint8_t BLANK_PATTERN = 0b00000000;

//buffer si multiplexare
uint8_t displayBuffer[4] = {0, 0, 0, 0};
const uint32_t REFRESH_INTERVAL_MS = 2;
uint32_t lastRefreshMs = 0;
uint8_t currentDigit = 0;

//starile de joc-
enum GameState { STATE_IDLE, STATE_COUNTING, STATE_STOPPED };
GameState currentState = STATE_IDLE;

uint16_t TARGET_VALUE = 5000; 
uint16_t currentDisplayValue = TARGET_VALUE; 

//calibrare joystick
const int deadZone = 450;
const int xCenter = 1845;
const int yCenter = 1895;

// numaratoare
uint32_t lastCountdownMs = 0;
const uint32_t COUNTDOWN_INTERVAL_MS = 1;
uint8_t lastXDirection = 0; 

//debounce pentru buton
const unsigned long debounceDelay = 30;
bool lastButtonState = HIGH;
bool buttonState = HIGH;
unsigned long lastDebounceTime = 0;

//timing
const uint32_t JOYSTICK_INTERVAL_MS = 50;
uint32_t lastJoystickReadMs = 0;

//audio
#define NOTE_C4  262
#define NOTE_D4  294
#define NOTE_E4  330
#define NOTE_F4  349
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_B4  494
#define NOTE_C5  523
#define NOTE_E5  659
#define NOTE_G5  784
#define NOTE_C6  1047
#define REST     0

struct Note {
  int frequency;
  int duration;
};

// win song
const Note winMelody[] = {
  {NOTE_C5, 150}, {NOTE_E5, 150}, {NOTE_G5, 150}, {NOTE_C6, 400}
};
const int winLength = sizeof(winMelody) / sizeof(winMelody[0]);

// lose song
const Note loseMelody[] = {
  {NOTE_G4, 250}, {NOTE_F4, 250}, {NOTE_E4, 250}, {NOTE_D4, 500}
};
const int loseLength = sizeof(loseMelody) / sizeof(loseMelody[0]);

//variabile stare audio
const Note* currentMelody = winMelody;
int melodyLength = 0;
int melodyIndex = 0;
bool isPlayingMelody = false; 
bool noteInProgress = false;
unsigned long noteStartTime = 0;
int currentNoteDuration = 0;

void playMelody(const Note* melody, int length) {// functia cu care incepem melodia
  currentMelody = melody;
  melodyLength = length;
  melodyIndex = 0;
  isPlayingMelody = true;
  noteInProgress = false; 
}

void stopMelody() {// functie de oprire
  isPlayingMelody = false;
  noTone(buzzerPin);
}

void updateMelody() {// a doua functie ca sa parcurgem melodia
  unsigned long now = millis();
  if (!isPlayingMelody) return;

  if (!noteInProgress) {
    if (melodyIndex < melodyLength) {
      int freq = currentMelody[melodyIndex].frequency;
      currentNoteDuration = currentMelody[melodyIndex].duration;//dam play la nota curenta
      
      if (freq > 0) tone(buzzerPin, freq);
      else noTone(buzzerPin);
      
      noteStartTime = now;
      noteInProgress = true;
    } else {//s a terminat melodia
      stopMelody(); 
    }
  } else {
    if (now - noteStartTime >= currentNoteDuration) {// trecem la urmatoarea nota
      noTone(buzzerPin);
      noteInProgress = false;
      melodyIndex++;
      noteStartTime = now; 
    }
  }
}

//functii display -----
void writeReg(uint8_t logicalPattern) {
  uint8_t pattern = COMMON_ANODE ? static_cast<uint8_t>(~logicalPattern) : logicalPattern;
  digitalWrite(latchPin, LOW);
  for (int i = 7; i >= 0; i--) {
    digitalWrite(clockPin, LOW);
    digitalWrite(dataPin, (pattern >> i) & 0x01);
    digitalWrite(clockPin, HIGH);
    digitalWrite(clockPin, LOW);
  }
  digitalWrite(latchPin, HIGH);
}

void deactivateAllDigits() {
  for (uint8_t i = 0; i < displayCount; i++) 
    digitalWrite(displayDigits[i], DIGIT_OFF);
}

void activateDisplay(uint8_t displayNumber) {
  deactivateAllDigits();
  if (displayNumber < displayCount) 
    digitalWrite(displayDigits[displayNumber], DIGIT_ON);
}

void refreshDisplay() {
  uint32_t now = millis();
  if (now - lastRefreshMs < REFRESH_INTERVAL_MS) return;
  lastRefreshMs = now;
  deactivateAllDigits();
  writeReg(displayBuffer[currentDigit]);
  activateDisplay(currentDigit);
  currentDigit = (currentDigit + 1) % displayCount;
}

void updateDisplay(uint16_t number) {
  number %= 10000;
  bool leadingZero = true; 
  const uint8_t DP_MASK = 0b00000001; 

  for (int i = 0; i < displayCount; i++) { // logica de leading zero implementata
    uint16_t divisor = 1;
    for(int j = 0; j < (displayCount - 1 - i); j++) divisor *= 10;// parcurg invers sa vad ce unitate e
    uint8_t digit = (number / divisor) % 10;

    if (digit == 0 && leadingZero && i < displayCount - 1) {
      displayBuffer[i] = BLANK_PATTERN;
    } else {
      leadingZero = false;
      if (i == 0) {
        displayBuffer[i] = byteEncodings[digit] | DP_MASK; // folosim operatie pe biti cu o masca sa pornim si primul dp
      } else {
        displayBuffer[i] = byteEncodings[digit];
      }
    }
  }
}
//------------
void setup() {
  pinMode(dataPin, OUTPUT); 
  pinMode(clockPin, OUTPUT); 
  pinMode(latchPin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);

  digitalWrite(dataPin, LOW); 
  digitalWrite(clockPin, LOW); 
  digitalWrite(latchPin, LOW);
  
  for (uint8_t i = 0; i < displayCount; i++) {
    pinMode(displayDigits[i], OUTPUT);
    digitalWrite(displayDigits[i], DIGIT_OFF);
  }
  
  pinMode(joystickSWPin, INPUT_PULLUP);
  analogReadResolution(12);
  Serial.begin(115200);

  randomSeed(analogRead(joystickXPin));// citim valoarea de pe axa x ca sa avem valoare adevarat random de la care incepem, noise
  TARGET_VALUE = random(1000, 8000);
  currentDisplayValue = TARGET_VALUE;
  
  writeReg(0b00000000);
  updateDisplay(TARGET_VALUE);
  Serial.print("Game Ready! Target is: ");
  Serial.println(TARGET_VALUE);
}

void loop() {
  //facem refresh continuu si updatam melodia, nu iese perfect, avem flickering vizibil
  refreshDisplay();
  updateMelody();
  
  uint32_t now = millis();
  
  //citirea joystikului
  if (now - lastJoystickReadMs >= JOYSTICK_INTERVAL_MS) {
    lastJoystickReadMs = now;
    
    int xValue = analogRead(joystickXPin);// tin joystickul in pozitie orizontala pentru confort, deci citim axa x
    
    uint8_t xDirection = 0;
    if (xValue < xCenter - deadZone) xDirection = 1; // SUS
    else if (xValue > xCenter + deadZone) xDirection = 2; // JOS
    
    //START
    if (xDirection == 1 && lastXDirection == 0 && currentState == STATE_IDLE) {
      currentState = STATE_COUNTING;
      currentDisplayValue = 9999;
      lastCountdownMs = now;
      updateDisplay(currentDisplayValue);
      stopMelody(); 
      Serial.println("START! Counting down...");
    }
    
    //RESET
    if (xDirection == 2 && lastXDirection == 0 && currentState == STATE_STOPPED) {
      currentState = STATE_IDLE;
      TARGET_VALUE = random(1000, 8000);// alegem o noua valoare pentru urmatorul joc
      currentDisplayValue = TARGET_VALUE;
      updateDisplay(currentDisplayValue);
      stopMelody(); 
      Serial.println("--- GAME RESET ---");
      Serial.print("New Round! Target is: ");
      Serial.println(TARGET_VALUE);
    }
    
    lastXDirection = xDirection;
  }
  
  // numararea inversa
  if (currentState == STATE_COUNTING) {
    if (now - lastCountdownMs >= COUNTDOWN_INTERVAL_MS) {
      lastCountdownMs = now;
      if (currentDisplayValue > 0) {
        currentDisplayValue--;
        updateDisplay(currentDisplayValue);
      } else {
        currentState = STATE_STOPPED;
        playMelody(loseMelody, loseLength);// am pierdut sigur
        Serial.println("Countdown finished at 0!");
      }
    }
  }

  //oprirea jocului
  bool reading = digitalRead(joystickSWPin);
  if (reading != lastButtonState) lastDebounceTime = millis();//intai facem debounce
  if ((millis() - lastDebounceTime) >= debounceDelay) {
    if (reading != buttonState) {
      buttonState = reading;
      
      if (buttonState == LOW && currentState == STATE_COUNTING) {
        currentState = STATE_STOPPED;
        int error = abs((int)currentDisplayValue - (int)TARGET_VALUE);
        
        if (error < 50) {
          playMelody(winMelody, winLength); 
          Serial.println("WIN! Error < 50");
        } else {
          playMelody(loseMelody, loseLength); 
          Serial.println("LOSE! Error >= 50");
        }
        
        Serial.print("Target: "); Serial.println(TARGET_VALUE);
        Serial.print("Stopped at: "); Serial.println(currentDisplayValue);
        Serial.print("Error: "); Serial.println(error);
      }
    }
  }
  lastButtonState = reading;
}