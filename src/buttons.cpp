// ============================================================
//  buttons.cpp - 외부 인터럽트(INT0, INT1)로 버튼 입력 받기
//
//  버튼은 INPUT_PULLUP으로 설정해서 평소 HIGH, 누르면 LOW가 된다.
//  HIGH → LOW로 떨어지는 순간(FALLING)에 ISR이 실행된다.
//
//  ISR 안에서는 "눌렸다"는 깃발(flag)만 세우고,
//  실제 처리(소리 내기, 상태 바꾸기)는 loop()에서 한다.
//  → ISR을 짧게 유지하는 것이 인터럽트 사용의 기본 원칙.
// ============================================================
#include "buttons.h"
#include "config.h"

const unsigned long DEBOUNCE_MS = 200;   // 버튼 떨림(채터링) 무시 시간

// ISR과 loop()가 같이 쓰는 변수는 volatile
static volatile bool alarmFlag  = false;
static volatile bool snoozeFlag = false;
static volatile unsigned long lastAlarmMs  = 0;
static volatile unsigned long lastSnoozeMs = 0;

// INT0 (2번 핀) ISR
static void onAlarmISR() {
  unsigned long now = millis();
  if (now - lastAlarmMs > DEBOUNCE_MS) {   // 마지막으로 인정한 입력보다 200ms 이상 지났을 때만
    alarmFlag = true;
    lastAlarmMs = now;
  }
}

// INT1 (3번 핀) ISR
static void onSnoozeISR() {
  unsigned long now = millis();
  if (now - lastSnoozeMs > DEBOUNCE_MS) {
    snoozeFlag = true;
    lastSnoozeMs = now;
  }
}

void buttonsInit() {
  pinMode(PIN_BTN_ALARM, INPUT_PULLUP);
  pinMode(PIN_BTN_SNOOZE, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_ALARM), onAlarmISR, FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_SNOOZE), onSnoozeISR, FALLING);
}

// 깃발을 읽고 바로 내리는 동안 ISR이 끼어들지 않게 잠깐 인터럽트를 막는다.
//
// 잡음 거르기: 앞판까지 긴 선은 릴레이·모터·NeoPixel이 움직일 때 잡음이 타서
// 아주 짧은 LOW 펄스(가짜 눌림)가 생길 수 있다. 진짜로 누른 거라면 loop가 확인하는
// 순간에도 손가락이 아직 버튼을 누르고 있으므로(LOW), 그때 HIGH면 잡음으로 보고 버린다.
bool takeAlarmPressed() {
  noInterrupts();
  bool pressed = alarmFlag;
  alarmFlag = false;
  interrupts();
  return pressed && digitalRead(PIN_BTN_ALARM) == LOW;
}

bool takeSnoozePressed() {
  noInterrupts();
  bool pressed = snoozeFlag;
  snoozeFlag = false;
  interrupts();
  return pressed && digitalRead(PIN_BTN_SNOOZE) == LOW;
}
