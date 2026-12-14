// ============================================================
//  갓생 저금통 - main.cpp
//
//  "늦잠 자면 벌금, 그 벌금이 내 저축이 된다"
//   - 알람 10분 전부터 일출 조명 → 알람 + 기상 스탠드
//   - 저금통 앞에 5초 서 있고, 다이얼 미션 3번 성공해야 알람 꺼짐
//   - 스누즈 = 벌금 500원, 10분 안에 못 일어나면 늦잠 벌금 1000원
//   - 동전을 넣으면 저축 + 벌금 차감, 목표 금액을 채우면 출금 문이 열림
//   - 옆면의 저축 게이지 바늘(서보)이 저축한 만큼 움직임, 출금 문 걸쇠는 DC모터
//
//  상태 머신(FSM):
//   IDLE ──(알람 10분 전)──▶ SUNRISE ──(알람 시각)──▶ RINGING ◀──(5분 후)── SNOOZE
//    ▲                                                │  ▲  └──(스누즈 버튼, 벌금)──▶┘
//    │                                       (5초 서 있음) │(자리 뜸 / 1분 방치)
//    │                                                ▼  │
//    └──(5초 축하)── WOKE ◀──(미션 3번 성공)───────── MISSION
//
//  ISR과 loop()의 관계:
//   - 버튼 ISR(INT0/INT1)  : "눌렸다" 깃발만 세움 → loop()가 확인 후 처리
//   - Timer1 오버플로 ISR  : 1초마다 카운트 증가  → loop()가 꺼내서 시계를 1초씩 진행
//   loop()는 delay로 멈추지 않는다. 모든 시간 관리는 millis()와 Timer1 초 카운트로 한다.
// ============================================================
#include <Arduino.h>
#include "config.h"
#include "timer_servo.h"
#include "buttons.h"
#include "sensors.h"
#include "actuators.h"
#include "protocol.h"
#include "storage.h"
#include "gauge.h"
#include "latch.h"

// ---------------- 상태 정의 ----------------
enum State {
  ST_IDLE,       // 평상시: 저축 진행도 표시, 동전 받기
  ST_SUNRISE,    // 알람 전 일출 조명
  ST_RINGING,    // 알람 울리는 중
  ST_SNOOZE,     // 스누즈 (잠깐 조용)
  ST_MISSION,    // 다이얼 미션 중
  ST_WOKE        // 기상 성공 축하
};

static State state = ST_IDLE;
static unsigned long stateStartMs = 0;

// ---------------- 저장되는 데이터 (EEPROM) ----------------
static BankData data;

// ---------------- 시계 ----------------
// 자정부터 몇 초째인지. PC가 <TIME,초>로 알려주기 전에는 -1 (모름)
static long clockSec = -1;

// ---------------- 아침 알람 기록 ----------------
static bool testMode      = false;  // 시연용 테스트 알람인지 (시간이 짧아짐)
static unsigned long alarmStartMs = 0;   // 처음 알람이 울린 시각
static bool lateFined     = false;  // 늦잠 벌금을 이미 매겼는지
static int  snoozeCount   = 0;
static unsigned long snoozeEndMs  = 0;

// ---------------- 기상 확인 / 미션 ----------------
static int  distanceCm    = -1;     // -1 = 지금은 측정 안 함
static unsigned long standSinceMs = 0;   // 서 있기 시작한 시각 (0 = 안 서 있음)
static unsigned long gaugeHoldUntil = 0;   // 이 시각까지 게이지·링·팡파레를 잠깐 멈춤 (걸쇠 모터에 전원 양보)
static bool goalCelebrate = false;   // 걸쇠가 다 열린 뒤 팡파레 울리기
static unsigned long lastStandSeenMs = 0; // 마지막으로 "서 있음"이 측정된 시각
const unsigned long STAND_GRACE_MS = 1000; // 초음파가 잠깐 튀어도 1초까지는 서 있는 걸로 봐줌
static unsigned long leaveSinceMs = 0;   // 미션 중 자리를 뜬 시각
static uint8_t missionRound  = 0;
static uint8_t missionTarget = 0;
static unsigned long missionInputMs = 0; // 마지막으로 버튼을 누른 시각

// ---------------- 출금 문 ----------------
static bool emergencyOpen = false;     // 비상 출금으로 열어둔 상태인지 (LOCK 명령으로 해제)
static bool doorLocked = true;

// ---------------- 주기 관리 ----------------
static unsigned long lastRingMs = 0;
static unsigned long lastDistMs = 0;
static unsigned long lastDhtMs  = 0;

// ============================================================
//  도우미 함수
// ============================================================
static const __FlashStringHelper* stateName(State s) {
  switch (s) {
    case ST_IDLE:    return F("IDLE");
    case ST_SUNRISE: return F("SUNRISE");
    case ST_RINGING: return F("RINGING");
    case ST_SNOOZE:  return F("SNOOZE");
    case ST_MISSION: return F("MISSION");
    default:         return F("WOKE");
  }
}

static void changeState(State next) {
  // 대기 상태로 돌아올 때: 알람 중 번쩍이던 링 불빛이 사라지며 상자 안 밝기가 바뀌므로
  // 1.5초 쉬었다가 그때 밝기를 동전 센서 기준값으로 다시 잡는다.
  if (next == ST_IDLE && state != ST_IDLE) coinPause(1500);
  state = next;
  stateStartMs = millis();
}

static void reportStatus() {
  sendStatus(stateName(state), clockSec, data.alarmMin, data.saved, data.goal,
             data.debt, distanceCm, getTemperature(), getHumidity(), doorLocked, isLampOn());
}

// 시연 모드면 짧은 시간, 아니면 원래 시간 (초 → 밀리초)
static unsigned long sunriseMs() { return (testMode ? TEST_SUNRISE_SEC : SUNRISE_SEC) * 1000UL; }
static unsigned long snoozeMs()  { return (testMode ? TEST_SNOOZE_SEC  : SNOOZE_SEC)  * 1000UL; }
static unsigned long lateMs()    { return (testMode ? TEST_LATE_SEC    : LATE_LIMIT_SEC) * 1000UL; }

// 사람이 저금통 앞에 서 있는 거리인지
static bool isStanding() {
  return distanceCm >= STAND_MIN_CM && distanceCm <= STAND_MAX_CM;
}

// 목표를 채웠거나 비상 출금 중이면 문을 열고, 아니면 잠근다.
static void updateDoor() {
  bool shouldOpen = (data.saved >= data.goal) || emergencyOpen;
  if (shouldOpen && doorLocked)       { openDoor(); doorLocked = false; }
  else if (!shouldOpen && !doorLocked) { lockDoor(); doorLocked = true; }
}

// 저축 금액에 맞춰 게이지 목표 높이 정하기
static void updateGauge() {
  long pct = data.saved * 100 / data.goal;
  gaugeSetPercent(pct > 100 ? 100 : pct);
}

// 벌금 추가
static void addFine(long amount) {
  data.debt += amount;
  saveData(data);
}

// ============================================================
//  동전 처리
// ============================================================
static void handleCoin() {
  bool wasBelowGoal = data.saved < data.goal;

  data.saved += COIN_VALUE;              // 넣은 돈은 전부 저축
  if (data.debt > 0) {                   // 미납 벌금이 있으면 먼저 갚은 걸로 처리
    data.debt -= COIN_VALUE;
    if (data.debt < 0) data.debt = 0;
  }
  saveData(data);

  sendEvent2(F("COIN"), data.saved, data.debt);
  if (wasBelowGoal && data.saved >= data.goal) {
    // 목표 달성: 걸쇠부터 연다.
    // 걸쇠 모터와 서보(게이지)가 같은 어댑터 전원을 쓰기 때문에, 동시에 움직이면
    // 전압이 떨어져 모터 힘이 약해지고 덜 열린다. → 모터가 다 돌 때까지 게이지는 기다린다.
    // 걸쇠는 [비상 출금]과 똑같이 "모터 혼자" 움직일 때 확실히 열리므로,
    // 모터가 도는 동안은 게이지·링·팡파레를 모두 잠깐 미뤘다가 그 뒤에 시작한다.
    updateDoor();
    gaugeHoldUntil = millis() + LATCH_OPEN_MS + 300;
    goalCelebrate = true;
    updateGauge();
    sendEventNum(F("GOAL"), data.saved);
  } else {
    updateGauge();                       // 게이지 바늘 움직이기
    playCoin();
    updateDoor();
  }
}

// ============================================================
//  알람 관련 상태 전환
// ============================================================
static void startSunrise() {
  changeState(ST_SUNRISE);
  sendEvent(F("SUNRISE"));
}

// again: 스누즈가 끝났거나 미션 중 자리를 떠서 "다시" 울리는 거면 true (아침 기록 유지)
static void startRinging(bool again) {
  if (!again) {                          // 오늘 아침 첫 알람
    alarmStartMs = millis();
    lateFined = false;
    snoozeCount = 0;
  }
  setLamp(true);                         // 기상 스탠드 ON
  playAlarm();
  standSinceMs = 0;
  changeState(ST_RINGING);
  sendEvent(F("RING"));
}

static void startSnooze() {
  snoozeCount++;
  addFine(SNOOZE_FINE);
  playFine();
  snoozeEndMs = millis() + snoozeMs();
  changeState(ST_SNOOZE);
  sendEvent2(F("SNOOZE"), snoozeCount, data.debt);
}

// 다이얼 값(0~1023) → 링 LED 번호(0~NUM_PIXELS-1)
// 가변저항은 끝까지 돌려도 0이나 1023이 정확히 안 나오는 경우가 많아서
// 양 끝 30만큼은 여유를 두고 나눈다 (그래야 첫 칸/마지막 칸도 닿는다)
static uint8_t potCursor() {
  long v = constrain(readPot(), 30, 990);
  return (v - 30) * NUM_PIXELS / (990 - 30 + 1);
}

// 새 목표 위치 고르기: 지금 다이얼 위치에서 최소 4칸 떨어진 곳 (바로 맞히지 못하게)
// 다이얼은 한 바퀴 돌지 않으니(끝에서 끝) 거리도 직선 거리로 잰다.
// 맨 처음/맨 끝 칸은 목표로 안 고른다 (손으로 맞추기 가장 어려운 칸)
static void newMissionTarget() {
  uint8_t cursor = potCursor();
  uint8_t t;
  do {
    t = random(1, NUM_PIXELS - 1);
  } while (abs((int)t - (int)cursor) < 4);
  missionTarget = t;
}

static void startMission() {
  stopSound();
  missionRound = 0;
  newMissionTarget();
  missionInputMs = millis();
  leaveSinceMs = 0;
  changeState(ST_MISSION);
  sendEvent(F("MISSION"));
}

static void wakeUp() {
  playWake();
  unsigned long wakeSec = (millis() - alarmStartMs) / 1000;
  sendEvent2(F("WAKE"), snoozeCount, wakeSec);   // 스누즈 횟수, 알람 후 몇 초 만에 기상
  testMode = false;
  changeState(ST_WOKE);
  // 스탠드는 켜둔다. 다시 누우면 안 되니까! (버튼으로 끌 수 있음)
}

// 알람이 울린 뒤 10분 안에 못 끄면 늦잠 벌금 (RINGING, SNOOZE, MISSION 공통)
static void checkLate() {
  if (!lateFined && millis() - alarmStartMs > lateMs()) {
    lateFined = true;
    addFine(LATE_FINE);
    sendEventNum(F("LATE"), data.debt);
  }
}

// ============================================================
//  PC 명령 처리
// ============================================================
static void handleCommand(const Command& cmd) {
  switch (cmd.type) {
    case CMD_PING:
      Serial.println(F("<PONG>"));
      break;

    case CMD_STATUS:
      reportStatus();
      break;

    case CMD_TIME:
      clockSec = cmd.arg;
      sendOkNum(F("TIME"), clockSec);
      break;

    case CMD_ALARM:
      data.alarmMin = cmd.arg;
      saveData(data);
      sendOkNum(F("ALARM"), data.alarmMin);
      break;

    case CMD_ALARMOFF:
      data.alarmMin = -1;
      saveData(data);
      sendOk(F("ALARMOFF"));
      break;

    case CMD_GOAL:
      data.goal = cmd.arg;
      saveData(data);
      updateDoor();
      updateGauge();
      sendOkNum(F("GOAL"), data.goal);
      break;

    case CMD_TEST:
      if (state != ST_IDLE) { sendErr(F("BUSY")); break; }
      testMode = true;
      sendOk(F("TEST"));
      startSunrise();
      break;

    case CMD_COIN:
      sendOk(F("COIN"));
      handleCoin();
      break;

    case CMD_OPEN:                       // 비상 출금: [잠그기]를 누를 때까지 열어둠
      emergencyOpen = true;
      updateDoor();
      sendOk(F("OPEN"));
      break;

    case CMD_LOCK:                       // 문을 닫은 뒤 다시 잠그기
      emergencyOpen = false;
      updateDoor();
      if (doorLocked) sendOk(F("LOCK"));
      else            sendErr(F("GOAL_REACHED"));   // 목표를 채운 상태라 열어둠
      break;

    case CMD_RESET:
      data.saved = 0;
      emergencyOpen = false;             // 돈을 꺼내고 문을 닫았으면 다시 잠금
      saveData(data);
      updateDoor();
      updateGauge();                     // 바늘 0으로
      sendOk(F("RESET"));
      break;

    case CMD_CAL:
      if (state != ST_IDLE) { sendErr(F("BUSY")); break; }
      calibrateCoinSensor();
      sendOkNum(F("CAL"), getCoinBaseline());
      break;

    case CMD_GAUGE:                      // 시험용: 게이지 바늘을 원하는 위치로 (다음 동전 때 원래대로)
      gaugeSetPercent(cmd.arg);
      sendOkNum(F("GAUGE"), cmd.arg);
      break;

    case CMD_LAMP:
      setLamp(cmd.arg == 1);
      sendOkNum(F("LAMP"), cmd.arg);
      break;

    default:   // CMD_NONE, CMD_INVALID (ERR은 protocol.cpp에서 이미 보냄)
      break;
  }
}

// ============================================================
//  setup
// ============================================================
void setup() {
  protocolInit();
  actuatorsInit();
  timerServoInit();      // Timer1 시작 → 서보(게이지) PWM 출력 + 1초 인터럽트
  latchInit();           // 걸쇠 모터 (TB6612)
  buttonsInit();
  sensorsInit();         // 동전 감지 센서 기준값 측정
  randomSeed(analogRead(A5));   // 연결 안 된 핀의 잡음으로 난수 씨앗 만들기

  loadData(data);        // EEPROM에서 저축 기록 불러오기
  long pct = data.saved * 100 / data.goal;
  gaugeInit(pct > 100 ? 100 : pct);   // 게이지 바늘을 저축 위치로
  // 켤 때: 목표를 채운 상태면 열고, 아니면 잠근다.
  // (걸쇠는 EEPROM에 위치를 기억해서, 이미 그 위치면 모터를 돌리지 않는다)
  if (data.saved >= data.goal) { latchBoot(false); setLockLed(false); doorLocked = false; }
  else                         { latchBoot(true);  setLockLed(true);  doorLocked = true; }
  changeState(ST_IDLE);
  // 켜진 직후에는 링이 켜지고 게이지가 움직이며 상자 안 밝기·전압이 흔들린다.
  // → 3초 동안 동전 감지를 쉬고, 그 뒤 밝기를 기준값으로 다시 잡는다.
  coinPause(3000);
}

// ============================================================
//  loop
// ============================================================
void loop() {
  unsigned long now = millis();

  // ---------- 1. 입력 ----------
  Command cmd = protocolPoll();
  if (cmd.type != CMD_NONE) handleCommand(cmd);

  // 동전은 언제든 들어올 수 있으니 매 loop마다 확인 (빠르게 지나가니까!)
  // 동전 감지는 대기(IDLE) 상태에서만 한다.
  // 알람·해돋이·미션 중에는 링이 밝게 번쩍여서 그 불빛이 상자 안 조도센서까지 들어와
  // 가짜 동전으로 잘못 셀 수 있기 때문. (벌금은 알람이 끝난 뒤 동전으로 갚으면 된다)
  // 문이 열려 있는 동안(목표 달성·비상 출금)은 돈을 꺼내는 중이라 동전을 세지 않는다.
  if (state == ST_IDLE && doorLocked) {
    if (checkCoin()) handleCoin();
  }

  // 초음파는 알람 중일 때만 잰다 (재는 동안 최대 25ms 멈추기 때문에 평소엔 생략)
  bool needDistance = (state == ST_RINGING || state == ST_MISSION);
  if (needDistance && now - lastDistMs >= DIST_UPDATE_MS) {
    lastDistMs = now;
    distanceCm = readDistanceCm();
  } else if (!needDistance) {
    distanceCm = -1;
  }

  // 온습도 (5초마다) → 웹에서 밤사이 수면 환경 그래프로 기록
  if (now - lastDhtMs >= DHT_UPDATE_MS) {
    lastDhtMs = now;
    updateDht();
  }

  // ---------- 2. 1초 타이머 (Timer1 ISR이 세어 둔 초) ----------
  uint8_t secs = takeElapsedSeconds();
  for (uint8_t i = 0; i < secs; i++) {
    if (clockSec < 0) continue;              // 시각을 모르면 시계를 못 돌림
    clockSec = (clockSec + 1) % 86400;       // 자정이 지나면 0으로

    if (state == ST_IDLE && data.alarmMin >= 0) {
      long alarmSec   = (long)data.alarmMin * 60;
      long sunriseSec = (alarmSec - SUNRISE_SEC + 86400) % 86400;
      if (clockSec == sunriseSec)      startSunrise();       // 알람 10분 전
      else if (clockSec == alarmSec)   startRinging(false);  // (일출을 놓쳤을 때)
    }
  }
  if (secs > 0) reportStatus();              // 1초마다 PC에 상태 전송

  // ---------- 3. 버튼 ----------
  bool alarmBtn  = takeAlarmPressed();
  bool snoozeBtn = takeSnoozePressed();

  // ---------- 4. 상태별 동작 ----------
  switch (state) {
    case ST_IDLE:
      if (alarmBtn) {                        // 평소엔 스탠드 켜고 끄기 버튼
        setLamp(!isLampOn());
        playBeep();
        sendEventNum(F("LAMP"), isLampOn() ? 1 : 0);
      }
      break;

    case ST_SUNRISE:
      if (now - stateStartMs >= sunriseMs()) startRinging(false);
      break;

    case ST_RINGING:
      checkLate();
      if (!isSoundPlaying()) playAlarm();    // 알람 멜로디 반복

      if (snoozeBtn) { startSnooze(); break; }

      // 저금통 앞에 5초 연속 서 있으면 미션 시작
      // 초음파는 가끔 한두 번씩 엉뚱한 값(측정 실패)이 나온다.
      // 한 번 튄 값 때문에 5초를 처음부터 다시 세면 미션 시작이 너무 어려우므로,
      // 1초 넘게 계속 "안 서 있음"일 때만 처음부터 다시 센다.
      if (isStanding()) {
        lastStandSeenMs = now;
        if (standSinceMs == 0) standSinceMs = now;
        if (now - standSinceMs >= STAND_CONFIRM_MS) { startMission(); break; }
      } else if (standSinceMs != 0 && now - lastStandSeenMs > STAND_GRACE_MS) {
        standSinceMs = 0;
      }

      if (alarmBtn) {                        // 침대에서 손만 뻗어 누르면 거절
        playFail();
        sendEvent(F("NEED_STAND"));
      }
      break;

    case ST_SNOOZE:
      checkLate();
      if (now >= snoozeEndMs) startRinging(true);   // 5분 끝 → 다시 울림
      break;

    case ST_MISSION: {
      checkLate();
      if (snoozeBtn) { startSnooze(); break; }

      // 미션 중에 자리를 5초 이상 뜨면 다시 알람
      if (!isStanding()) {
        if (leaveSinceMs == 0) leaveSinceMs = now;
        if (now - leaveSinceMs >= LEAVE_CONFIRM_MS) {
          sendEvent(F("LEFT"));
          startRinging(true);
          break;
        }
      } else {
        leaveSinceMs = 0;
      }

      // 1분 동안 아무것도 안 하면(다시 잠들면) 다시 알람
      if (now - missionInputMs >= MISSION_TIMEOUT_MS) {
        sendEvent(F("TIMEOUT"));
        startRinging(true);
        break;
      }

      if (alarmBtn) {
        missionInputMs = now;
        uint8_t cursor = potCursor();
        if (cursor == missionTarget) {       // 정답
          missionRound++;
          sendEventNum(F("MISSION_OK"), missionRound);
          if (missionRound >= MISSION_ROUNDS) { wakeUp(); break; }
          playOk();
          newMissionTarget();
        } else {                             // 오답 → 처음부터
          missionRound = 0;
          playFail();
          sendEvent(F("MISSION_FAIL"));
          newMissionTarget();
        }
      }
      break;
    }

    case ST_WOKE:
      if (now - stateStartMs >= 5000) changeState(ST_IDLE);   // 5초 축하 후 평상시로
      break;
  }

  // ---------- 5. 출력 갱신 ----------
  buzzerUpdate();

  bool holdForLatch = (long)(now - gaugeHoldUntil) < 0;   // 목표 달성 직후 걸쇠가 도는 중
  if (!holdForLatch) gaugeUpdate();
  if (!holdForLatch && goalCelebrate) {
    goalCelebrate = false;
    playGoal();                          // 목표 달성 팡파레!
    // 링이 한꺼번에 금색으로 밝아지고 게이지가 움직이면 그 불빛·전압 변화가
    // 조도센서에 들어가 동전 하나가 더 들어간 것처럼 보인다 → 2.5초 동안 동전 감지 쉬기
    coinPause(2500);
  }
  latchUpdate();                         // 걸쇠 모터 시간 지나면 멈춤

  // 소리가 나는 동안은 링을 천천히(0.25초마다) 갱신해서 부저 소리가 끊기지 않게 한다
  unsigned long ringInterval = isSoundPlaying() ? 250 : RING_UPDATE_MS;
  if (!holdForLatch && now - lastRingMs >= ringInterval) {
    lastRingMs = now;
    switch (state) {
      case ST_IDLE: {
        uint8_t brightness = 80 + (long)(readPot() >> 4) * 175 / 63;  // 다이얼 = 무드등 밝기 (최소 80: 너무 어두워 꺼진 것처럼 보이지 않게)
        ringIdle(data.saved, data.goal, data.debt, brightness);
        break;
      }
      case ST_SUNRISE:
        ringSunrise((float)(now - stateStartMs) / sunriseMs());
        break;
      case ST_RINGING:
        if (standSinceMs != 0) ringStanding((float)(now - standSinceMs) / STAND_CONFIRM_MS);
        else                   ringAlarm(now);
        break;
      case ST_SNOOZE:
        ringSunrise(0.3);                    // 은은한 주황 (아직 끝난 거 아님)
        break;
      case ST_MISSION: {
        uint8_t cursor = potCursor();
        ringMission(missionTarget, cursor);
        break;
      }
      case ST_WOKE:
        ringCelebrate(now);
        break;
    }
  }
}