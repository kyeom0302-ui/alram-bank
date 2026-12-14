// ============================================================
//  protocol.h - PC(웹 페이지)와 주고받는 UART 프로토콜
//
//  통신 설정: 9600 bps, 데이터 8비트, 패리티 없음, 스톱비트 1 (8N1)
//  패킷 구조: '<' + 명령[,숫자] + '>'      예) <ALARM,420>
// ============================================================
#pragma once
#include <Arduino.h>

// PC → UNO 명령 종류
enum CommandType {
  CMD_NONE,       // 아직 완성된 패킷 없음
  CMD_PING,       // <PING>          연결 확인
  CMD_STATUS,     // <STATUS>        상태 즉시 요청
  CMD_TIME,       // <TIME,초>       현재 시각 맞추기 (자정부터 몇 초째, 0~86399)
  CMD_ALARM,      // <ALARM,분>      알람 시각 설정 (자정부터 몇 분째, 0~1439)
  CMD_ALARMOFF,   // <ALARMOFF>      알람 끄기
  CMD_GOAL,       // <GOAL,원>       목표 금액 (500원 단위)
  CMD_TEST,       // <TEST>          시연용: 지금 바로 일출 → 알람 시작
  CMD_COIN,       // <COIN>          동전 수동 추가 (센서가 놓쳤을 때)
  CMD_OPEN,       // <OPEN>          비상 출금 (잠그기 전까지 열어둠)
  CMD_LOCK,       // <LOCK>          문 닫은 뒤 다시 잠그기
  CMD_RESET,      // <RESET>         저축 0원으로 (돈을 꺼낸 뒤)
  CMD_CAL,        // <CAL>           동전 감지 센서 기준 다시 잡기
  CMD_LAMP,       // <LAMP,0 또는 1> 스탠드 끄기/켜기
  CMD_GAUGE,      // <GAUGE,0~100>   게이지 바늘 시험 이동
  CMD_INVALID     // 잘못된 패킷 (이미 ERR 응답을 보냄)
};

struct Command {
  CommandType type;
  long arg;       // 숫자 인자
};

void    protocolInit();
Command protocolPoll();   // 수신 버퍼를 읽어서 완성된 명령이 있으면 돌려줌

// UNO → PC 응답·이벤트
void sendOk(const __FlashStringHelper* what);
void sendOkNum(const __FlashStringHelper* what, long value);
void sendErr(const __FlashStringHelper* code);
void sendEvent(const __FlashStringHelper* name);
void sendEventNum(const __FlashStringHelper* name, long value);
void sendEvent2(const __FlashStringHelper* name, long a, long b);
void sendStatus(const __FlashStringHelper* state, long clockSec, int alarmMin,
                long saved, long goal, long debt, int distance,
                float temp, float hum, bool locked, bool lamp);
