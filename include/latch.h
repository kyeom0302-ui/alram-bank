// ============================================================
//  latch.h - 출금 문 걸쇠 (DC 기어드모터 + TB6612)
// ============================================================
#pragma once
#include <Arduino.h>

void latchInit();
void latchLock();       // 걸쇠 팔을 내려서 잠그기 (모터 정방향 잠깐)
void latchOpen();       // 걸쇠 팔을 올려서 열기 (모터 역방향 잠깐)
void latchBoot(bool wantLocked);  // 켤 때: 기억된 위치와 다를 때만 돌리기
void latchUpdate();     // 매 loop마다 호출: 정해진 시간이 지나면 모터 멈춤
