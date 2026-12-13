// ============================================================
//  gauge.cpp - 저축 게이지 바늘
//
//  서보 팔에 바늘을 붙이고, 옆판에 반원 눈금판(0원 ~ 목표)을 그린다.
//  서보는 각도를 주면 그 위치로 정확히 가기 때문에 따로 위치 센서가 필요 없다.
//  실제 PWM 파형은 timer_servo.cpp의 Timer1이 만든다.
//
//  바늘이 한 번에 휙 움직이지 않게, 12ms마다 1도씩 목표 각도로 다가간다.
// ============================================================
#include "gauge.h"
#include "config.h"
#include "timer_servo.h"

static int curAngle = GAUGE_ZERO_ANGLE;
static int targetAngle = GAUGE_ZERO_ANGLE;
static unsigned long lastStepMs = 0;

static int pctToAngle(int pct) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return map(pct, 0, 100, GAUGE_ZERO_ANGLE, GAUGE_FULL_ANGLE);
}

void gaugeInit(int pct) {
  curAngle = targetAngle = pctToAngle(pct);
  servoWrite(curAngle);
}

void gaugeSetPercent(int pct) {
  targetAngle = pctToAngle(pct);
}

void gaugeUpdate() {
  if (curAngle == targetAngle) return;
  unsigned long now = millis();
  if (now - lastStepMs < GAUGE_STEP_MS) return;
  lastStepMs = now;
  curAngle += (targetAngle > curAngle) ? 1 : -1;
  servoWrite(curAngle);
}
