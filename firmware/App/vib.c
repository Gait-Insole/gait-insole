/**
- vib.c - 진동 모터 제어
- 담당: B
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "app_config.h"
#include "vib.h"

/* 진동 상태. vib_update()가 20ms마다 남은 시간을 줄이며 켜짐/꺼짐을 번갈아 바꿈
-   vib_pulse  : 켜짐 1번 (s_pulses_left = 0)
-   vib_pattern: 켜짐 -> 꺼짐 -> 켜짐 ... (s_pulses_left = 남은 켜짐 횟수) */
static uint16_t s_remaining_ms;   /* 지금 단계(켜짐 또는 꺼짐)가 남은 시간(ms). 0이면 완전히 꺼진 상태 */
static uint8_t  s_pulses_left;    /* 지금 켜짐 다음에 더 울릴 횟수 */
static uint8_t  s_is_on;          /* 1 = 켜짐 단계, 0 = 쉬는 단계 */
static uint8_t  s_duty_pct;       /* 켜짐 단계에서 쓸 세기 */

/* 실제 출력 세기 바꾸기 (0이면 꺼짐) */
static void set_output(uint8_t duty_pct)
{
    /* TODO(B): duty_pct(0~100%)를 CCR 값으로 바꿔서 VIB_TIM 채널 1에 설정 */
    uint16_t arr = VIB_TIM->ARR;
    uint16_t ccr;

    if (duty_pct == 0) {
        ccr = 0;
    } else {
        if (duty_pct > 100) {
            duty_pct = 100;
        }
        ccr = (uint16_t)(((uint32_t)duty_pct * (arr + 1)) / 100);
    }
    TIM_SetCompare1(VIB_TIM, ccr);
}

void vib_init(void)
{
    /* TODO(B): VIB_GPIO_PIN을 AF 모드(VIB_GPIO_AF)로 + VIB_TIM 채널 1 PWM 설정 (lec7 PWM 실습 코드 참고) */
    RCC_AHB1PeriphClockCmd(VIB_GPIO_CLK, ENABLE);
    RCC_APB1PeriphClockCmd(VIB_TIM_CLK, ENABLE);

    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin = VIB_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(VIB_GPIO_PORT, &GPIO_InitStructure);

    GPIO_PinAFConfig(VIB_GPIO_PORT, VIB_GPIO_PINSRC, VIB_GPIO_AF);

    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    TIM_TimeBaseStructure.TIM_Prescaler = VIB_PWM_Prescaler  - 1;
    TIM_TimeBaseStructure.TIM_Period = VIB_PWM_PERIOD - 1;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(VIB_TIM, &TIM_TimeBaseStructure);

    TIM_OCInitTypeDef TIM_OCInitStructure;
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse = 0U;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OC1Init(VIB_TIM, &TIM_OCInitStructure);

    TIM_OC1PreloadConfig(VIB_TIM, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(VIB_TIM, ENABLE);
    TIM_Cmd(VIB_TIM, ENABLE);
}

/* 켜짐 단계 시작 */
static void start_on(uint8_t duty_pct, uint16_t on_ms, uint8_t pulses_left)
{
    s_duty_pct     = duty_pct;
    s_pulses_left  = pulses_left;
    s_is_on        = 1;
    s_remaining_ms = on_ms;
    set_output(duty_pct);
}

/* 켜짐 단계 시작 */
static void start_on(uint8_t duty_pct, uint16_t on_ms, uint8_t pulses_left)
{
    s_duty_pct     = duty_pct;
    s_pulses_left  = pulses_left;
    s_is_on        = 1;
    s_remaining_ms = on_ms;
    set_output(duty_pct);
}

void vib_pulse(uint8_t duty_pct, uint16_t duration_ms)
{
    if (duration_ms == 0) {
        vib_stop();
        return;
    }
    start_on(duty_pct, duration_ms, 0);      /* 1번만 울림 */
}

void vib_pattern(uint8_t duty_pct, uint8_t count)
{
    if (count == 0) {
        vib_stop();                          /* 횟수 0 = 정지 명령 */
        return;
    }
    start_on(duty_pct, VIB_ON_MS, (uint8_t)(count - 1));
}

void vib_stop(void)
{
    set_output(0);
    s_remaining_ms = 0;
    s_pulses_left  = 0;
    s_is_on        = 0;
}

void vib_update(void)
{
    if (s_remaining_ms == 0) {
        return;                              /* 이미 꺼져 있음 */
    }
    if (s_remaining_ms > SAMPLE_PERIOD_MS) {
        s_remaining_ms -= SAMPLE_PERIOD_MS;  /* 20ms 줄이기 */
        return;
    }

    /* 지금 단계가 끝남 -> 다음 단계로 */
    if (s_is_on) {
        if (s_pulses_left == 0) {
            vib_stop();                      /* 마지막 진동 끝 */
        } else {
            set_output(0);                  /* 켜짐 -> 쉬기 */
            s_is_on        = 0;
            s_remaining_ms = VIB_OFF_MS;
        }
    } else {
        start_on(s_duty_pct, VIB_ON_MS, (uint8_t)(s_pulses_left - 1));   /* 쉬기 -> 다음 진동 */
    }
}