/**
 * fsr.h - FSR 압력 센서 3개를 ADC로 읽는 모듈
 * 담당: B (저항값, 하중 측정표는 A가 제공)
 */
#ifndef FSR_H
#define FSR_H

#include <stdint.h>

/* 센서 3개를 한 번에 읽은 값. ADC 원시값 0~4095 (클수록 세게 누름) */
typedef struct {
    uint16_t heel;    /* 뒤꿈치 */
    uint16_t inner;   /* 엄지 쪽 앞꿈치 (제1중족골두) */
    uint16_t outer;   /* 새끼 쪽 앞꿈치 (제5중족골두) */
} fsr_sample_t;

void fsr_init(void);   /* ADC, DMA, 핀 초기화 */

/* 가장 최근 값을 *out에 복사. 영점 보정값은 이미 빼진 상태로 줌 */
void fsr_read(fsr_sample_t *out);

/* 지금 값을 "0"으로 기억함. 깔창에 아무 힘도 안 줄 때 호출 */
void fsr_calibrate_zero(void);

#endif /* FSR_H */
