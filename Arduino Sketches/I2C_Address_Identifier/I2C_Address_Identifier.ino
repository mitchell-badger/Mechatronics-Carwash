#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// All 8 possible I2C addresses
LiquidCrystal_I2C lcd0(0x20, 16, 2);
LiquidCrystal_I2C lcd1(0x21, 16, 2);
LiquidCrystal_I2C lcd2(0x22, 16, 2);
LiquidCrystal_I2C lcd3(0x23, 16, 2);
LiquidCrystal_I2C lcd4(0x24, 16, 2);
LiquidCrystal_I2C lcd5(0x25, 16, 2);
LiquidCrystal_I2C lcd6(0x26, 16, 2);
LiquidCrystal_I2C lcd7(0x27, 16, 2);

void setup() {
  Wire.begin();

  // Initialize all LCDs
  lcd0.init();
  lcd1.init();
  lcd2.init();
  lcd3.init();
  lcd4.init();
  lcd5.init();
  lcd6.init();
  lcd7.init();

  // Turn on backlights
  lcd0.backlight();
  lcd1.backlight();
  lcd2.backlight();
  lcd3.backlight();
  lcd4.backlight();
  lcd5.backlight();
  lcd6.backlight();
  lcd7.backlight();

  // Address 0x20
  lcd0.setCursor(0, 0);
  lcd0.print("Address: 0x20");
  lcd0.setCursor(0, 1);
  lcd0.print("A2=0 A1=0 A0=0");

  // Address 0x21
  lcd1.setCursor(0, 0);
  lcd1.print("Address: 0x21");
  lcd1.setCursor(0, 1);
  lcd1.print("A2=0 A1=0 A0=1");

  // Address 0x22
  lcd2.setCursor(0, 0);
  lcd2.print("Address: 0x22");
  lcd2.setCursor(0, 1);
  lcd2.print("A2=0 A1=1 A0=0");

  // Address 0x23
  lcd3.setCursor(0, 0);
  lcd3.print("Address: 0x23");
  lcd3.setCursor(0, 1);
  lcd3.print("A2=0 A1=1 A0=1");

  // Address 0x24
  lcd4.setCursor(0, 0);
  lcd4.print("Address: 0x24");
  lcd4.setCursor(0, 1);
  lcd4.print("A2=1 A1=0 A0=0");

  // Address 0x25
  lcd5.setCursor(0, 0);
  lcd5.print("Address: 0x25");
  lcd5.setCursor(0, 1);
  lcd5.print("A2=1 A1=0 A0=1");

  // Address 0x26
  lcd6.setCursor(0, 0);
  lcd6.print("Address: 0x26");
  lcd6.setCursor(0, 1);
  lcd6.print("A2=1 A1=1 A0=0");

  // Address 0x27
  lcd7.setCursor(0, 0);
  lcd7.print("Address: 0x27");
  lcd7.setCursor(0, 1);
  lcd7.print("A2=1 A1=1 A0=1");
}

void loop() {
}