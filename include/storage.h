// ============================================================
//  storage.h - EEPROM 저장 (전원이 꺼져도 저축 금액이 남아 있도록)
// ============================================================
#pragma once
#include <Arduino.h>

struct BankData {
  uint16_t magic;      // 처음 쓰는 EEPROM인지 확인하는 표시
  long     saved;      // 모은 돈 (원)
  long     goal;       // 목표 금액 (원)
  long     debt;       // 아직 안 낸 벌금 (원)
  int      alarmMin;   // 알람 시각 (자정부터 몇 분째인지, -1 = 꺼짐)
};

void loadData(BankData& d);         // EEPROM에서 읽기 (처음이면 기본값)
void saveData(const BankData& d);   // EEPROM에 쓰기
