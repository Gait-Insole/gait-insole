/**
 * vib.h - 진동 모터를 PWM으로 제어하는 모듈
 * 담당: B
 */
#ifndef VIB_H
#define VIB_H

#include <stdint.h>

void vib_init(void);   /* PWM 타이머, 핀 초기화 */

/* 진동 시작. 세기 duty_pct(0~100%), duration_ms가 지나면 자동으로 멈춤 */
void vib_pulse(uint8_t duty_pct, uint16_t duration_ms);

void vib_stop(void);   /* 즉시 멈춤 */

/* 20ms마다 호출됨(app.c). 남은 시간을 줄이다가 0이 되면 멈춤 */
void vib_update(void);

#endif /* VIB_H */
