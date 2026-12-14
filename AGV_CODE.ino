#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// --- OLED Setup (0.96" I2C) ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --- L298N Motor Pins (Matched to Car's Top-Down Left & Right) ---
const int ENA = 4;   // Physical LEFT Motor Speed (PWM)
const int IN1 = 18;  // Physical LEFT Motor Direction A
const int IN2 = 19;  // Physical LEFT Motor Direction B

const int ENB = 14;  // Physical RIGHT Motor Speed (PWM)
const int IN3 = 27;  // Physical RIGHT Motor Direction A
const int IN4 = 26;  // Physical RIGHT Motor Direction B

// --- 3x TCRT5000 IR Line Sensor Pins (Matched to Car's Top-Down Left & Right) ---
const int IR_LEFT   = 25;
const int IR_CENTER = 33;
const int IR_RIGHT  = 32;
const int LINE_DETECTED = HIGH; // Flip to LOW if your sensor LEDs act opposite

// --- Staggered Soft-Start (Prevents Simultaneous Inrush Brownout) ---
int KICK_LEFT        = 185;  // Soft launch pulse for Left motor
int KICK_RIGHT       = 160;  // Soft launch pulse for Right motor
const int KICK_MS    = 20;   // Staggered 20ms per wheel

// --- Slow & Gentle Cruise / Micro-Steering Speeds (0 - 255) ---
int CRUISE_LEFT      = 148;
int CRUISE_RIGHT     = 132;

int SOFT_OUTER_LEFT  = 152;
int SOFT_INNER_RIGHT = 105;

int SOFT_OUTER_RIGHT = 142;
int SOFT_INNER_LEFT  = 110;

int PIVOT_LEFT_WHEEL = 152;
int PIVOT_RIGHT_WHEEL= 140;

bool isStopped       = true;
int lastDirection    = 0;
unsigned long lineLostTime = 0;
unsigned long lastOledTime = 0;
const char* lastOledState  = "";

void setup() {
  Wire.begin(21, 22);
  Wire.setClock(400000);

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  pinMode(ENA, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);

  pinMode(IR_LEFT, INPUT);
  pinMode(IR_CENTER, INPUT);
  pinMode(IR_RIGHT, INPUT);

  stopMotors();

  for (int i = 3; i > 0; i--) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("ALIGN CASTER & TAPE");
    display.setTextSize(2);
    display.setCursor(0, 22);
    display.printf("START: %ds", i);
    display.display();
    delay(1000);
  }
}

void applyRawMotor(int leftSpeed, int rightSpeed) {
  if (leftSpeed > 0) {
    digitalWrite(IN1, HIGH);
    digitalWrite(IN2, LOW);
    analogWrite(ENA, constrain(leftSpeed, 0, 255));
  } else {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
    analogWrite(ENA, 0);
  }

  if (rightSpeed > 0) {
    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
    analogWrite(ENB, constrain(rightSpeed, 0, 255));
  } else {
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, LOW);
    analogWrite(ENB, 0);
  }
}

void driveSmooth(int leftSpeed, int rightSpeed) {
  // Stagger Left and Right motor launch so both never pull peak stall current together
  if (isStopped && (leftSpeed > 0 || rightSpeed > 0)) {
    if (leftSpeed > 0) {
      applyRawMotor(KICK_LEFT, 0);
      delay(KICK_MS);
    }
    if (rightSpeed > 0) {
      applyRawMotor(leftSpeed, KICK_RIGHT);
      delay(KICK_MS);
    }
    isStopped = false;
  }
  applyRawMotor(leftSpeed, rightSpeed);
}

void stopMotors() {
  applyRawMotor(0, 0);
  isStopped = true;
}

void updateOledFast(const char* state, int L, int C, int R) {
  if (state == lastOledState && (millis() - lastOledTime < 250)) return;
  lastOledTime = millis();
  lastOledState = state;

  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("AGV SMOOTH MODE");

  display.setTextSize(2);
  display.setCursor(0, 18);
  display.println(state);

  display.drawLine(0, 48, 127, 48, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 54);
  display.printf("IR -> L:%d  C:%d  R:%d", L, C, R);
  display.display();
}

void loop() {
  int L = (digitalRead(IR_LEFT)   == LINE_DETECTED) ? 1 : 0;
  int C = (digitalRead(IR_CENTER) == LINE_DETECTED) ? 1 : 0;
  int R = (digitalRead(IR_RIGHT)  == LINE_DETECTED) ? 1 : 0;

  const char* state = "IDLE";

  if (L == 0 && C == 1 && R == 0) {
    driveSmooth(CRUISE_LEFT, CRUISE_RIGHT);
    lastDirection = 0;
    lineLostTime = 0;
    state = "STRAIGHT";
  }
  else if (L == 1 && C == 1 && R == 0) {
    driveSmooth(SOFT_INNER_LEFT, SOFT_OUTER_RIGHT);
    lastDirection = -1;
    lineLostTime = 0;
    state = "NUDGE L";
  }
  else if (L == 0 && C == 1 && R == 1) {
    driveSmooth(SOFT_OUTER_LEFT, SOFT_INNER_RIGHT);
    lastDirection = 1;
    lineLostTime = 0;
    state = "NUDGE R";
  }
  else if (L == 1 && C == 0 && R == 0) {
    driveSmooth(0, PIVOT_RIGHT_WHEEL);
    lastDirection = -1;
    lineLostTime = 0;
    state = "TURN LEFT";
  }
  else if (L == 0 && C == 0 && R == 1) {
    driveSmooth(PIVOT_LEFT_WHEEL, 0);
    lastDirection = 1;
    lineLostTime = 0;
    state = "TURN RIGHT";
  }
  else if (L == 1 && C == 1 && R == 1) {
    stopMotors();
    lineLostTime = 0;
    state = "STOP MARK";
  }
  else if (L == 0 && C == 0 && R == 0) {
    if (lineLostTime == 0) lineLostTime = millis();

    if (millis() - lineLostTime <= 220 && lastDirection != 0) {
      if (lastDirection == -1) {
        driveSmooth(0, PIVOT_RIGHT_WHEEL);
        state = "FIND LEFT";
      } else {
        driveSmooth(PIVOT_LEFT_WHEEL, 0);
        state = "FIND RIGHT";
      }
    } else {
      stopMotors();
      state = "NO LINE";
    }
  }
  else {
    driveSmooth(CRUISE_LEFT, CRUISE_RIGHT);
    state = "PASS";
  }

  updateOledFast(state, L, C, R);
  delay(3);
}
