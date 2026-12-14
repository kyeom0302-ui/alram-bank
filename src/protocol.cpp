// ============================================================
//  protocol.cpp - 시리얼 수신 패킷 해석 + 송신 함수
//
//  수신 방법:
//   1) '<' 를 받으면 패킷 시작 → 버퍼를 비우고 모으기 시작
//   2) '>' 를 받으면 패킷 끝 → 모은 문자열을 해석
//   3) 패킷 밖의 문자(줄바꿈 등)는 무시
//   4) 너무 길면 ERR,TOO_LONG 보내고 버림
//  → 중간에 글자가 깨지거나 잘려도 다음 '<'부터 다시 정상 수신된다.
// ============================================================
#include "protocol.h"
#include "config.h"

const uint8_t MAX_PACKET = 24;          // '<' '>' 제외한 최대 길이
static char    buf[MAX_PACKET + 1];     // +1은 문자열 끝 '\0' 자리
static uint8_t len = 0;
static bool    receiving = false;

void protocolInit() {
  Serial.begin(9600);                   // 기본값이 8N1
  Serial.println(F("<HELLO,GODSAENG,1.0>"));
}

// 문자열이 전부 숫자인지 확인 (빈 문자열이면 false)
static bool isNumber(const char* s) {
  if (*s == '\0') return false;
  while (*s) {
    if (*s < '0' || *s > '9') return false;
    s++;
  }
  return true;
}

// ---- 명령 표 ----
// 이름, 종류, 숫자 인자가 필요한지, 허용 범위
struct CommandSpec {
  const char* name;
  CommandType type;
  bool needsArg;
  long minVal;
  long maxVal;
};

static const CommandSpec SPECS[] = {
  { "PING",     CMD_PING,     false, 0, 0 },
  { "STATUS",   CMD_STATUS,   false, 0, 0 },
  { "TIME",     CMD_TIME,     true,  0, 86399 },
  { "ALARM",    CMD_ALARM,    true,  0, 1439 },
  { "ALARMOFF", CMD_ALARMOFF, false, 0, 0 },
  { "GOAL",     CMD_GOAL,     true,  COIN_VALUE, MAX_GOAL },
  { "TEST",     CMD_TEST,     false, 0, 0 },
  { "COIN",     CMD_COIN,     false, 0, 0 },
  { "OPEN",     CMD_OPEN,     false, 0, 0 },
  { "LOCK",     CMD_LOCK,     false, 0, 0 },
  { "RESET",    CMD_RESET,    false, 0, 0 },
  { "CAL",      CMD_CAL,      false, 0, 0 },
  { "LAMP",     CMD_LAMP,     true,  0, 1 },
  { "GAUGE",    CMD_GAUGE,    true,  0, 100 },
};
const uint8_t NUM_SPECS = sizeof(SPECS) / sizeof(SPECS[0]);

// 완성된 패킷 문자열(buf)을 Command로 바꾼다.
static Command parsePacket() {
  Command cmd = { CMD_INVALID, 0 };

  // ',' 를 찾아서 명령 이름과 인자로 나눈다.  "ALARM,420" → "ALARM" / "420"
  char* comma = strchr(buf, ',');
  char* argStr = nullptr;
  if (comma != nullptr) {
    *comma = '\0';                      // 콤마 자리를 문자열 끝으로 바꿔서 둘로 자름
    argStr = comma + 1;
  }

  // 표에서 명령 이름 찾기
  for (uint8_t i = 0; i < NUM_SPECS; i++) {
    if (strcmp(buf, SPECS[i].name) != 0) continue;

    const CommandSpec& spec = SPECS[i];
    if (!spec.needsArg) {
      if (argStr != nullptr) { sendErr(F("BAD_ARG")); return cmd; }   // 필요 없는 인자가 붙음
      cmd.type = spec.type;
      return cmd;
    }

    // 숫자 인자가 필요한 명령
    if (argStr == nullptr || !isNumber(argStr) || strlen(argStr) > 7) {
      sendErr(F("BAD_ARG"));
      return cmd;
    }
    long value = atol(argStr);
    if (value < spec.minVal || value > spec.maxVal) {
      sendErr(F("OUT_OF_RANGE"));
      return cmd;
    }
    if (spec.type == CMD_GOAL && value % COIN_VALUE != 0) {   // 목표는 500원 단위만
      sendErr(F("OUT_OF_RANGE"));
      return cmd;
    }
    cmd.type = spec.type;
    cmd.arg = value;
    return cmd;
  }

  sendErr(F("UNKNOWN_CMD"));            // 표에 없는 명령
  return cmd;
}

Command protocolPoll() {
  // 도착해 있는 글자를 하나씩 처리. 패킷이 완성되면 바로 돌려준다.
  while (Serial.available() > 0) {
    char c = Serial.read();

    if (c == '<') {                     // 새 패킷 시작 (이전에 덜 받은 건 버림)
      receiving = true;
      len = 0;
    } else if (c == '>') {
      if (receiving) {
        receiving = false;
        buf[len] = '\0';
        if (len == 0) {                 // "<>" 처럼 빈 패킷
          sendErr(F("UNKNOWN_CMD"));
          return { CMD_INVALID, 0 };
        }
        return parsePacket();
      }
    } else if (receiving) {
      if (len < MAX_PACKET) {
        buf[len++] = c;
      } else {                          // 너무 긴 패킷
        receiving = false;
        sendErr(F("TOO_LONG"));
        return { CMD_INVALID, 0 };
      }
    }
    // 패킷 밖의 글자('\r', '\n' 등)는 무시
  }
  return { CMD_NONE, 0 };
}

// ---------------- 송신 ----------------
// F("...") 는 문자열을 RAM 대신 플래시 메모리에 두는 매크로 (UNO는 RAM이 2KB뿐!)
void sendOk(const __FlashStringHelper* what) {
  Serial.print(F("<OK,")); Serial.print(what); Serial.println('>');
}

void sendOkNum(const __FlashStringHelper* what, long value) {
  Serial.print(F("<OK,")); Serial.print(what); Serial.print(',');
  Serial.print(value); Serial.println('>');
}

void sendErr(const __FlashStringHelper* code) {
  Serial.print(F("<ERR,")); Serial.print(code); Serial.println('>');
}

void sendEvent(const __FlashStringHelper* name) {
  Serial.print(F("<EV,")); Serial.print(name); Serial.println('>');
}

void sendEventNum(const __FlashStringHelper* name, long value) {
  Serial.print(F("<EV,")); Serial.print(name); Serial.print(',');
  Serial.print(value); Serial.println('>');
}

void sendEvent2(const __FlashStringHelper* name, long a, long b) {
  Serial.print(F("<EV,")); Serial.print(name); Serial.print(',');
  Serial.print(a); Serial.print(','); Serial.print(b); Serial.println('>');
}

// 소수 한 자리로 출력, 측정 실패(NAN)면 "NA"
static void printFloatOrNA(float v) {
  if (isnan(v)) Serial.print(F("NA"));
  else          Serial.print(v, 1);
}

// <ST,상태,시각초,알람분,저축,목표,벌금,거리,온도,습도,잠금,스탠드>
void sendStatus(const __FlashStringHelper* state, long clockSec, int alarmMin,
                long saved, long goal, long debt, int distance,
                float temp, float hum, bool locked, bool lamp) {
  Serial.print(F("<ST,"));
  Serial.print(state);       Serial.print(',');
  Serial.print(clockSec);    Serial.print(',');
  Serial.print(alarmMin);    Serial.print(',');
  Serial.print(saved);       Serial.print(',');
  Serial.print(goal);        Serial.print(',');
  Serial.print(debt);        Serial.print(',');
  Serial.print(distance);    Serial.print(',');
  printFloatOrNA(temp);      Serial.print(',');
  printFloatOrNA(hum);       Serial.print(',');
  Serial.print(locked ? 1 : 0); Serial.print(',');
  Serial.print(lamp ? 1 : 0);   Serial.println('>');
}
