// ============================================================
//  latch.cpp - 출금 문 걸쇠
//
//  선반 아래에 DC 기어드모터를 붙이고, 축에 막대(걸쇠 팔)를 붙인다.
//    잠금: 정방향(AIN1=HIGH, AIN2=LOW)으로 0.5초 → 팔이 내려와 문 블록 뒤를 막음
//    열림: 역방향(AIN1=LOW, AIN2=HIGH)으로 0.5초 → 팔이 올라가 비켜남
//  팔은 멈춤 블록(또는 선반)에 닿으면 더 못 돌기 때문에,
//  "정해진 시간만큼만 돌리기"로 충분하다. (기어드모터라 힘이 세다)
//  속도는 TB6612 PWMA 핀의 PWM 듀티로 정한다.
// ============================================================
#include "latch.h"
#include "config.h"

static bool moving = false;
static unsigned long moveStartMs = 0;

static void motorStop() {
  digitalWrite(PIN_MOTOR_IN1, LOW);
  digitalWrite(PIN_MOTOR_IN2, LOW);
  analogWrite(PIN_MOTOR_PWM, 0);
}

void latchInit() {
  pinMode(PIN_MOTOR_PWM, OUTPUT);
  pinMode(PIN_MOTOR_IN1, OUTPUT);
  pinMode(PIN_MOTOR_IN2, OUTPUT);
  motorStop();
}

void latchLock() {
  digitalWrite(PIN_MOTOR_IN1, HIGH);
  digitalWrite(PIN_MOTOR_IN2, LOW);
  analogWrite(PIN_MOTOR_PWM, LATCH_SPEED);
  moving = true;
  moveStartMs = millis();
}

void latchOpen() {
  digitalWrite(PIN_MOTOR_IN1, LOW);
  digitalWrite(PIN_MOTOR_IN2, HIGH);
  analogWrite(PIN_MOTOR_PWM, LATCH_SPEED);
  moving = true;
  moveStartMs = millis();
}

void latchUpdate() {
  if (moving && millis() - moveStartMs >= LATCH_MOVE_MS) {
    motorStop();
    moving = false;
  }
}
