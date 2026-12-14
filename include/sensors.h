// ============================================================
//  sensors.h - 가변저항, 동전 감지(조도센서), 초음파, DHT22
// ============================================================
#pragma once
#include <Arduino.h>

void  sensorsInit();

int   readPot();               // 가변저항 0~1023 (ADC)

void  calibrateCoinSensor();   // 지금 밝기를 "동전 없음" 기준값으로 저장
int   getCoinBaseline();       // 기준 밝기 값
void  coinPause(unsigned int ms); // 릴레이·모터가 움직일 때 잠깐 동전 감지 멈추기 (전압·빛 흔들림 무시)
bool  checkCoin();             // 매 loop마다 호출. 동전 하나가 지나갔으면 true

int   readDistanceCm();        // 초음파 거리(cm), 측정 실패 시 999

void  updateDht();             // 주기적으로 불러주면 온습도 갱신
float getTemperature();        // 실패하면 NAN
float getHumidity();           // 실패하면 NAN
