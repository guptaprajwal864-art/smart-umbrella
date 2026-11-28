/*
  Smart IoT-Based Voice-Controlled and Automatic Weather-Responsive Umbrella
  Board: Arduino UNO R3

  Priority order (highest first):
    1. Rain sensor (YL-83)        -> open the canopy
    2. Voice command (VC-02)      -> open / close on request
    3. Temperature (DHT11)        -> open as sunshade above 38 C, close below

  Safety: if the motor runs for 20 s without reaching a limit switch, the
  system locks out, stops the motor and blinks the red LED until reset.

  NOTE: This sketch was rebuilt from the code screenshots and pseudocode in
  the project report (Chapter 4.4). Sections 0-3 of loop() (lockout, pin
  reads, voice parsing, timeout) follow the report's pseudocode. Verify on
  the hardware before relying on it.
*/

#include <DHT.h>
#include <SoftwareSerial.h>

// --- Pin Definitions ---
const int RAIN_SENSOR_PIN     = 2;  // Rain sensor digital output (LOW = rain)
const int LIMIT_SWITCH_CW_PIN = 3;  // Clockwise limit (Open limit)
const int LIMIT_SWITCH_CCW_PIN = 6; // Counter-clockwise limit (Close limit)
const int MOTOR_IN1           = 4;  // L298N control pin 1
const int MOTOR_IN2           = 5;  // L298N control pin 2
const int RED_LED_PIN         = 7;  // Red LED for error indication

// --- DHT11 Setup ---
#define DHTPIN A3
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// --- VC-02 Voice Module Setup ---
SoftwareSerial vcSerial(10, 11);    // RX, TX

// --- Unified State Machine for ALL Sensors ---
enum ActuatorState { IDLE, OPENING, HELD_OPEN, CLOSING, HELD_CLOSED };
ActuatorState rainCommand  = IDLE;
ActuatorState voiceCommand = IDLE;
ActuatorState tempCommand  = IDLE;
bool expectingSecondByte = false;

// --- Safety Timer Variables ---
unsigned long motorStartTime = 0;
bool isMotorRunning = false;
bool systemJammed = false;
const unsigned long TIMEOUT_MS = 20000;   // 20 seconds timeout

// --- LED Blinking Variables ---
unsigned long previousBlinkTime = 0;
const long BLINK_INTERVAL = 500;          // Blink every 500 ms
int ledState = LOW;

// --- Function declarations ---
void rotateClockwise();
void rotateCounterClockwise();
void stopMotor();

void setup() {
  Serial.begin(9600);
  vcSerial.begin(9600);

  dht.begin();

  // --- Set up sensor, switches, and LED ---
  pinMode(RAIN_SENSOR_PIN, INPUT);
  pinMode(LIMIT_SWITCH_CW_PIN, INPUT_PULLUP);
  pinMode(LIMIT_SWITCH_CCW_PIN, INPUT_PULLUP);
  pinMode(RED_LED_PIN, OUTPUT);
  digitalWrite(RED_LED_PIN, LOW);

  // --- Set up motor control pins ---
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);

  // --- Ensure motor is stopped at startup ---
  stopMotor();
  Serial.println("System Ready.");
}

void loop() {
  // --- 0. Safety lockout & blinking logic ---
  if (systemJammed) {
    stopMotor();
    unsigned long now = millis();
    if (now - previousBlinkTime >= BLINK_INTERVAL) {
      previousBlinkTime = now;
      ledState = (ledState == LOW) ? HIGH : LOW;
      digitalWrite(RED_LED_PIN, ledState);
    }
    return;
  }

  // --- 1. Read sensors and limit switches ---
  int rainState        = digitalRead(RAIN_SENSOR_PIN);
  int switchCWState    = digitalRead(LIMIT_SWITCH_CW_PIN);
  int switchCCWState   = digitalRead(LIMIT_SWITCH_CCW_PIN);
  float temp           = dht.readTemperature();

  // --- 2. Voice command parser (header 0xA1, then 0x90 = open / 0x45 = close) ---
  while (vcSerial.available() > 0) {
    byte incomingByte = vcSerial.read();
    if (incomingByte == 0xA1) {
      expectingSecondByte = true;
    } else if (expectingSecondByte) {
      if (incomingByte == 0x90) {
        voiceCommand = OPENING;
      } else if (incomingByte == 0x45) {
        voiceCommand = CLOSING;
      }
      expectingSecondByte = false;
    }
  }

  // --- 3. Motor runtime safety timeout ---
  if (isMotorRunning) {
    if (millis() - motorStartTime >= TIMEOUT_MS) {
      Serial.println("ERROR: 20s Timeout Reached!");
      systemJammed = true;
      stopMotor();
      return;
    }
  }

  // PRIORITY 1: RAIN SENSOR
  if (rainState == LOW || rainCommand == OPENING) {
    if (rainCommand != HELD_OPEN) { rainCommand = OPENING; }

    if (rainCommand == OPENING) {
      if (switchCWState == HIGH) {
        rotateClockwise();
      } else {
        stopMotor();
        rainCommand = HELD_OPEN;
      }
    } else if (rainCommand == HELD_OPEN) {
      stopMotor();
    }
    voiceCommand = IDLE;
    tempCommand = IDLE;
  }

  // PRIORITY 2: VOICE MODULE COMMANDS
  else if (voiceCommand != IDLE) {
    rainCommand = IDLE;

    if (voiceCommand == OPENING) {
      if (switchCWState == HIGH) {
        rotateClockwise();
      } else {
        stopMotor();
        voiceCommand = HELD_OPEN;
      }
    }
    else if (voiceCommand == CLOSING) {
      if (switchCCWState == HIGH) {
        rotateCounterClockwise();
      } else {
        stopMotor();
        voiceCommand = HELD_CLOSED;
      }
    }
    else if (voiceCommand == HELD_OPEN || voiceCommand == HELD_CLOSED) {
      stopMotor();
    }
    tempCommand = IDLE;
  }

  // PRIORITY 3: DHT11 TEMPERATURE SENSOR
  else {
    rainCommand = IDLE;

    if (isnan(temp)) {
      stopMotor();
    }
    else {
      if (tempCommand != OPENING && tempCommand != CLOSING) {
        if (temp > 38.0 && tempCommand != HELD_OPEN) {
          tempCommand = OPENING;
        } else if (temp < 38.0 && tempCommand != HELD_CLOSED) {
          tempCommand = CLOSING;
        } else if (temp == 38.0) {
          tempCommand = IDLE;
        }
      }

      if (tempCommand == OPENING) {
        if (switchCWState == HIGH) {
          rotateClockwise();
        } else {
          stopMotor();
          tempCommand = HELD_OPEN;
        }
      }
      else if (tempCommand == CLOSING) {
        if (switchCCWState == HIGH) {
          rotateCounterClockwise();
        } else {
          stopMotor();
          tempCommand = HELD_CLOSED;
        }
      }
      else if (tempCommand == HELD_OPEN || tempCommand == HELD_CLOSED || tempCommand == IDLE) {
        stopMotor();
      }
    }
  }

  delay(10);
}

// --- Motor Driver Actuation Helper Functions ---
void rotateClockwise() {
  if (!isMotorRunning) {
    motorStartTime = millis();    // Start runtime timer
    isMotorRunning = true;        // Mark motor as running
  }
  digitalWrite(MOTOR_IN1, HIGH);  // Direction: clockwise
  digitalWrite(MOTOR_IN2, LOW);
}

void rotateCounterClockwise() {
  if (!isMotorRunning) {
    motorStartTime = millis();    // Start runtime timer
    isMotorRunning = true;        // Mark motor as running
  }
  digitalWrite(MOTOR_IN1, LOW);   // Direction: counter-clockwise
  digitalWrite(MOTOR_IN2, HIGH);
}

void stopMotor() {
  isMotorRunning = false;         // Reset motor running flag
  digitalWrite(MOTOR_IN1, LOW);   // Stop motor (both LOW)
  digitalWrite(MOTOR_IN2, LOW);
}
