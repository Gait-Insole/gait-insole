/* HC-06 설정 + 블루투스 단독 테스트용 임시 main.c */
#include "stm32f4xx.h"
#include "board_config.h"
#include "app_config.h"
#include "protocol.h"
#include "fsr.h"
#include "bt.h"
#include "packet.h"

#define TEST_MODE       1
#define RUN_AT_SETUP    1

#define BT_PIN_CODE     "1234"
#define BT_NAME         ((FOOT_ID == 'L') ? "GAIT_L" : "GAIT_R")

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

static void delay_ms(uint32_t ms)
{
    uint32_t t0 = now_ms();
    while ((uint32_t)(now_ms() - t0) < ms) {
    }
}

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

static void dbg_u32(uint32_t v)  
{
    char buf[11];
    int  n = 0;
    do {
        buf[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n) {
        dbg_char(buf[--n]);
    }
}

static uint8_t s_crlf;

static void bt_set_baud(uint32_t baud)
{
    USART_InitTypeDef usart;
    USART_Cmd(BT_USART, DISABLE);
    usart.USART_BaudRate            = baud;
    usart.USART_WordLength          = USART_WordLength_8b;
    usart.USART_StopBits            = USART_StopBits_1;
    usart.USART_Parity              = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(BT_USART, &usart);
    USART_Cmd(BT_USART, ENABLE);
    delay_ms(50);
}

static void bt_flush(void)
{
    uint8_t b;
    while (bt_read_byte(&b)) {
    }
}


static uint16_t at_cmd(const char *cmd, char *resp, uint16_t size, uint32_t wait_ms)
{
    uint16_t n = 0;
    uint16_t len = 0;
    uint32_t t0;
    uint8_t  b;

    while (cmd[len]) {
        len++;
    }
    bt_flush();
    bt_send((const uint8_t *)cmd, len);
    if (s_crlf) {
        bt_send((const uint8_t *)"\r\n", 2);
    }

    t0 = now_ms();
    while ((uint32_t)(now_ms() - t0) < wait_ms) {
        if (bt_read_byte(&b) && n < size - 1) {
            resp[n++] = (char)b;
        }
    }
    resp[n] = '\0';

    dbg_str(">> ");
    dbg_str(cmd);
    dbg_str(s_crlf ? " (+CRLF)\r\n<< " : "\r\n<< ");
    dbg_str(n ? resp : "(no response)");
    dbg_str("\r\n");
    return n;
}

static uint8_t has_ok(const char *r)
{
    for (; r[0] && r[1]; r++) {
        if (r[0] == 'O' && r[1] == 'K') {
            return 1;
        }
    }
    return 0;
}


static uint8_t at_probe(char *r, uint16_t size)
{
    s_crlf = 0;
    at_cmd("AT", r, size, 1200);
    if (has_ok(r)) {
        return 1;
    }
    s_crlf = 1;
    at_cmd("AT", r, size, 1200);
    if (has_ok(r)) {
        return 1;
    }
    s_crlf = 0;
    return 0;
}

static uint8_t hc06_configure(void)
{
    char    r[48];
    char    cmd[24];
    uint8_t was_115200 = 0;
    const char *name = BT_NAME;
    uint16_t i, j;

    dbg_str("\r\n===== HC-06 setup: name=");
    dbg_str(name);
    dbg_str(" =====\r\n");
    delay_ms(1000);                    

    bt_set_baud(9600);
    if (!at_probe(r, sizeof r)) {
        bt_set_baud(BT_BAUDRATE);
        if (!at_probe(r, sizeof r)) {
            dbg_str("FAIL: no reply at 9600 / 115200\r\n"
                    " - TXD->D2(PA10), RXD->D8(PA9) crossed?\r\n"
                    " - VCC 5V, GND connected?\r\n"
                    " - HC-06 LED must be BLINKING (disconnect from PC first)\r\n");
            return 0;
        }
        was_115200 = 1;
    }

    for (i = 0; "AT+NAME"[i]; i++) {
        cmd[i] = "AT+NAME"[i];
    }
    for (j = 0; name[j] && i < sizeof cmd - 1; j++) {
        cmd[i++] = name[j];
    }
    cmd[i] = '\0';
    at_cmd(cmd, r, sizeof r, 1500);

    at_cmd("AT+PIN" BT_PIN_CODE, r, sizeof r, 1500);

    if (!was_115200) {
        at_cmd("AT+BAUD8", r, sizeof r, 1500);
        bt_set_baud(BT_BAUDRATE);
        delay_ms(500);
    }

    at_cmd("AT", r, sizeof r, 1200);
    if (!has_ok(r)) {
        dbg_str("FAIL: no reply after switching to 115200\r\n");
        return 0;
    }
    at_cmd("AT+VERSION", r, sizeof r, 1200);
    dbg_str("===== HC-06 setup OK (pair from PC with PIN " BT_PIN_CODE ") =====\r\n");
    return 1;
}

static void adc_heel_init(void)
{
    GPIO_InitTypeDef       gpio;
    ADC_CommonInitTypeDef  common;
    ADC_InitTypeDef        adc;

    RCC_AHB1PeriphClockCmd(FSR_GPIO_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(FSR_ADC_CLK, ENABLE);

    gpio.GPIO_Pin  = GPIO_Pin_0;             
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
    ADC_RegularChannelConfig(FSR_ADC, FSR_CH_HEEL, 1, ADC_SampleTime_84Cycles);
    ADC_Cmd(FSR_ADC, ENABLE);
}

static uint16_t adc_heel_read(void)
{
    ADC_SoftwareStartConv(FSR_ADC);
    while (ADC_GetFlagStatus(FSR_ADC, ADC_FLAG_EOC) == RESET) {
    }
    return ADC_GetConversionValue(FSR_ADC);
}

/* ================= 테스트 루프 ================= */
static void handle_pc_cmd_log(void)      
{
    uint8_t  b;
    pc_cmd_t cmd;
    while (bt_read_byte(&b)) {
        if (packet_parse_byte(b, &cmd)) {
            dbg_str("PC CMD 0x");
            dbg_char("0123456789ABCDEF"[cmd.cmd >> 4]);
            dbg_char("0123456789ABCDEF"[cmd.cmd & 0x0F]);
            dbg_str(" duty=");
            dbg_u32(cmd.duty_pct);
            dbg_str("% count=");
            dbg_u32(cmd.count);
            dbg_str("\r\n");
        }
    }
}

int main(void)
{
    uint32_t t_last, t_start;
    uint8_t  seq = 0;

    clock_init();
    dbg_init();
    bt_init();                         

    dbg_str("\r\n[hc06_setup] SystemCoreClock=");
    dbg_u32(SystemCoreClock);
    dbg_str(" Hz, TEST_MODE=");
    dbg_u32(TEST_MODE);
    dbg_str("\r\n");

#if RUN_AT_SETUP || (TEST_MODE == 0)
    if (!hc06_configure()) {
        while (1) {
        }
    }
#endif
    bt_set_baud(BT_BAUDRATE);

#if TEST_MODE == 0
    dbg_str("[done] TEST_MODE 0: setup only. Now pair ");
    dbg_str(BT_NAME);
    dbg_str(" from PC\r\n");
    (void)seq;
    (void)t_last;
    (void)t_start;
    while (1) {
    }
#else

#if TEST_MODE == 3
    adc_heel_init();
#endif

    dbg_str("[test start] connect to ");
    dbg_str(BT_NAME);
    dbg_str(" from PC\r\n");

    t_start = now_ms();
    t_last  = t_start;
#if TEST_MODE == 1
    (void)seq;
#endif

    while (1) {
#if TEST_MODE == 1
        uint8_t b;
        while (bt_read_byte(&b)) {
            bt_send(&b, 1);              
            dbg_char((char)b);       
        }
        if ((uint32_t)(now_ms() - t_last) >= 1000u) {
            t_last += 1000u;
            static const char hello[] = "hello from ";
            bt_send((const uint8_t *)hello, sizeof hello - 1);
            bt_send((const uint8_t *)BT_NAME, 6);
            bt_send((const uint8_t *)"\r\n", 2);
        }

#elif TEST_MODE == 2 || TEST_MODE == 3
        handle_pc_cmd_log();
        if ((uint32_t)(now_ms() - t_last) >= SAMPLE_PERIOD_MS) {
            fsr_sample_t s;
            uint8_t      pkt[PKT_DATA_LEN];
            uint32_t     t = now_ms() - t_start;

            t_last += SAMPLE_PERIOD_MS;
  #if TEST_MODE == 2
            {   
                uint32_t ph = t % 1000u;
                s.heel  = (uint16_t)((ph < 300u) ? ph * 13u : 0u);
                s.inner = (uint16_t)((ph >= 200u && ph < 600u) ? (ph - 200u) * 10u : 0u);
                s.outer = (uint16_t)((ph >= 250u && ph < 550u) ? (ph - 250u) * 8u : 0u);
            }
  #else
            s.heel  = adc_heel_read();    
            s.inner = 0;
            s.outer = 0;
  #endif
            packet_build_data(pkt, seq++, t, &s, 0);   
            bt_send(pkt, PKT_DATA_LEN);               
        }
#endif
    }
#endif 
}