// ============================================================
//  actuators.h - 출력 장치 (출금 문, 릴레이, LED, 부저, NeoPixel)
//  (걸쇠 모터는 latch.cpp, 게이지 서보는 gauge.cpp에서 다룬다)
// ============================================================
#pragma once
#include <Arduino.h>

void actuatorsInit();

// ---- 출금 문 (DC모터 걸쇠 + 잠금 LED) ----
void lockDoor();
void openDoor();

// ---- 릴레이, LED ----
void setLamp(bool on);      // 기상 스탠드 (릴레이)
bool isLampOn();
void setLockLed(bool on);
void setCoinLed(bool on);   // 동전 감지용 LED

// ---- 부저 (소리는 loop()에서 buzzerUpdate()로 진행) ----
void playAlarm();       // 알람 멜로디 (한 번 재생, 끝나면 main이 다시 부름)
void playCoin();        // 동전 들어옴 "띠링"
void playFine();        // 벌금 경고 "빠밤"
void playOk();          // 미션 정답 "삑"
void playFail();        // 미션 오답 "뿌우"
void playWake();        // 기상 성공 멜로디
void playGoal();        // 목표 달성 팡파레
void playBeep();        // 짧은 확인음
void stopSound();
bool isSoundPlaying();
void buzzerUpdate();    // 매 loop마다 호출: 다음 음으로 넘어갈 시간인지 확인

// ---- NeoPixel 링 ----
// brightness는 0~255. 실제로는 MAX_BRIGHTNESS를 넘지 않게 줄여서 쓴다.
void ringIdle(long saved, long goal, long debt, uint8_t brightness);  // 저축 진행도 + 미납 벌금
void ringSunrise(float t);                         // t: 0(시작) ~ 1(알람 시각) 점점 밝아짐
void ringAlarm(unsigned long now);                 // 알람 중 번쩍번쩍
void ringStanding(float t);                        // 서 있는 시간 채우기 (0~1)
void ringMission(uint8_t target, uint8_t cursor);  // 빨강 = 목표, 파랑 = 내 다이얼
void ringCelebrate(unsigned long now);             // 무지개
void ringOff();
