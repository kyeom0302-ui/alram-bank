// ============================================================
//  storage.cpp - EEPROM 읽기/쓰기
//
//  UNO에는 전원이 꺼져도 지워지지 않는 EEPROM(1KB)이 있다.
//  저축 금액, 목표, 벌금, 알람 시각을 여기에 저장해서
//  USB를 뽑았다 꽂아도 모은 돈 기록이 사라지지 않게 한다.
// ============================================================
#include "storage.h"
#include "config.h"
#include <EEPROM.h>

const uint16_t MAGIC = 0xB4A2;   // 아무 숫자. 이 값이 있으면 "우리가 저장한 데이터"
const int      ADDR  = 0;        // EEPROM 0번 주소부터 저장

void loadData(BankData& d) {
  EEPROM.get(ADDR, d);           // 구조체 크기만큼 한 번에 읽기
  if (d.magic != MAGIC) {        // 처음 쓰는 보드 → 기본값으로 초기화
    d.magic    = MAGIC;
    d.saved    = 0;
    d.goal     = DEFAULT_GOAL;
    d.debt     = 0;
    d.alarmMin = -1;
    saveData(d);
  }
}

void saveData(const BankData& d) {
  // EEPROM.put은 값이 바뀐 바이트만 실제로 써서 EEPROM 수명을 아껴준다.
  EEPROM.put(ADDR, d);
}
