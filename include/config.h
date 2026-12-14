// ============================================================
//  config.h - 핀 번호와 설정값을 한곳에 모아둔 파일
//  부품 위치를 바꾸거나 값을 조절할 때는 이 파일만 고치면 된다.
// ============================================================
#pragma once
#include <Arduino.h>

// ---------------- 핀 배치 ----------------
// 입력
const uint8_t PIN_BTN_ALARM  = 2;   // 알람 끄기 버튼 (INT0 외부 인터럽트)
const uint8_t PIN_BTN_SNOOZE = 3;   // 스누즈 버튼    (INT1 외부 인터럽트)
const uint8_t PIN_US_TRIG    = 7;   // 초음파 Trig
const uint8_t PIN_US_ECHO    = 8;   // 초음파 Echo
const uint8_t PIN_POT        = A0;  // 가변저항 (밝기 다이얼 / 미션 다이얼, ADC)
const uint8_t PIN_LDR        = A1;  // 조도센서 (동전 감지, ADC)
const uint8_t PIN_DHT        = A2;  // DHT22 온습도 (A2를 디지털 핀으로 사용)

// 출력
const uint8_t PIN_MOTOR_PWM  = 5;   // TB6612 PWMA (걸쇠 모터 속도, PWM)
const uint8_t PIN_NEOPIXEL   = 6;   // NeoPixel 링 데이터
const uint8_t PIN_SERVO      = 9;   // 서보 = 저축 게이지 바늘 (Timer1 OC1A 핀이라 9번 고정)
const uint8_t PIN_BUZZER     = 10;  // 수동 부저 (tone 함수 사용)
const uint8_t PIN_MOTOR_IN1  = 11;  // TB6612 AIN1 (모터 방향)
const uint8_t PIN_MOTOR_IN2  = 12;  // TB6612 AIN2 (모터 방향)
const uint8_t PIN_LED_LOCK   = 13;  // 잠금 표시 LED
const uint8_t PIN_RELAY      = A3;  // 릴레이 (기상 스탠드)
const uint8_t PIN_LED_COIN   = A4;  // 동전 감지용 LED (조도센서 맞은편)
// ※ TB6612의 STBY 핀은 5V(VCC)에 바로 연결해서 항상 켜둔다.

// ---------------- NeoPixel ----------------
const uint8_t NUM_PIXELS     = 16;    // 링 LED 개수 (키트에 맞게 수정!)
const uint8_t MAX_BRIGHTNESS = 150;   // 최대 밝기 0~255 (너무 밝으면 전류가 많이 듦)

// ---------------- 저축 게이지 (서보 바늘) ----------------
// 저축 0% → GAUGE_ZERO_ANGLE, 목표 100% → GAUGE_FULL_ANGLE
// 바늘이 반대로 움직이면 두 값을 서로 바꾸면 된다.
const uint8_t       GAUGE_ZERO_ANGLE = 180;
const uint8_t       GAUGE_FULL_ANGLE = 0;
const unsigned long GAUGE_STEP_MS    = 12;    // 1도 움직이는 간격 (바늘이 스르륵 움직이게)

// ---------------- 출금 문 걸쇠 (DC 기어드모터) ----------------
// 모터 축에 붙인 막대(걸쇠 팔)를 정해진 시간만큼 돌려 잠그고 연다.
// 팔은 멈춤 블록에 닿아서 멈추므로 정확한 위치를 몰라도 된다.
// 잠그는 방향이 반대면 TB6612의 AO1, AO2 선을 바꿔 꽂는다.
// ※ 잠긴 상태에서는 문을 닫을 수 없다 (고리가 팔에 걸림). 그래서 문은 열어둔 채로 두고,
//   문을 닫은 다음 웹 [잠그기]나 [저축 0원으로]를 눌러 잠근다.
const uint8_t       LATCH_SPEED   = 200;     // 0~255, PWM 듀티
const unsigned long LATCH_LOCK_MS = 750;     // 잠글 때 모터를 돌리는 시간 (ms)
const unsigned long LATCH_OPEN_MS = 750;     // 열 때 모터를 돌리는 시간 (ms)
// 멈출 때 브레이크를 걸어서 관성으로 더 돌지 않으므로, 예전(600)보다 조금 길게.
// 반복할수록 팔이 한쪽으로 밀리면: 더 많이 가는 쪽 시간을 20~50ms씩 줄인다.

// ---------------- 알람 ----------------
const long SUNRISE_SEC      = 600;    // 알람 10분 전부터 일출 조명
const long SNOOZE_SEC       = 300;    // 스누즈 5분
const long LATE_LIMIT_SEC   = 600;    // 알람 후 10분 안에 못 끄면 늦잠 벌금
const long TEST_SUNRISE_SEC = 15;     // 테스트(시연) 모드: 일출 15초
const long TEST_SNOOZE_SEC  = 20;     // 테스트(시연) 모드: 스누즈 20초
const long TEST_LATE_SEC    = 60;     // 테스트(시연) 모드: 늦잠 기준 1분

// ---------------- 벌금, 저축 ----------------
const long COIN_VALUE   = 500;     // 500원 동전 전용
const long SNOOZE_FINE  = 500;     // 스누즈 벌금
const long LATE_FINE    = 1000;    // 늦잠 벌금
const long DEFAULT_GOAL = 10000;   // 처음 목표 금액
const long MAX_GOAL     = 1000000;

// ---------------- 기상 확인 (초음파) ----------------
const int           STAND_MIN_CM     = 20;    // 이 거리 사이에 있어야 "서 있음"
const int           STAND_MAX_CM     = 80;
const unsigned long STAND_CONFIRM_MS = 8000;  // 5초 동안 계속 서 있어야 인정
const unsigned long LEAVE_CONFIRM_MS = 5000;  // 미션 중 5초 이상 자리를 뜨면 다시 알람

// ---------------- 다이얼 미션 ----------------
const uint8_t       MISSION_ROUNDS     = 3;       // 3번 연속 맞혀야 성공
const unsigned long MISSION_TIMEOUT_MS = 60000;   // 1분 동안 아무것도 안 하면 다시 알람

// ---------------- 동전 감지 (LED + 조도센서) ----------------
// 평소 밝기(기준값)의 몇 % 아래로 떨어지면 동전이 빛을 가렸다고 본다.
const uint8_t       COIN_BLOCK_PERCENT   = 75;   // 기준의 80% 미만 → 가려짐 (조도센서가 느려서 넉넉하게)
const uint8_t       COIN_CLEAR_PERCENT   = 90;   // 기준의 90% 초과 → 다시 밝아짐
const unsigned long COIN_MIN_BLOCK_MS    = 20;    // 이보다 짧게 가려진 건 노이즈
const unsigned long COIN_MAX_BLOCK_MS    = 2000; // 이보다 오래 가려지면 동전이 아니라 막힘

// ---------------- 릴레이 ----------------
// 릴레이 모듈에 따라 LOW일 때 켜지는 것도 있다. 반대로 동작하면 false로 바꾼다.
const bool RELAY_ACTIVE_HIGH = true;

// ---------------- 주기 ----------------
const unsigned long RING_UPDATE_MS = 40;     // NeoPixel 갱신 주기
const unsigned long DIST_UPDATE_MS = 200;    // 초음파 측정 주기 (알람 중에만)
const unsigned long DHT_UPDATE_MS  = 5000;   // 온습도 측정 주기
