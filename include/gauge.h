// ============================================================
//  gauge.h - 저축 게이지 바늘 (서보)
// ============================================================
#pragma once
#include <Arduino.h>

void gaugeInit(int pct);          // 처음 위치로 바로 이동
void gaugeSetPercent(int pct);    // 목표 높이 (0~100%) - 바늘이 천천히 따라감
void gaugeUpdate();               // 매 loop마다 호출
