// ============================================================
//  sensors.cpp - 센서 읽기
// ============================================================
#include "sensors.h"
#include "config.h"
#include <DHT.h>   // Adafruit DHT sensor library

static DHT dht(PIN_DHT, DHT22);

static float temperature = NAN;
static float humidity    = NAN;

void sensorsInit() {
  pinMode(PIN_US_TRIG, OUTPUT);
  pinMode(PIN_US_ECHO, INPUT);
  digitalWrite(PIN_US_TRIG, LOW);
  dht.begin();
  calibrateCoinSensor();
}

// ---------------- 가변저항 (ADC) ----------------
// analogRead는 0~5V를 0~1023 숫자로 바꿔준다 (10비트 ADC).
int readPot() {
  return analogRead(PIN_POT);
}

// ============================================================
//  동전 감지 (LED + 조도센서 = 직접 만든 "광 게이트")
//
//  경사로 한쪽 벽에 LED, 반대쪽 벽에 조도센서를 마주 보게 단다.
//  평소에는 LED 빛이 조도센서에 닿아서 밝다(숫자 큼).
//  동전이 굴러가며 사이를 지나가면 빛이 가려져 잠깐 어두워진다(숫자 작아짐).
//  → "어두워졌다가 다시 밝아지면" 동전 1개로 센다.
//
//  회로: 5V ─ 조도센서 ─ A1 ─ 10kΩ ─ GND  (밝을수록 A1 전압이 올라감)
// ============================================================
static int  coinBaseline = 500;      // 동전이 없을 때 밝기
static bool blocked      = false;    // 지금 빛이 가려져 있는지
static unsigned long blockStartMs = 0;

void calibrateCoinSensor() {
  long sum = 0;
  for (int i = 0; i < 16; i++) {     // 16번 읽어서 평균 (노이즈 줄이기)
    sum += analogRead(PIN_LDR);
    delay(5);
  }
  coinBaseline = sum / 16;
  if (coinBaseline < 50) coinBaseline = 50;
  blocked = false;
}

int getCoinBaseline() {
  return coinBaseline;
}

static unsigned long lastBaselineMs = 0;   // 기준값을 마지막으로 갱신한 시각
static unsigned long ignoreUntilMs  = 0;   // 이 시각까지 동전 감지 안 함
static bool          rebaseAfterPause = false;

// 릴레이(스탠드)나 걸쇠 모터가 움직이면 전압이 잠깐 흔들리고,
// 스탠드 불빛이 상자 안으로 새어 들어와 조도센서 값이 바뀔 수 있다.
// → 그동안은 동전 감지를 멈추고, 끝나면 그때 밝기를 새 기준값으로 잡는다.
void coinPause(unsigned int ms) {
  ignoreUntilMs = millis() + ms;
  rebaseAfterPause = true;
  blocked = false;
}

bool checkCoin() {
  // 4번 읽어 평균 → 전원·불빛 잡음으로 값이 한 번씩 튀는 걸 줄인다
  int raw = (analogRead(PIN_LDR) + analogRead(PIN_LDR) + analogRead(PIN_LDR) + analogRead(PIN_LDR)) / 4;
  int blockLevel = (long)coinBaseline * COIN_BLOCK_PERCENT / 100;
  int clearLevel = (long)coinBaseline * COIN_CLEAR_PERCENT / 100;
  unsigned long now = millis();

  if ((long)(ignoreUntilMs - now) > 0) return false;   // 멈춤 시간 중
  if (rebaseAfterPause) {                               // 멈춤이 끝난 직후: 지금 밝기를 기준으로
    rebaseAfterPause = false;
    coinBaseline = raw < 50 ? 50 : raw;
    lastBaselineMs = now;
    return false;
  }

  if (!blocked) {
    if (raw < blockLevel) {          // 빛이 가려지기 시작
      blocked = true;
      blockStartMs = now;
    } else if (now - lastBaselineMs >= 200) {
      // 가려지지 않았을 때는 기준값을 아주 천천히 따라간다. (0.2초마다 1/16씩 → 약 3초)
      // (방 밝기나 LED 밝기가 조금씩 변해도 자동으로 맞춰짐)
      // 주의: 매 loop마다 따라가면 기준값이 동전 그림자를 같이 따라 내려가서 감지를 못 한다!
      lastBaselineMs = now;
      coinBaseline = (coinBaseline * 15L + raw) / 16;
    }
    return false;
  }

  // 여기부터는 가려져 있는 상태
  if (raw > clearLevel) {            // 다시 밝아짐 = 동전이 지나감
    blocked = false;
    unsigned long dur = now - blockStartMs;
    // 너무 짧으면 노이즈, 너무 길면 동전이 아니라 뭔가 막혀 있던 것
    if (dur >= COIN_MIN_BLOCK_MS && dur <= COIN_MAX_BLOCK_MS) {
      // 동전 하나를 셌으면 0.6초 동안은 다시 세지 않는다.
      // (동전이 굴러가다 튀거나, 구멍으로 떨어지며 그림자가 한 번 더 생겨서 두 번 세는 것 방지)
      coinPause(600);
      return true;
    }
    return false;
  }
  return false;
}

// ---------------- 초음파 HC-SR04 ----------------
// Trig에 10us 펄스를 주면 초음파를 쏘고,
// 돌아올 때까지 걸린 시간만큼 Echo가 HIGH가 된다.
// 소리는 1cm 왕복에 약 58us → 거리(cm) = 시간(us) / 58
int readDistanceCm() {
  digitalWrite(PIN_US_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_US_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_US_TRIG, LOW);

  // 최대 25ms만 기다린다 (약 4m). 안 돌아오면 0을 반환.
  unsigned long duration = pulseIn(PIN_US_ECHO, HIGH, 25000UL);
  if (duration == 0) return 999;     // 측정 실패 = 아주 멀다고 처리
  return duration / 58;
}

// ---------------- DHT22 ----------------
void updateDht() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  // 읽기에 실패하면 NAN이 나온다. 실패한 값은 버리고 이전 값을 유지.
  if (!isnan(t)) temperature = t;
  if (!isnan(h)) humidity = h;
}

float getTemperature() { return temperature; }
float getHumidity()    { return humidity; }