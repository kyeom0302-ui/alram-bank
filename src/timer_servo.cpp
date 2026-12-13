// ============================================================
//  timer_servo.cpp - Timer1 설정 (타이머 + PWM + 타이머 인터럽트)
//
//  서보는 20ms(50Hz)마다 0.5~2.4ms 길이의 펄스를 받아서 각도를 정한다.
//  Timer1을 "Fast PWM, TOP = ICR1" 모드로 설정하면
//  9번 핀(OC1A)에서 하드웨어가 알아서 이 펄스를 계속 만들어 준다.
//
//  그리고 Timer1이 TOP까지 세고 0으로 돌아갈 때(=20ms마다)
//  오버플로 인터럽트가 걸리게 해서, 50번 세면 1초가 지난 것으로 본다.
//  → 타이머 하나로 서보 PWM과 시계(1초 카운트)를 동시에 해결!
// ============================================================
#include "timer_servo.h"
#include "config.h"

// ISR과 loop()가 같이 쓰는 변수는 volatile을 붙여야 한다.
// (컴파일러가 값을 레지스터에 캐시해버리지 않도록)
static volatile uint8_t tickCount      = 0;  // 20ms 틱 개수 (0~49)
static volatile uint8_t pendingSeconds = 0;  // loop()가 아직 처리하지 않은 초

// Timer1 오버플로 인터럽트: 20ms마다 실행된다.
// ISR은 최대한 짧게! 숫자만 세고 바로 끝낸다.
ISR(TIMER1_OVF_vect) {
  tickCount++;
  if (tickCount >= 50) {        // 20ms × 50 = 1000ms = 1초
    tickCount = 0;
    if (pendingSeconds < 255) pendingSeconds++;
  }
}

void timerServoInit() {
  pinMode(PIN_SERVO, OUTPUT);

  noInterrupts();               // 설정하는 동안 인터럽트 잠시 끄기
  TCCR1A = 0;
  TCCR1B = 0;

  // COM1A1 = 1 : OC1A(9번 핀) 비반전 PWM 출력
  // WGM13:10 = 1110 : Fast PWM, TOP = ICR1 (모드 14)
  // CS11 = 1 : 분주비 8  → 16MHz / 8 = 2MHz → 1틱 = 0.5us
  TCCR1A = (1 << COM1A1) | (1 << WGM11);
  TCCR1B = (1 << WGM13) | (1 << WGM12) | (1 << CS11);

  ICR1  = 39999;                // 40000틱 × 0.5us = 20ms → 50Hz
  OCR1A = 3000;                 // 3000틱 × 0.5us = 1.5ms → 가운데(90도) 근처

  TIMSK1 = (1 << TOIE1);        // Timer1 오버플로 인터럽트 켜기
  interrupts();
}

void servoWrite(uint8_t angle) {
  if (angle > 180) angle = 180;
  // SG90: 0도 ≈ 0.5ms, 180도 ≈ 2.4ms
  uint16_t pulseUs = map(angle, 0, 180, 500, 2400);

  // OCR1A는 16비트라서 쓰는 도중에 인터럽트가 끼어들지 않게 막는다.
  noInterrupts();
  OCR1A = pulseUs * 2;          // 1틱 = 0.5us 이므로 us × 2 = 틱 수
  interrupts();
}

uint8_t takeElapsedSeconds() {
  noInterrupts();
  uint8_t s = pendingSeconds;
  pendingSeconds = 0;
  interrupts();
  return s;
}
