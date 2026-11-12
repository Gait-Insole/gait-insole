/**
 * button.h - 영점 보정 / 측정 시작·정지 버튼 (외부 인터럽트 EXTI)
 * 담당: B
 */
#ifndef BUTTON_H
#define BUTTON_H

#include <stdint.h>

void button_init(void);   /* 버튼 핀, EXTI, NVIC 초기화 */

/* 버튼이 눌렸으면 1을 한 번만 돌려줌 (읽으면 다시 0이 됨). 안 눌렸으면 0 */
uint8_t button_take_press(void);

#endif /* BUTTON_H */
