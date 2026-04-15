#include <PS2X_lib.h>
#include <Servo.h>

#define PS2_DAT 51
#define PS2_CMD 50
#define PS2_SEL 53
#define PS2_CLK 52

// Motor trái
#define RIGHT_LPWM 7
#define RIGHT_RPWM 8

// Motor phải
#define LEFT_LPWM 9
#define LEFT_RPWM 10

// EN của 2 BTS7960
#define RIGHT_LEN 29
#define RIGHT_REN 28
#define LEFT_LEN 27
#define LEFT_REN 26

// Servo
#define SERVO1_PIN 5
#define SERVO2_PIN 6
#define SERVO3_PIN 3

PS2X ps2x;
byte vibrate = 0;

Servo s1, s2, s3;

// Servo current angle dùng float để chạy mượt hơn
float a1 = 90.0;
float a2 = 90.0;
float a3 = 90.0;

// Servo target angle
int t1 = 90;
int t2 = 90;
int t3 = 90;

// Tốc độ đổi target khi giữ nút
const int stepS = 1;

// Chu kỳ cập nhật servo
const int servoTickMs = 20;
unsigned long lastServoTick = 0;

// Hệ số easing: càng nhỏ càng mềm, càng lớn càng nhanh
const float servoEase = 0.3;

// Giới hạn servo 1 (chân 5)
const int SERVO1_MIN = 80;
const int SERVO1_MAX = 170;

// Giới hạn servo 2 (chân 6)
const int SERVO2_MIN = 90;
const int SERVO2_MAX = 180;

// Giới hạn servo 3 (chân 3)
const int SERVO3_MIN = 0;
const int SERVO3_MAX = 180;

// =========================
// 5 cấp độ tốc độ
// =========================
int speedLevel = 3;   // mặc định mức vừa
bool lastSelectState = false;

const int speedTable[5] = {
  80,   // 1 - siêu chậm
  120,  // 2 - chậm
  170,  // 3 - vừa
  220,  // 4 - nhanh
  255   // 5 - siêu nhanh
};

int currentMaxSpeed() {
  return speedTable[speedLevel - 1];
}

void setMotor(int lp, int rp, int sp) {
  sp = constrain(sp, -255, 255);

  if (sp > 0) {
    analogWrite(lp, sp);
    analogWrite(rp, 0);
  } else if (sp < 0) {
    analogWrite(lp, 0);
    analogWrite(rp, -sp);
  } else {
    analogWrite(lp, 0);
    analogWrite(rp, 0);
  }
}

int dz(int v) {
  if (abs(v) < 15) return 0;
  return v;
}

void driveTank(int throttle, int turn) {
  int leftSpeed  = throttle + turn;
  int rightSpeed = throttle - turn;

  leftSpeed  = constrain(leftSpeed, -255, 255);
  rightSpeed = constrain(rightSpeed, -255, 255);

  // Motor trái dùng RIGHT_*
  // Motor phải dùng LEFT_*
  setMotor(RIGHT_LPWM, RIGHT_RPWM, leftSpeed);
  setMotor(LEFT_LPWM, LEFT_RPWM, rightSpeed);
}

// Cua trái: bên trái dừng, bên phải chạy
void steerLeftPivot(int speed) {
  speed = constrain(speed, -255, 255);
  setMotor(RIGHT_LPWM, RIGHT_RPWM, 0);
  setMotor(LEFT_LPWM, LEFT_RPWM, speed);
}

// Cua phải: bên phải dừng, bên trái chạy
void steerRightPivot(int speed) {
  speed = constrain(speed, -255, 255);
  setMotor(RIGHT_LPWM, RIGHT_RPWM, speed);
  setMotor(LEFT_LPWM, LEFT_RPWM, 0);
}

void updateServosSmooth() {
  unsigned long now = millis();
  if (now - lastServoTick >= (unsigned long)servoTickMs) {
    float oldA1 = a1;
    float oldA2 = a2;
    float oldA3 = a3;

    a1 = a1 + (t1 - a1) * servoEase;
    a2 = a2 + (t2 - a2) * servoEase;
    a3 = a3 + (t3 - a3) * servoEase;

    a1 = constrain(a1, SERVO1_MIN, SERVO1_MAX);
    a2 = constrain(a2, SERVO2_MIN, SERVO2_MAX);
    a3 = constrain(a3, SERVO3_MIN, SERVO3_MAX);

    if ((int)(oldA1 + 0.5) != (int)(a1 + 0.5)) {
      s1.write((int)(a1 + 0.5));
    }

    if ((int)(oldA2 + 0.5) != (int)(a2 + 0.5)) {
      s2.write((int)(a2 + 0.5));
    }

    if ((int)(oldA3 + 0.5) != (int)(a3 + 0.5)) {
      s3.write((int)(a3 + 0.5));
    }

    lastServoTick = now;
  }
}

void setup() {
  pinMode(RIGHT_LPWM, OUTPUT);
  pinMode(RIGHT_RPWM, OUTPUT);
  pinMode(LEFT_LPWM, OUTPUT);
  pinMode(LEFT_RPWM, OUTPUT);

  pinMode(RIGHT_LEN, OUTPUT);
  pinMode(RIGHT_REN, OUTPUT);
  pinMode(LEFT_LEN, OUTPUT);
  pinMode(LEFT_REN, OUTPUT);

  digitalWrite(RIGHT_LEN, HIGH);
  digitalWrite(RIGHT_REN, HIGH);
  digitalWrite(LEFT_LEN, HIGH);
  digitalWrite(LEFT_REN, HIGH);

  s1.attach(SERVO1_PIN);
  s2.attach(SERVO2_PIN);
  s3.attach(SERVO3_PIN);

  a1 = constrain(a1, SERVO1_MIN, SERVO1_MAX);
  t1 = constrain(t1, SERVO1_MIN, SERVO1_MAX);

  a2 = constrain(a2, SERVO2_MIN, SERVO2_MAX);
  t2 = constrain(t2, SERVO2_MIN, SERVO2_MAX);

  a3 = constrain(a3, SERVO3_MIN, SERVO3_MAX);
  t3 = constrain(t3, SERVO3_MIN, SERVO3_MAX);

  s1.write((int)(a1 + 0.5));
  s2.write((int)(a2 + 0.5));
  s3.write((int)(a3 + 0.5));

  Serial.begin(9600);
  ps2x.config_gamepad(PS2_CLK, PS2_CMD, PS2_SEL, PS2_DAT, false, false);

  Serial.println("Robot ready - 3 servo + left/right pivot");
  Serial.print("Speed level: ");
  Serial.println(speedLevel);
}

void loop() {
  ps2x.read_gamepad(false, vibrate);

  int lx = ps2x.Analog(PSS_LX) - 128;
  int ly = ps2x.Analog(PSS_LY) - 128;

  lx = dz(lx);
  ly = dz(ly);

  int maxSpeed = currentMaxSpeed();

  int turn = map(lx, -128, 127, -maxSpeed, maxSpeed);
  int throttle = map(ly, -128, 127, maxSpeed, -maxSpeed);

  bool pivotMode = false;

  // =========================
  // Bấm SELECT để đổi tốc độ:
  // 1-2-3-4-5-1-...
  // =========================
  bool selectNow = ps2x.Button(PSB_SELECT);
  if (selectNow && !lastSelectState) {
    speedLevel++;
    if (speedLevel > 5) speedLevel = 1;

    Serial.print("Speed level: ");
    Serial.print(speedLevel);
    Serial.print(" - maxSpeed: ");
    Serial.println(currentMaxSpeed());
  }
  lastSelectState = selectNow;

  // D-pad
  if (ps2x.Button(PSB_PAD_UP)) {
    throttle = maxSpeed;
    turn = 0;
  }

  if (ps2x.Button(PSB_PAD_DOWN)) {
    throttle = -maxSpeed;
    turn = 0;
  }

  if (ps2x.Button(PSB_PAD_LEFT)) {
    throttle = 0;
    turn = -maxSpeed;
  }

  if (ps2x.Button(PSB_PAD_RIGHT)) {
    throttle = 0;
    turn = maxSpeed;
  }

  // Servo chân 5: L1 / R1
  if (ps2x.Button(PSB_L1)) t1 -= stepS;
  if (ps2x.Button(PSB_R1)) t1 += stepS;

  // Servo chân 6: TRIANGLE / CROSS
  if (ps2x.Button(PSB_TRIANGLE)) t2 += stepS;
  if (ps2x.Button(PSB_CROSS))    t2 -= stepS;

  // Servo chân 3: L2 / R2
  if (ps2x.Button(PSB_L2)) t3 -= stepS;
  if (ps2x.Button(PSB_R2)) t3 += stepS;

  // Cua trái / phải theo cấp độ tốc độ hiện tại
  if (ps2x.Button(PSB_SQUARE)) {
    steerLeftPivot(maxSpeed);
    pivotMode = true;
  }

  if (ps2x.Button(PSB_CIRCLE)) {
    steerRightPivot(maxSpeed);
    pivotMode = true;
  }

  t1 = constrain(t1, SERVO1_MIN, SERVO1_MAX);
  t2 = constrain(t2, SERVO2_MIN, SERVO2_MAX);
  t3 = constrain(t3, SERVO3_MIN, SERVO3_MAX);

  updateServosSmooth();

  if (!pivotMode) {
    driveTank(throttle, turn);
  }

  delay(10);
}
