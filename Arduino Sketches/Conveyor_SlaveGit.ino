const int stepPin = 3;
const int dirPin = 4;
const int controlPin = 7;
void setup() {
  pinMode(stepPin, OUTPUT);
  pinMode(dirPin, OUTPUT);
  pinMode(controlPin, INPUT);
  digitalWrite(stepPin, LOW);
  digitalWrite(dirPin, LOW);
}
void loop() {
  if (digitalRead(controlPin) == HIGH) {
    digitalWrite(stepPin, HIGH);
    delay(17);
    digitalWrite(stepPin, LOW);
    delay(17);
  } else {
    digitalWrite(stepPin, LOW);
  }
}
