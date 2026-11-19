/**
- vib.c - 진동 모터 제어
- 담당: B
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "vib.h"

static uint16_t s_remaining_ms;   /* 진동이 남은 시간(ms). 0이면 꺼진 상태 */

void vib_init(void)
{
    /* TODO(B): VIB_GPIO_PIN을 AF 모드(VIB_GPIO_AF)로 + VIB_TIM 채널 1 PWM 설정 (lec7 PWM 실습 코드 참고) */
    RCC_AHB1PeriphClockCmd(VIB_GPIO_CLK, ENABLE);
    RCC_APB1PeriphClockCmd(VIB_TIM_CLK, ENABLE);

    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Pin = VIB_GPIO_PIN;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(VIB_GPIO_PORT, &GPIO_InitStructure);

    GPIO_PinAFConfig(VIB_GPIO_PORT, VIB_GPIO_PINSRC, VIB_GPIO_AF);

    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    TIM_TimeBaseStructure.TIM_Prescaler = VIB_PWM_Prescaler - 1;       /* 약 1MHz 카운트 기준 (실습 교안 값에 맞게 조정) */
    TIM_TimeBaseStructure.TIM_Period = VIB_PWM_PERIOD - 1;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(VIB_TIM, &TIM_TimeBaseStructure);

    TIM_OCInitTypeDef TIM_OCInitStructure;
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse = 0;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OC1Init(VIB_TIM, &TIM_OCInitStructure);

    TIM_OC1PreloadConfig(VIB_TIM, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(VIB_TIM, ENABLE);
    TIM_Cmd(VIB_TIM, ENABLE);
}

void vib_pulse(uint8_t duty_pct, uint16_t duration_ms)
{
    /* TODO(B): duty_pct(0~100%)를 CCR 값으로 바꿔서 설정
    if (duty_pct > 100) {
        duty_pct = 100;
    }
    uint16_t ccr = (uint16_t)(((uint32_t)duty_pct * VIB_PWM_PERIOD) / 100U);
    TIM_SetCompare1(VIB_TIM, ccr);
    s_remaining_ms = duration_ms;*/
}

void vib_stop(void)
{
    /* TODO(B): CCR = 0 으로 출력 끄기
    TIM_SetCompare1(VIB_TIM, 0);
    s_remaining_ms = 0;*/
}

void vib_update(void)
{
    if (s_remaining_ms == 0) {
        return;                              /* 이미 꺼져 있음 */
    }
    if (s_remaining_ms <= SAMPLE_PERIOD_MS) {
        vib_stop();                          /* 시간 다 됨 -> 멈춤 */
    } else {
        s_remaining_ms -= SAMPLE_PERIOD_MS;  /* 20ms 줄이기 */
    }
}