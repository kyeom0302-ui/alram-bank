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
#include "sensors.h"
#include <EEPROM.h>

// 걸쇠 팔이 지금 어느 쪽에 있는지 EEPROM에 기억한다.
// → 전원을 켤 때(웹 연결 시 자동 리셋 포함)마다 이미 잠긴 걸쇠를 또 돌리지 않게.
const int     LATCH_EE_ADDR = 100;    // 저축 데이터(0번~)와 겹치지 않는 주소
const uint8_t POS_LOCKED    = 0xA5;
const uint8_t POS_OPEN      = 0x5A;   // 그 외 값 = 처음 켠 경우 → 잠김으로 가정

static uint8_t savedPos() { return EEPROM.read(LATCH_EE_ADDR); }
static void    savePos(uint8_t p) { EEPROM.update(LATCH_EE_ADDR, p); }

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
  // 처음 켠 경우(EEPROM에 기록 없음)는 "잠긴 위치"라고 가정한다.
  // → 전원 켜기 전에 팔을 손으로 잠긴 위치(아래)에 두면 된다.
  uint8_t p = savedPos();
  if (p != POS_LOCKED && p != POS_OPEN) savePos(POS_LOCKED);
}

void latchLock() {
  if (savedPos() == POS_LOCKED) return;   // 이미 잠긴 위치면 안 돌림
  savePos(POS_LOCKED);
  coinPause(LATCH_MOVE_MS + 400);         // 모터 도는 동안 동전 감지 멈춤
  digitalWrite(PIN_MOTOR_IN1, HIGH);
  digitalWrite(PIN_MOTOR_IN2, LOW);
  analogWrite(PIN_MOTOR_PWM, LATCH_SPEED);
  moving = true;
  moveStartMs = millis();
}

void latchOpen() {
  if (savedPos() == POS_OPEN) return;     // 이미 열린 위치면 안 돌림
  savePos(POS_OPEN);
  coinPause(LATCH_MOVE_MS + 400);         // 모터 도는 동안 동전 감지 멈춤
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
