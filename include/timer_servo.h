// ============================================================
//  timer_servo.h - Timer1 하나로 "서보 PWM"과 "1초 타이머"를 같이 처리
// ============================================================
#pragma once
#include <Arduino.h>

void    timerServoInit();            // Timer1 레지스터 설정
void    servoWrite(uint8_t angle);   // 서보 각도 설정 (0~180도)
uint8_t takeElapsedSeconds();        // 지난번 호출 이후 지난 초(second) 수를 가져오고 0으로 비움
