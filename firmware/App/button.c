/**
- button.c - 버튼 입력
- 담당: B
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "button.h"

static volatile uint8_t s_pressed;   /* 인터럽트에서 1로 세팅, button_take_press()에서 0으로 */

void button_init(void)
{
    /* TODO(B): BTN_GPIO_PORT/PIN 입력 모드, SYSCFG로 BTN_EXTI_PORTSRC/PINSRC 연결,
-          BTN_EXTI_LINE 하강 엣지, NVIC에 BTN_IRQn 활성화 (lec5 인터럽트 참고) */
    RCC_AHB1PeriphClockCmd(BTN_GPIO_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);

    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN;
    GPIO_InitStructure.GPIO_Pin = BTN_GPIO_PIN;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(BTN_GPIO_PORT, &GPIO_InitStructure);

    SYSCFG_EXTILineConfig(BTN_EXTI_PORTSRC, BTN_EXTI_PINSRC);

    EXTI_InitTypeDef EXTI_InitStructure;
    EXTI_InitStructure.EXTI_Line = BTN_EXTI_LINE;
    EXTI_InitStructure.EXTI_Mode = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Falling;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);

    NVIC_InitTypeDef NVIC_InitStructure;
    NVIC_InitStructure.NVIC_IRQChannel = BTN_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

uint8_t button_take_press(void)
{
    uint8_t p = s_pressed;
    s_pressed = 0;       /* 한 번 읽으면 지움 (같은 누름을 두 번 처리하지 않도록) */
    return p;
}

/* 버튼 인터럽트. BTN_IRQHandler는 board_config.h에서 EXTI15_10_IRQHandler로 바뀜.
- 인터럽트 안에서는 짧게: 펜딩 비트 지우기 -> s_pressed = 1.
- 버튼이 한 번에 여러 번 눌린 것처럼 튀면(채터링) 시간 간격 체크 추가 => 확인 후 수정 */
void BTN_IRQHandler(void)
{
    /* TODO(B): if (EXTI_GetITStatus(BTN_EXTI_LINE) != RESET) { EXTI_ClearITPendingBit(BTN_EXTI_LINE); ... } */
    if (EXTI_GetITStatus(BTN_EXTI_LINE) != RESET) {
        EXTI_ClearITPendingBit(BTN_EXTI_LINE);
        s_pressed = 1;
    }
}