/**
 * fsr.c - FSR 압력 센서 읽기
 * 담당: B
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "fsr.h"

static fsr_sample_t s_zero;     /* 채널별 영점 값 (아무것도 안 밟았을 때 값) */

void fsr_init(void)
{
    /* TODO(B): FSR_GPIO_PORT의 FSR_GPIO_PINS를 아날로그 입력 모드로
     * TODO(B): FSR_ADC를 스캔 모드로, FSR_CH_HEEL/INNER/OUTER 3채널, 12비트
     * TODO(B): FSR_DMA_STREAM 순환 모드로 ADC 값을 배열 s_raw[3]에 자동 저장 (lec8 ADC 참고) */
}

void fsr_read(fsr_sample_t *out)
{
    /* TODO(B): DMA 배열에서 값 복사 -> s_zero 빼기 -> 음수가 되면 0으로 */
    out->heel  = 0;
    out->inner = 0;
    out->outer = 0;
}

void fsr_calibrate_zero(void)
{
    /* TODO(B): 원시값 몇 개를 평균 내서 s_zero에 저장 */
    s_zero.heel = s_zero.inner = s_zero.outer = 0;
}
