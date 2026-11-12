/**
 * button.c - 버튼 입력
 * 담당: B
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "button.h"

static volatile uint8_t s_pressed;   /* 인터럽트에서 1로 세팅, button_take_press()에서 0으로 */

void button_init(void)
{
    /* TODO(B): BTN_GPIO_PORT/PIN 입력 모드, SYSCFG로 BTN_EXTI_PORTSRC/PINSRC 연결,
     *          BTN_EXTI_LINE 하강 엣지, NVIC에 BTN_IRQn 활성화 (lec5 인터럽트 참고) */
}

uint8_t button_take_press(void)
{
    uint8_t p = s_pressed;
    s_pressed = 0;       /* 한 번 읽으면 지움 (같은 누름을 두 번 처리하지 않도록) */
    return p;
}

/* 버튼 인터럽트. BTN_IRQHandler는 board_config.h에서 EXTI15_10_IRQHandler로 바뀜.
 * 인터럽트 안에서는 짧게: 펜딩 비트 지우기 -> s_pressed = 1.
 * 버튼이 한 번에 여러 번 눌린 것처럼 튀면(채터링) 시간 간격 체크 추가 */
void BTN_IRQHandler(void)
{
    /* TODO(B): if (EXTI_GetITStatus(BTN_EXTI_LINE) != RESET) { EXTI_ClearITPendingBit(BTN_EXTI_LINE); ... } */
    s_pressed = 1;
}
