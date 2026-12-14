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
static unsigned long moveDurMs   = 0;   // 이번에 돌릴 시간

// 멈출 때는 "브레이크"(IN1=IN2=HIGH)를 건다.
// 그냥 전원만 끊으면(IN1=IN2=LOW) 관성으로 조금 더 돌아서, 반복할수록 팔 위치가 한쪽으로 밀린다.
// 브레이크를 걸면 바로 서고, 멈춰 있는 동안에도 팔이 쉽게 안 돌아간다. (TB6612 short brake)
static void motorStop() {
  digitalWrite(PIN_MOTOR_IN1, HIGH);
  digitalWrite(PIN_MOTOR_IN2, HIGH);
  analogWrite(PIN_MOTOR_PWM, 255);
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
  savePos(POS_LOCKED);
  moveDurMs = LATCH_LOCK_MS;
  coinPause(moveDurMs + 400);             // 모터 도는 동안 동전 감지 멈춤
  digitalWrite(PIN_MOTOR_IN1, HIGH);
  digitalWrite(PIN_MOTOR_IN2, LOW);
  analogWrite(PIN_MOTOR_PWM, LATCH_SPEED);
  moving = true;
  moveStartMs = millis();
}

void latchOpen() {
  savePos(POS_OPEN);
  moveDurMs = LATCH_OPEN_MS;
  coinPause(moveDurMs + 400);             // 모터 도는 동안 동전 감지 멈춤
  digitalWrite(PIN_MOTOR_IN1, LOW);
  digitalWrite(PIN_MOTOR_IN2, HIGH);
  analogWrite(PIN_MOTOR_PWM, LATCH_SPEED);
  moving = true;
  moveStartMs = millis();
}

// 켤 때만 사용: EEPROM에 기억된 위치와 원하는 위치가 다를 때만 돌린다.
// (웹 연결할 때마다 UNO가 리셋되는데, 이미 잠긴 걸쇠를 또 돌리면 넘어가 버리기 때문)
void latchBoot(bool wantLocked) {
  uint8_t p = savedPos();
  if (wantLocked && p != POS_LOCKED) latchLock();
  else if (!wantLocked && p != POS_OPEN) latchOpen();
}

void latchUpdate() {
  if (moving && millis() - moveStartMs >= moveDurMs) {
    motorStop();
    moving = false;
  }
}
