// ============================================================
//  actuators.cpp - 출력·구동 장치 제어
// ============================================================
#include "actuators.h"
#include "config.h"
#include "latch.h"
#include "sensors.h"
#include <Adafruit_NeoPixel.h>   // Adafruit NeoPixel 라이브러리
#include <string.h>              // memcmp, memcpy

static Adafruit_NeoPixel ring(NUM_PIXELS, PIN_NEOPIXEL, NEO_GRBW + NEO_KHZ800);  // 키트 링 = RGBW (LED 하나에 4바이트)
static bool lampOn = false;

void actuatorsInit() {
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_LED_LOCK, OUTPUT);
  pinMode(PIN_LED_COIN, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  setLamp(false);
  setLockLed(false);
  setCoinLed(true);        // 동전 감지 LED는 항상 켜둔다

  ring.begin();
  ring.setBrightness(255); // 밝기는 아래 scale()에서 직접 계산한다
  ring.clear();
  ring.show();
}

// ---- 출금 문 (DC모터 걸쇠는 latch.cpp) ----
void lockDoor() { latchLock(); setLockLed(true); }
void openDoor() { latchOpen(); setLockLed(false); }

// ---- 릴레이, LED ----
void setLamp(bool on) {
  if (on != lampOn) coinPause(600);   // 릴레이 딸깍 → 전압·불빛 흔들림 무시
  lampOn = on;
  bool level = RELAY_ACTIVE_HIGH ? on : !on;
  digitalWrite(PIN_RELAY, level ? HIGH : LOW);
}
bool isLampOn() { return lampOn; }
void setLockLed(bool on) { digitalWrite(PIN_LED_LOCK, on ? HIGH : LOW); }
void setCoinLed(bool on) { digitalWrite(PIN_LED_COIN, on ? HIGH : LOW); }

// ============================================================
//  부저 - 멜로디를 "기다리지 않고(non-blocking)" 연주하기
//
//  delay()로 음 길이를 기다리면 그동안 동전도 못 세고 버튼 반응도 늦다.
//  그래서 "지금 몇 번째 음인지"와 "언제 끝나는지"만 기억해두고,
//  loop()에서 buzzerUpdate()가 시간이 됐을 때 다음 음으로 넘긴다.
//  tone()은 Timer2로 소리 주파수(사각파 PWM)를 만든다.
// ============================================================
struct Note {
  uint16_t freq;   // 주파수(Hz), 0이면 쉼표
  uint16_t ms;     // 길이
};

static const Note SND_ALARM[] = { {1047, 120}, {0, 60}, {1047, 120}, {0, 60}, {1319, 120}, {0, 60}, {1568, 250}, {0, 300} };
static const Note SND_COIN[]  = { {1976, 70}, {2637, 220} };
static const Note SND_FINE[]  = { {330, 180}, {0, 60}, {262, 400} };
static const Note SND_OK[]    = { {1568, 120} };
static const Note SND_FAIL[]  = { {200, 350} };
static const Note SND_WAKE[]  = { {523, 140}, {659, 140}, {784, 140}, {1047, 320} };
static const Note SND_GOAL[]  = { {523, 120}, {523, 120}, {523, 120}, {659, 360}, {0, 60}, {587, 120}, {659, 120}, {784, 500} };
static const Note SND_BEEP[]  = { {1500, 60} };

static const Note*   curSong   = nullptr;   // 지금 연주 중인 멜로디
static uint8_t       songLen   = 0;
static uint8_t       noteIndex = 0;
static unsigned long noteEndMs = 0;

static void startSong(const Note* song, uint8_t len) {
  curSong   = song;
  songLen   = len;
  noteIndex = 0;
  noteEndMs = 0;      // 0이면 다음 buzzerUpdate()에서 바로 첫 음 시작
}

// 배열 길이 = 전체 크기 / 원소 하나 크기
#define SONG(arr) startSong(arr, sizeof(arr) / sizeof(arr[0]))

void playAlarm() { SONG(SND_ALARM); }
void playCoin()  { SONG(SND_COIN); }
void playFine()  { SONG(SND_FINE); }
void playOk()    { SONG(SND_OK); }
void playFail()  { SONG(SND_FAIL); }
void playWake()  { SONG(SND_WAKE); }
void playGoal()  { SONG(SND_GOAL); }
void playBeep()  { SONG(SND_BEEP); }

void stopSound() {
  curSong = nullptr;
  noTone(PIN_BUZZER);
}

bool isSoundPlaying() {
  return curSong != nullptr;
}

void buzzerUpdate() {
  if (curSong == nullptr) return;                  // 연주 중이 아니면 할 일 없음
  unsigned long now = millis();
  if (noteEndMs != 0 && now < noteEndMs) return;   // 아직 현재 음이 안 끝남

  if (noteIndex >= songLen) {                      // 마지막 음까지 끝남
    noTone(PIN_BUZZER);
    curSong = nullptr;
    return;
  }

  const Note& n = curSong[noteIndex];
  if (n.freq == 0) noTone(PIN_BUZZER);             // 쉼표
  else             tone(PIN_BUZZER, n.freq);
  noteEndMs = now + n.ms;
  noteIndex++;
}

// ============================================================
//  NeoPixel 링 패턴
//  ring.setPixelColor(번호, 색)로 칠하고 ring.show()로 실제 전송.
// ============================================================

// ring.show()는 데이터를 보내는 동안(약 0.6ms) 인터럽트를 전부 끈다.
// 그 사이 tone()의 Timer2 인터럽트가 멈춰서 부저 소리가 "드르륵" 끊긴다.
// → 색이 실제로 바뀌었을 때만 보내서 show() 횟수를 줄인다.
static uint8_t lastPixels[NUM_PIXELS * 4];
static void showRing() {
  uint8_t* px = ring.getPixels();
  if (memcmp(px, lastPixels, sizeof(lastPixels)) == 0) return;   // 바뀐 게 없으면 안 보냄
  memcpy(lastPixels, px, sizeof(lastPixels));
  ring.show();
}

// 밝기(0~255)를 적용한 색 만들기. MAX_BRIGHTNESS를 넘지 않게 한 번 더 줄인다.
static uint32_t scaled(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness) {
  uint16_t k = (uint16_t)brightness * MAX_BRIGHTNESS / 255;
  return ring.Color(r * k / 255, g * k / 255, b * k / 255);
}

void ringIdle(long saved, long goal, long debt, uint8_t brightness) {
  if (goal <= 0) goal = 1;
  // 금색 = 저축 진행도 (목표 대비 몇 칸)
  long lit = saved * NUM_PIXELS / goal;
  if (lit > NUM_PIXELS) lit = NUM_PIXELS;
  // 빨간색 = 미납 벌금 (500원당 한 칸, 링의 끝에서부터 거꾸로 채움)
  long red = debt / COIN_VALUE;
  if (red > NUM_PIXELS / 2) red = NUM_PIXELS / 2;

  for (uint8_t i = 0; i < NUM_PIXELS; i++) {
    uint32_t c;
    if (i >= NUM_PIXELS - red)  c = scaled(255, 0, 0, brightness);
    else if (i < lit)           c = scaled(255, 160, 0, brightness);
    else                        c = scaled(60, 35, 10, brightness);    // 빈 칸은 은은한 주황 무드등
    ring.setPixelColor(i, c);
  }
  showRing();
}

void ringSunrise(float t) {
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  // 처음엔 어두운 빨강 → 주황 → 마지막엔 따뜻한 흰색 (해 뜨는 색 변화)
  uint8_t r = 255;
  uint8_t g = 40 + 180 * t;
  uint8_t b = 120 * t * t;
  uint8_t brightness = 5 + 250 * t;
  ring.fill(scaled(r, g, b, brightness));
  showRing();
}

void ringAlarm(unsigned long now) {
  bool on = (now / 300) % 2 == 0;        // 0.3초마다 번쩍
  ring.fill(on ? scaled(255, 230, 180, 255) : scaled(255, 80, 0, 120));
  showRing();
}

void ringStanding(float t) {
  uint8_t lit = t * NUM_PIXELS;
  for (uint8_t i = 0; i < NUM_PIXELS; i++) {
    ring.setPixelColor(i, i < lit ? scaled(0, 200, 255, 200) : scaled(255, 80, 0, 60));
  }
  showRing();
}

void ringMission(uint8_t target, uint8_t cursor) {
  ring.clear();
  ring.setPixelColor(target, scaled(255, 0, 0, 255));          // 목표 = 빨강
  if (cursor == target) {
    ring.setPixelColor(cursor, scaled(200, 0, 255, 255));       // 겹치면 보라
  } else {
    ring.setPixelColor(cursor, scaled(0, 80, 255, 255));        // 내 다이얼 = 파랑
  }
  showRing();
}

void ringCelebrate(unsigned long now) {
  // 색상환(Hue)을 시간에 따라 돌려서 무지개가 회전하는 효과
  uint16_t offset = now * 64;
  uint16_t k = MAX_BRIGHTNESS;
  for (uint8_t i = 0; i < NUM_PIXELS; i++) {
    uint16_t hue = offset + (uint32_t)i * 65536L / NUM_PIXELS;
    ring.setPixelColor(i, ring.ColorHSV(hue, 255, k));
  }
  showRing();
}

void ringOff() {
  ring.clear();
  showRing();
}
