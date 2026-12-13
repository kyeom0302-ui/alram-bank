// ============================================================
//  buttons.h - 알람 끄기 / 스누즈 버튼 (외부 인터럽트)
// ============================================================
#pragma once
#include <Arduino.h>

void buttonsInit();
bool takeAlarmPressed();    // 알람 끄기 버튼이 눌렸으면 true를 한 번 돌려주고 지움
bool takeSnoozePressed();   // 스누즈 버튼이 눌렸으면 true를 한 번 돌려주고 지움
