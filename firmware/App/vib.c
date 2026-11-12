/**
 * vib.c - 진동 모터 제어
 * 담당: B
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "vib.h"

static uint16_t s_remaining_ms;   /* 진동이 남은 시간(ms). 0이면 꺼진 상태 */

void vib_init(void)
{
    /* TODO(B): VIB_GPIO_PIN을 AF 모드(VIB_GPIO_AF)로 + VIB_TIM 채널 1 PWM 설정 (lec7 PWM 실습 코드 참고) */
}

void vib_pulse(uint8_t duty_pct, uint16_t duration_ms)
{
    /* TODO(B): duty_pct(0~100%)를 CCR 값으로 바꿔서 설정 */
    (void)duty_pct;
    s_remaining_ms = duration_ms;
}

void vib_stop(void)
{
    /* TODO(B): CCR = 0 으로 출력 끄기 */
    s_remaining_ms = 0;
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
