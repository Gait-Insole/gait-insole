/**
 * fsr_test_main.c - FSR 압력 센서 단독 테스트용 임시 main.c (블루투스 없이)
 *
 * ※ 이 파일은 프로젝트(gait.ewp)에 들어 있지 않음. 팀 펌웨어에는 영향 없음.
 *
 * [사용법] (tools/hc06_setup 과 같은 방식)
 *   1) firmware/main.c 내용을 전부 지우고 이 파일 내용을 붙여넣기 (파일 추가가 아니라 '내용 교체')
 *   2) IAR Make -> Download and Debug -> Go (F5)
 *   3) PC에서 ST-Link 가상 COM 포트(장치 관리자 "STMicroelectronics STLink Virtual COM Port")를
 *      Tera Term / PuTTY로 115200bps로 열면 0.2초마다 센서 값이 보임
 *   4) 다 끝나면 GitHub Desktop에서 main.c 우클릭 -> Discard changes  ★ 커밋 금지
 *
 * [배선]  docs/hardware.md 3장: 3V3 -- FSR --+-- A0/A1/A2,  분압 노드 -- 220옴 -- GND
 *   A0(PA0)=뒤꿈치, A1(PA1)=엄지 쪽, A2(PA4)=새끼 쪽
 *   ※ 아무것도 안 꽂은 채널은 값이 제멋대로 떠다님(플로팅). 고장 아님
 *
 * [확인할 것]
 *   - 안 누르면 0 근처, 누르면 값이 올라감
 *   - 세게 밟아도 4095에 딱 붙지 않음 (220옴 기준 뒤꿈치 강타 약 3300)
 *   - 센서 하나만 누르면 그 채널만 변함 (다른 채널이 같이 변하면 배선이 섞인 것)
 */
#include "stm32f4xx.h"
#include "board_config.h"

#define PRINT_PERIOD_MS     200     /* 출력 간격 */
#define BAR_WIDTH           10      /* 막대 길이 (4095 = 꽉 참) */

/* ================= 시간 (DWT 사이클 카운터, 타이머 안 씀) ================= */
static uint32_t s_ms;
static uint32_t s_last_cyc;

static void clock_init(void)
{
    SystemCoreClockUpdate();
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
    s_ms = 0;
    s_last_cyc = 0;
}

static uint32_t now_ms(void)
{
    uint32_t per = SystemCoreClock / 1000u;
    uint32_t c   = DWT->CYCCNT;
    while ((uint32_t)(c - s_last_cyc) >= per) {
        s_last_cyc += per;
        s_ms++;
    }
    return s_ms;
}

/* ================= 디버그 출력: USART2 (PA2/PA3 = ST-Link 가상 COM 포트) ================= */
static void dbg_init(void)
{
    GPIO_InitTypeDef  gpio;
    USART_InitTypeDef usart;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource2, GPIO_AF_USART2);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource3, GPIO_AF_USART2);
    gpio.GPIO_Pin   = GPIO_Pin_2 | GPIO_Pin_3;
    gpio.GPIO_Mode  = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd  = GPIO_PuPd_UP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    usart.USART_BaudRate            = 115200;
    usart.USART_WordLength          = USART_WordLength_8b;
    usart.USART_StopBits            = USART_StopBits_1;
    usart.USART_Parity              = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode                = USART_Mode_Tx;
    USART_Init(USART2, &usart);
    USART_Cmd(USART2, ENABLE);
}

static void dbg_char(char c)
{
    while (USART_GetFlagStatus(USART2, USART_FLAG_TXE) == RESET) {
    }
    USART_SendData(USART2, (uint8_t)c);
}

static void dbg_str(const char *s)
{
    while (*s) {
        dbg_char(*s++);
    }
}

static void dbg_u32_pad(uint32_t v, int width)   /* 오른쪽 정렬 숫자 (printf 없이) */
{
    char buf[11];
    int  n = 0;
    do {
        buf[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (width-- > n) {
        dbg_char(' ');
    }
    while (n) {
        dbg_char(buf[--n]);
    }
}

static void dbg_bar(uint16_t v)                  /* [####      ] */
{
    int fill = (int)(((uint32_t)v * BAR_WIDTH + 2047u) / 4095u);
    dbg_char('[');
    for (int i = 0; i < BAR_WIDTH; i++) {
        dbg_char((i < fill) ? '#' : ' ');
    }
    dbg_char(']');
}

/* ================= ADC: 3채널을 하나씩 바꿔가며 읽기 (B의 fsr.c와 별개, DMA 안 씀) ================= */
static void adc_init(void)
{
    GPIO_InitTypeDef       gpio;
    ADC_CommonInitTypeDef  common;
    ADC_InitTypeDef        adc;

    RCC_AHB1PeriphClockCmd(FSR_GPIO_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(FSR_ADC_CLK, ENABLE);

    gpio.GPIO_Pin  = FSR_GPIO_PINS;              /* PA0, PA1, PA4 */
    gpio.GPIO_Mode = GPIO_Mode_AN;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(FSR_GPIO_PORT, &gpio);

    common.ADC_Mode             = ADC_Mode_Independent;
    common.ADC_Prescaler        = ADC_Prescaler_Div4;
    common.ADC_DMAAccessMode    = ADC_DMAAccessMode_Disabled;
    common.ADC_TwoSamplingDelay = ADC_TwoSamplingDelay_5Cycles;
    ADC_CommonInit(&common);

    adc.ADC_Resolution           = ADC_Resolution_12b;
    adc.ADC_ScanConvMode         = DISABLE;
    adc.ADC_ContinuousConvMode   = DISABLE;
    adc.ADC_ExternalTrigConvEdge = ADC_ExternalTrigConvEdge_None;
    adc.ADC_ExternalTrigConv     = ADC_ExternalTrigConv_T1_CC1;
    adc.ADC_DataAlign            = ADC_DataAlign_Right;
    adc.ADC_NbrOfConversion      = 1;
    ADC_Init(FSR_ADC, &adc);
    ADC_Cmd(FSR_ADC, ENABLE);
}

static uint16_t adc_read(uint8_t channel)
{
    ADC_RegularChannelConfig(FSR_ADC, channel, 1, ADC_SampleTime_84Cycles);
    ADC_SoftwareStartConv(FSR_ADC);
    while (ADC_GetFlagStatus(FSR_ADC, ADC_FLAG_EOC) == RESET) {
    }
    return ADC_GetConversionValue(FSR_ADC);
}

static void print_channel(const char *name, uint16_t v)
{
    dbg_str(name);
    dbg_u32_pad(v, 5);
    dbg_char(' ');
    dbg_bar(v);
    dbg_str("  ");
}

int main(void)
{
    uint32_t t_last;

    clock_init();
    dbg_init();
    adc_init();

    dbg_str("\r\n[fsr_test] A0=heel A1=inner A2=outer, 0~4095, every ");
    dbg_u32_pad(PRINT_PERIOD_MS, 0);
    dbg_str("ms\r\n");

    t_last = now_ms();
    while (1) {
        if ((uint32_t)(now_ms() - t_last) >= PRINT_PERIOD_MS) {
            t_last += PRINT_PERIOD_MS;
            print_channel("heel",  adc_read(FSR_CH_HEEL));
            print_channel("inner", adc_read(FSR_CH_INNER));
            print_channel("outer", adc_read(FSR_CH_OUTER));
            dbg_str("\r\n");
        }
    }
}
