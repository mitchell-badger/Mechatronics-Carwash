
#include <Servo.h>

Servo testServo;

void setup() {
  testServo.attach(2);

}

void loop() {

  testServo.write(20);
  delay(1500);

  testServo.write(90);
  delay(1500);

}
