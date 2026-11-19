/**
- fsr.c - FSR 압력 센서 읽기
- 담당: B
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "fsr.h"

static fsr_sample_t s_zero;      /* 채널별 영점 값 (아무것도 안 밟았을 때 값) */
static volatile uint16_t s_raw[3]; /* FSR_DMA_STREAM이 FSR_ADC 3채널(HEEL, INNER, OUTER) 값을 자동 저장하는 배열 */

void fsr_init(void)
{
    /* TODO(B): FSR_GPIO_PORT의 FSR_GPIO_PINS를 아날로그 입력 모드로
- TODO(B): FSR_ADC를 스캔 모드로, FSR_CH_HEEL/INNER/OUTER 3채널, 12비트
- TODO(B): FSR_DMA_STREAM 순환 모드로 ADC 값을 배열 s_raw[3]에 자동 저장 (lec8 ADC 참고) */
    RCC_AHB1PeriphClockCmd(FSR_GPIO_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(FSR_ADC_CLK, ENABLE);
    RCC_AHB1PeriphClockCmd(FSR_DMA_CLK, ENABLE);

    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin = FSR_GPIO_PINS;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(FSR_GPIO_PORT, &GPIO_InitStructure);

    DMA_DeInit(FSR_DMA_STREAM);
    DMA_InitTypeDef DMA_InitStructure;
    DMA_InitStructure.DMA_Channel = FSR_DMA_CHANNEL;
    DMA_InitStructure.DMA_PeripheralBaseAddr = (uint32_t)&(FSR_ADC->DR);
    DMA_InitStructure.DMA_Memory0BaseAddr = (uint32_t)s_raw;
    DMA_InitStructure.DMA_DIR = DMA_DIR_PeripheralToMemory;
    DMA_InitStructure.DMA_BufferSize = 3;
    DMA_InitStructure.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStructure.DMA_MemoryInc = DMA_MemoryInc_Enable;
    DMA_InitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_HalfWord;
    DMA_InitStructure.DMA_MemoryDataSize = DMA_MemoryDataSize_HalfWord;
    DMA_InitStructure.DMA_Mode = DMA_Mode_Circular;
    DMA_InitStructure.DMA_Priority = DMA_Priority_High;
    DMA_InitStructure.DMA_FIFOMode = DMA_FIFOMode_Disable;
    DMA_InitStructure.DMA_FIFOThreshold = DMA_FIFOThreshold_HalfFull;
    DMA_InitStructure.DMA_MemoryBurst = DMA_MemoryBurst_Single;
    DMA_InitStructure.DMA_PeripheralBurst = DMA_PeripheralBurst_Single;
    DMA_Init(FSR_DMA_STREAM, &DMA_InitStructure);
    DMA_Cmd(FSR_DMA_STREAM, ENABLE);

    ADC_CommonInitTypeDef ADC_CommonInitStructure;
    ADC_CommonInitStructure.ADC_Mode = ADC_Mode_Independent;
    ADC_CommonInitStructure.ADC_Prescaler = ADC_Prescaler_Div4;
    ADC_CommonInitStructure.ADC_DMAAccessMode = ADC_DMAAccessMode_Disabled;
    ADC_CommonInitStructure.ADC_TwoSamplingDelay = ADC_TwoSamplingDelay_5Cycles;
    ADC_CommonInit(&ADC_CommonInitStructure);

    ADC_InitTypeDef ADC_InitStructure;
    ADC_InitStructure.ADC_Resolution = ADC_Resolution_12b;
    ADC_InitStructure.ADC_ScanConvMode = ENABLE;
    ADC_InitStructure.ADC_ContinuousConvMode = ENABLE;
    ADC_InitStructure.ADC_ExternalTrigConvEdge = ADC_ExternalTrigConvEdge_None;
    ADC_InitStructure.ADC_ExternalTrigConv = ADC_ExternalTrigConv_T1_CC1;
    ADC_InitStructure.ADC_DataAlign = ADC_DataAlign_Right;
    ADC_InitStructure.ADC_NbrOfConversion = 3;
    ADC_Init(FSR_ADC, &ADC_InitStructure);

    /* 순서: 1=뒤꿈치(FSR_CH_HEEL), 2=엄지쪽(FSR_CH_INNER), 3=새끼쪽(FSR_CH_OUTER) */
    ADC_RegularChannelConfig(FSR_ADC, FSR_CH_HEEL,  1, ADC_SampleTime_56Cycles);
    ADC_RegularChannelConfig(FSR_ADC, FSR_CH_INNER, 2, ADC_SampleTime_56Cycles);
    ADC_RegularChannelConfig(FSR_ADC, FSR_CH_OUTER, 3, ADC_SampleTime_56Cycles);

    ADC_DMARequestAfterLastTransferCmd(FSR_ADC, ENABLE);
    ADC_DMACmd(FSR_ADC, ENABLE);
    ADC_Cmd(FSR_ADC, ENABLE);

    ADC_SoftwareStartConv(FSR_ADC);
}

void fsr_read(fsr_sample_t *out)
{
    /* TODO(B): DMA 배열에서 값 복사 -> s_zero 빼기 -> 음수가 되면 0으로 */
    if (out == 0) {
        return;
    }

    int32_t h = (int32_t)s_raw[0] - (int32_t)s_zero.heel;
    int32_t i = (int32_t)s_raw[1] - (int32_t)s_zero.inner;
    int32_t o = (int32_t)s_raw[2] - (int32_t)s_zero.outer;

    out->heel  = (h > 0) ? (uint16_t)h : 0;
    out->inner = (i > 0) ? (uint16_t)i : 0;
    out->outer = (o > 0) ? (uint16_t)o : 0;
}

void fsr_calibrate_zero(void)
{
    /* TODO(B): 원시값 몇 개를 평균 내서 s_zero에 저장 */
    const uint32_t samples = 16;
    uint32_t sum_h = 0;
    uint32_t sum_i = 0;
    uint32_t sum_o = 0;

    for (uint32_t idx = 0; idx < samples; idx++) {
        sum_h += s_raw[0];
        sum_i += s_raw[1];
        sum_o += s_raw[2];
    }

    s_zero.heel  = (uint16_t)(sum_h / samples);
    s_zero.inner = (uint16_t)(sum_i / samples);
    s_zero.outer = (uint16_t)(sum_o / samples);
}