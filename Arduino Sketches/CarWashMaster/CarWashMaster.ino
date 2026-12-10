
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <math.h>

// =====================================================
//                  ADJUSTABLE TIMING
//                ALL VALUES IN SECONDS
// =====================================================

const unsigned long servoOpenTime = 8;
const unsigned long conveyorStartDelay = 2;

const unsigned long preRinseTime = 10;
const unsigned long conveyorSpeed = 7.5;

const unsigned long exitDelay = 2;
const unsigned long exitTime = 10;

const unsigned long buttonDebounceTime = 50;


// =====================================================
//                    PIN ASSIGNMENTS
// =====================================================

// Servo
const int SERVO_PIN = 2;

// Conveyor
const int CONVEYOR_PIN = 30;

// Brush rotation motors (PWM outputs; Arduino Mega PWM pins)
// Move the brush motor driver control wires from D24/D25 to D5/D6.
const int BRUSH1_MOTOR_PIN = 5;
const int BRUSH2_MOTOR_PIN = 6;

// Adjustable brush rotation speed: 0 = off, 255 = full speed
int brushMotorSpeed = 80;

// LEDs
const int PRE_RINSE_LED = 14;
const int SOAP_LED = 15;
const int RINSE_LED = 16;
const int WAX_LED = 17;
const int EXIT_LED = 18;

// Fans
const int FAN_PIN = 28;

// Start button
const int BUTTON_PIN = 31;


// =====================================================
//             LINEAR ACTUATOR PIN ASSIGNMENTS
// =====================================================

// Pressure sensors
const int BRUSH1_PRESSURE_PIN = A0;
const int BRUSH2_PRESSURE_PIN = A1;

// Brush 1 motor driver
const int BRUSH1_IN1 = 40;
const int BRUSH1_IN2 = 42;
const int BRUSH1_EN = 44;

// Brush 2 motor driver
const int BRUSH2_IN1 = 41;
const int BRUSH2_IN2 = 43;
const int BRUSH2_EN = 45;

// Pressure settings copied from the linear actuator test sketch
const int brush1Neutral = 950;
const int brush1Deadband = 50;
const int brush1UpperBound = 1020;
const int brush1LowerBound = 800;

const int brush2Neutral = 950;
const int brush2Deadband = 50;
const int brush2UpperBound = 1020;
const int brush2LowerBound = 800;

// Speed response: 2.0 gives the same quadratic response as the test sketch
const float brush1SpeedExponent = 2.0;
const float brush2SpeedExponent = 2.0;


// =====================================================
//                      LCD SETUP
// =====================================================

LiquidCrystal_I2C EntryLCD1(0x27, 16, 2);
LiquidCrystal_I2C PreRinseLCD(0x26, 16, 2);
LiquidCrystal_I2C SoapLCD(0x25, 16, 2);
LiquidCrystal_I2C BrushLCD(0x24, 16, 2);
LiquidCrystal_I2C RinseLCD(0x23, 16, 2);
LiquidCrystal_I2C WaxLCD(0x22, 16, 2);
LiquidCrystal_I2C DryLCD(0x21, 16, 2);


// =====================================================
//                  HARDWARE OBJECTS
// =====================================================

Servo entryServo;


// =====================================================
//                    STATE MACHINE
// =====================================================

enum CarWashState {
  IDLE,
  ENTRY,
  ENTRY_DELAY,
  PRE_RINSE,
  SOAP,
  BRUSH,
  RINSE,
  WAX,
  FAN,
  EXIT_DELAY,
  EXIT
};

CarWashState currentState = IDLE;


// =====================================================
//                   TIMING VARIABLES
// =====================================================

unsigned long stageStartTime = 0;
unsigned long stageDuration = 0;


// =====================================================
//                   BUTTON VARIABLES
// =====================================================

bool lastButtonReading = HIGH;
bool stableButtonState = HIGH;

unsigned long lastDebounceTime = 0;


// =====================================================
//                   HELPER FUNCTIONS
// =====================================================

// Set the current state and start its timer

void setStage(CarWashState newState,
              unsigned long durationSeconds) {

  currentState = newState;

  stageStartTime = millis();

  stageDuration = durationSeconds * 1000UL;
}


// Check whether the current stage has finished

bool stageTimeComplete() {

  return (millis() - stageStartTime >= stageDuration);
}


// Display text on an individual LCD

void displayLCD(LiquidCrystal_I2C &lcd,
                const char* message) {

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(message);
}


// Clear all seven LCD screens

void clearAllLCDs() {

  EntryLCD1.clear();
  PreRinseLCD.clear();
  SoapLCD.clear();
  BrushLCD.clear();
  RinseLCD.clear();
  WaxLCD.clear();
  DryLCD.clear();
}


// =====================================================
//             LINEAR ACTUATOR CONTROL
// =====================================================

// The original actuator sketch uses IN1 LOW / IN2 HIGH to retract.
// During stages without brush operation, both actuators retract at full speed.
void retractBrushMotor(int in1, int in2, int enablePin) {

  digitalWrite(in1, LOW);
  digitalWrite(in2, HIGH);
  analogWrite(enablePin, 255);
}


// Pressure-based control copied from the standalone actuator sketch.
void updateBrushMotor(int pressurePin,
                      int in1,
                      int in2,
                      int enablePin,
                      int neutral,
                      int deadband,
                      int upperBound,
                      int lowerBound,
                      float speedExponent) {

  int pressureValue = analogRead(pressurePin);

  // Keep the sensor reading within its configured range.
  pressureValue = constrain(pressureValue, lowerBound, upperBound);

  int difference = abs(pressureValue - neutral);
  int motorSpeed = 0;

  // Above neutral: extend.
  if (pressureValue > neutral + deadband) {

    digitalWrite(in1, HIGH);
    digitalWrite(in2, LOW);

    float pressureRange = float((upperBound - neutral) - deadband);

    if (pressureRange > 0) {
      float pressureFraction = float(difference - deadband) / pressureRange;
      motorSpeed = round(255.0 * pow(pressureFraction, speedExponent));
    }
  }

  // Below neutral: retract.
  else if (pressureValue < neutral - deadband) {

    digitalWrite(in1, LOW);
    digitalWrite(in2, HIGH);

    float pressureRange = float((neutral - lowerBound) - deadband);

    if (pressureRange > 0) {
      float pressureFraction = float(difference - deadband) / pressureRange;
      motorSpeed = round(255.0 * pow(pressureFraction, speedExponent));
    }
  }

  // Inside the deadband: stop the motor.
  analogWrite(enablePin, constrain(motorSpeed, 0, 255));
}


// Pressure feedback is enabled only while the wash is applying soap,
// brushing, or rinsing. All other states command both actuators to retract.
bool brushControlIsActive() {

  return currentState == SOAP ||
         currentState == BRUSH ||
         currentState == RINSE;
}


void updateBrushActuators() {

  if (brushControlIsActive()) {

    // Run both brush rotation motors during Soap, Brush, and Rinse.
    analogWrite(BRUSH1_MOTOR_PIN, constrain(brushMotorSpeed, 0, 255));
    analogWrite(BRUSH2_MOTOR_PIN, constrain(brushMotorSpeed, 0, 255));

    updateBrushMotor(BRUSH1_PRESSURE_PIN,
                     BRUSH1_IN1, BRUSH1_IN2, BRUSH1_EN,
                     brush1Neutral, brush1Deadband,
                     brush1UpperBound, brush1LowerBound,
                     brush1SpeedExponent);

    updateBrushMotor(BRUSH2_PRESSURE_PIN,
                     BRUSH2_IN1, BRUSH2_IN2, BRUSH2_EN,
                     brush2Neutral, brush2Deadband,
                     brush2UpperBound, brush2LowerBound,
                     brush2SpeedExponent);
  }
  else {

    // Stop both brush rotation motors outside Soap, Brush, and Rinse.
    analogWrite(BRUSH1_MOTOR_PIN, 0);
    analogWrite(BRUSH2_MOTOR_PIN, 0);

    retractBrushMotor(BRUSH1_IN1, BRUSH1_IN2, BRUSH1_EN);
    retractBrushMotor(BRUSH2_IN1, BRUSH2_IN2, BRUSH2_EN);
  }
}


void initializeBrushActuators() {

  pinMode(BRUSH1_IN1, OUTPUT);
  pinMode(BRUSH1_IN2, OUTPUT);
  pinMode(BRUSH1_EN, OUTPUT);

  pinMode(BRUSH2_IN1, OUTPUT);
  pinMode(BRUSH2_IN2, OUTPUT);
  pinMode(BRUSH2_EN, OUTPUT);

  // Begin in the retracted condition.
  retractBrushMotor(BRUSH1_IN1, BRUSH1_IN2, BRUSH1_EN);
  retractBrushMotor(BRUSH2_IN1, BRUSH2_IN2, BRUSH2_EN);
}


// =====================================================
//                 OUTPUT INITIALIZATION
// =====================================================

void initializeOutputs() {

  pinMode(PRE_RINSE_LED, OUTPUT);
  pinMode(SOAP_LED, OUTPUT);
  pinMode(RINSE_LED, OUTPUT);
  pinMode(WAX_LED, OUTPUT);
  pinMode(EXIT_LED, OUTPUT);

  pinMode(FAN_PIN, OUTPUT);
  pinMode(CONVEYOR_PIN, OUTPUT);
  pinMode(BRUSH1_MOTOR_PIN, OUTPUT);
  pinMode(BRUSH2_MOTOR_PIN, OUTPUT);

  pinMode(BUTTON_PIN, INPUT_PULLUP);


  // Turn off all wash LEDs

  digitalWrite(PRE_RINSE_LED, LOW);
  digitalWrite(SOAP_LED, LOW);
  digitalWrite(RINSE_LED, LOW);
  digitalWrite(WAX_LED, LOW);

  // Fans, conveyor, and brush motors off

  digitalWrite(FAN_PIN, LOW);
  digitalWrite(CONVEYOR_PIN, LOW);
  analogWrite(BRUSH1_MOTOR_PIN, 0);
  analogWrite(BRUSH2_MOTOR_PIN, 0);


  // Exit indicator:
  // LOW = Red
  // HIGH = Green

  digitalWrite(EXIT_LED, LOW);
}


// =====================================================
//                  LCD INITIALIZATION
// =====================================================

void initializeLCDs() {

  EntryLCD1.begin(16, 2);
  PreRinseLCD.begin(16, 2);
  SoapLCD.begin(16, 2);
  BrushLCD.begin(16, 2);
  RinseLCD.begin(16, 2);
  WaxLCD.begin(16, 2);
  DryLCD.begin(16, 2);


  // Turn on all LCD backlights

  EntryLCD1.backlight();
  PreRinseLCD.backlight();
  SoapLCD.backlight();
  BrushLCD.backlight();
  RinseLCD.backlight();
  WaxLCD.backlight();
  DryLCD.backlight();


  clearAllLCDs();
}


// =====================================================
//                  START CAR WASH
// =====================================================

void startCarWash() {

  Serial.println("Car wash starting!");

  // Clear previous LCD messages

  clearAllLCDs();


  // Ensure all outputs start in their idle condition

  digitalWrite(PRE_RINSE_LED, LOW);
  digitalWrite(SOAP_LED, LOW);
  digitalWrite(RINSE_LED, LOW);
  digitalWrite(WAX_LED, LOW);
  digitalWrite(FAN_PIN, LOW);
  digitalWrite(CONVEYOR_PIN, LOW);
  analogWrite(BRUSH1_MOTOR_PIN, 0);
  analogWrite(BRUSH2_MOTOR_PIN, 0);

  // Exit indicator defaults to red

  digitalWrite(EXIT_LED, LOW);


  // Begin Entry stage

  startEntryStage();
}


// =====================================================
//                     ENTRY STAGE
// =====================================================

void startEntryStage() {

  displayLCD(EntryLCD1, "Entry");

  entryServo.write(90);

  Serial.println("Entry stage");

  setStage(ENTRY, servoOpenTime);
}


void entryStage() {

  if (stageTimeComplete()) {

    // Close the entry gate

    entryServo.write(0);

    Serial.println("Entry gate closed");

    startEntryDelay();
  }
}


// =====================================================
//                   ENTRY DELAY
// =====================================================

void startEntryDelay() {

  Serial.println("Waiting before Pre-Rinse");

  setStage(ENTRY_DELAY, conveyorStartDelay);
}


void entryDelayStage() {

  if (stageTimeComplete()) {

    startPreRinseStage();
  }
}


// =====================================================
//                   PRE-RINSE STAGE
// =====================================================

void startPreRinseStage() {

  // Keep the conveyor off until halfway through Pre-Rinse.
  digitalWrite(CONVEYOR_PIN, LOW);

  digitalWrite(PRE_RINSE_LED, HIGH);

  displayLCD(PreRinseLCD, "Pre-Rinse");

  Serial.println("Pre-Rinse stage");

  setStage(PRE_RINSE, preRinseTime);
}


void preRinseStage() {

  // Start the conveyor halfway through Pre-Rinse.
  if (millis() - stageStartTime >= stageDuration / 2) {
    digitalWrite(CONVEYOR_PIN, HIGH);
  }

  if (stageTimeComplete()) {

    digitalWrite(PRE_RINSE_LED, LOW);

    startSoapStage();
  }
}


// =====================================================
//                     SOAP STAGE
// =====================================================

void startSoapStage() {

  digitalWrite(SOAP_LED, HIGH);

  displayLCD(SoapLCD, "Soap");

  Serial.println("Soap stage");

  setStage(SOAP, conveyorSpeed);
}


void soapStage() {

  if (stageTimeComplete()) {

    digitalWrite(SOAP_LED, LOW);

    startBrushStage();
  }
}


// =====================================================
//                    BRUSH STAGE
// =====================================================

void startBrushStage() {

  displayLCD(BrushLCD, "Brush");

  Serial.println("Brush stage");

  // No active hardware operation yet

  setStage(BRUSH, conveyorSpeed);
}


void brushStage() {

  if (stageTimeComplete()) {

    startRinseStage();
  }
}


// =====================================================
//                     RINSE STAGE
// =====================================================

void startRinseStage() {

  digitalWrite(RINSE_LED, HIGH);

  displayLCD(RinseLCD, "Rinse");

  Serial.println("Rinse stage");

  setStage(RINSE, conveyorSpeed);
}


void rinseStage() {

  if (stageTimeComplete()) {

    digitalWrite(RINSE_LED, LOW);

    startWaxStage();
  }
}


// =====================================================
//                      WAX STAGE
// =====================================================

void startWaxStage() {

  // Stop both brush rotation motors as soon as Wax begins.
  analogWrite(BRUSH1_MOTOR_PIN, LOW);
  analogWrite(BRUSH2_MOTOR_PIN, LOW);

  digitalWrite(WAX_LED, HIGH);

  displayLCD(WaxLCD, "Wax");

  Serial.println("Wax stage");

  setStage(WAX, conveyorSpeed);
}


void waxStage() {

  if (stageTimeComplete()) {

    digitalWrite(WAX_LED, LOW);

    startFanStage();
  }
}


// =====================================================
//                       DRY STAGE
// =====================================================

void startFanStage() {

  digitalWrite(FAN_PIN, HIGH);

  displayLCD(DryLCD, "Dry");

  Serial.println("Dry stage");

  setStage(FAN, conveyorSpeed);
}


void fanStage() {

  // Stop the conveyor halfway through the Dry stage.
  // stageDuration is stored in milliseconds.
  if (millis() - stageStartTime >= stageDuration / 2) {
    digitalWrite(CONVEYOR_PIN, LOW);
  }

  if (stageTimeComplete()) {

    digitalWrite(FAN_PIN, LOW);

    startExitDelay();
  }
}


// =====================================================
//                    EXIT DELAY STAGE
// =====================================================

void startExitDelay() {

  Serial.println("Waiting before Exit");

  setStage(EXIT_DELAY, exitDelay);
}


void exitDelayStage() {

  if (stageTimeComplete()) {

    startExitStage();
  }
}


// =====================================================
//                       EXIT STAGE
// =====================================================

void startExitStage() {

  // Exit LED pair:
  // HIGH = Green ON, Red OFF
  // LOW  = Red ON, Green OFF

  digitalWrite(EXIT_LED, HIGH);

  Serial.println("Exit stage");

  setStage(EXIT, exitTime);
}


void exitStage() {

  if (stageTimeComplete()) {

    finishCarWash();
  }
}


// =====================================================
//                   FINISH CAR WASH
// =====================================================

void finishCarWash() {

  Serial.println("Car wash complete!");

  // Turn off all wash outputs

  digitalWrite(PRE_RINSE_LED, LOW);
  digitalWrite(SOAP_LED, LOW);
  digitalWrite(RINSE_LED, LOW);
  digitalWrite(WAX_LED, LOW);
  digitalWrite(FAN_PIN, LOW);
  digitalWrite(CONVEYOR_PIN, LOW);
  analogWrite(BRUSH1_MOTOR_PIN, 0);
  analogWrite(BRUSH2_MOTOR_PIN, 0);


  // Return Exit indicator to RED

  digitalWrite(EXIT_LED, LOW);


  // Ensure entry gate is closed

  entryServo.write(0);


  // Clear all seven LCDs

  clearAllLCDs();


  // Return to idle

  currentState = IDLE;

  stageDuration = 0;
}


// =====================================================
//                   BUTTON DEBOUNCING
// =====================================================

void checkStartButton() {

  bool reading = digitalRead(BUTTON_PIN);


  // Detect a change in button reading

  if (reading != lastButtonReading) {

    lastDebounceTime = millis();

    lastButtonReading = reading;
  }


  // Wait for the button signal to stabilize

  if (millis() - lastDebounceTime >= buttonDebounceTime) {

    if (reading != stableButtonState) {

      stableButtonState = reading;


      // Start only when a new press occurs
      // and the car wash is idle

      if (stableButtonState == LOW &&
          currentState == IDLE) {

        startCarWash();
      }
    }
  }
}


// =====================================================
//                  MAIN STATE MACHINE
// =====================================================

void updateCarWash() {

  switch (currentState) {

    case IDLE:
      break;

    case ENTRY:
      entryStage();
      break;

    case ENTRY_DELAY:
      entryDelayStage();
      break;

    case PRE_RINSE:
      preRinseStage();
      break;

    case SOAP:
      soapStage();
      break;

    case BRUSH:
      brushStage();
      break;

    case RINSE:
      rinseStage();
      break;

    case WAX:
      waxStage();
      break;

    case FAN:
      fanStage();
      break;

    case EXIT_DELAY:
      exitDelayStage();
      break;

    case EXIT:
      exitStage();
      break;
  }
}


// =====================================================
//                         SETUP
// =====================================================

void setup() {

  Serial.begin(9600);

  Wire.begin();


  // Initialize hardware

  initializeOutputs();
  initializeBrushActuators();

  initializeLCDs();


  // Initialize servo

  entryServo.attach(SERVO_PIN);

  entryServo.write(0);


  // Initialize button tracking

  lastButtonReading = digitalRead(BUTTON_PIN);

  stableButtonState = lastButtonReading;


  Serial.println("Car wash ready!");

  Serial.println("Waiting for start button.");
}


// =====================================================
//                          LOOP
// =====================================================

void loop() {

  checkStartButton();

  updateCarWash();

  // Run pressure control only during Soap, Brush, and Rinse.
  // In every other state, continuously retract both actuators.
  updateBrushActuators();
}
