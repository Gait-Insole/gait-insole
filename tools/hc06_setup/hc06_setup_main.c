/**
 * hc06_setup_main.c - HC-06 설정 + 블루투스 단독 테스트용 임시 main.c
 * 담당: C
 *
 * ※ 이 파일은 프로젝트(gait.ewp)에 들어 있지 않음. 팀 펌웨어에는 영향 없음.
 *
 * [사용법]
 *   1) firmware/main.c 내용을 전부 지우고 이 파일 내용을 붙여넣기 (파일 추가가 아니라 '내용 교체')
 *      -> gait.ewp를 건드리지 않아도 되고, bt.c / packet.c 를 그대로 같이 테스트할 수 있음
 *   2) 아래 TEST_MODE 고르고, 오른발 모듈이면 app_config.h 의 FOOT_ID를 'R'로 (테스트 후 원복)
 *   3) IAR Make -> Download and Debug -> Go (F5)
 *   4) PC에서 ST-Link 가상 COM 포트(장치 관리자 "STMicroelectronics STLink Virtual COM Port")를
 *      Tera Term / PuTTY로 115200bps로 열면 진행 로그가 보임
 *   5) 다 끝나면 GitHub Desktop에서 main.c (와 app_config.h) 우클릭 -> Discard changes  ★ 커밋 금지
 *
 * [배선]  HC-06 VCC -> 5V, GND -> GND, TXD -> D2(PA10), RXD -> D8(PA9)
 *
 * [TEST_MODE]
 *   0 : HC-06 설정만 하고 멈춤 (이름 GAIT_L/GAIT_R, PIN 1234, 115200bps). 모듈당 한 번이면 됨
 *   1 : 문자열 송수신 테스트 (1주차 완료 기준)
 *       보드 -> PC: 1초마다 "hello from GAIT_L ..."   PC -> 보드: 받은 글자를 그대로 되돌려 보냄(에코)
 *   2 : 가짜 걸음 패킷 50Hz (packet_build_data + bt_send 로 실제 규격 그대로) -> GaitVisualizer로 확인
 *   3 : FSR 1개(뒤꿈치, A0=PA0) 실제 ADC 값을 패킷으로 50Hz 송신 -> 1주차 주말 마일스톤 확인용
 *   모드 2, 3에서는 PC가 보낸 진동 명령(AA 56 ...)을 packet_parse_byte()로 해석해서 로그에 찍음
 *
 * [RUN_AT_SETUP] 1이면 테스트 전에 AT 설정부터 함. 이미 설정한 모듈이면 0으로 (설정해도 문제는 없음)
 *   AT 명령은 HC-06이 PC와 '연결 안 된' 상태(LED 깜빡임)일 때만 먹힘. PC에서 연결 끊고 실행할 것
 */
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

/* ================= 시간 (DWT 사이클 카운터 사용, 타이머 안 씀) ================= */
static uint32_t s_ms;          /* 경과 ms */
static uint32_t s_last_cyc;    /* 마지막으로 ms를 센 시점의 사이클 값 */

static void clock_init(void)
{
    SystemCoreClockUpdate();                                /* 실제 클럭(HSI/HSE/PLL)을 읽어서 반영 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
    s_ms = 0;
    s_last_cyc = 0;
}

static uint32_t now_ms(void)    /* 자주 불러줘야 함 (최소 몇 초에 한 번) */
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

/* ================= 디버그 로그: USART2 (PA2/PA3 = ST-Link 가상 COM 포트) ================= */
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

static void dbg_u32(uint32_t v)       /* printf 없이 숫자 출력 */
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

/* ================= HC-06 AT 설정 =================
 * 구형 HC-06: 줄바꿈 없이 보내고, 약 1초 조용하면 명령 끝으로 인식
 *   AT -> OK,  AT+NAMExxx -> OKsetname,  AT+PIN1234 -> OKsetPIN,  AT+BAUD8 -> OK115200
 * 일부 호환 모듈은 \r\n 이 필요 -> 응답이 없으면 자동으로 \r\n 붙여서 다시 시도 */
static uint8_t s_crlf;

static void bt_set_baud(uint32_t baud)   /* bt_init()이 켠 USART1의 속도만 바꿈 */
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

/* AT 명령 보내고 wait_ms 동안 응답을 resp에 모음. 받은 글자 수 반환 */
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

/* 현재 속도에서 AT 응답 확인 (줄바꿈 없이 -> 있이) */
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
    delay_ms(1000);                       /* 모듈 전원 안정화 */

    /* 1. 공장 기본 9600에서 확인 -> 안 되면 이미 설정된 115200에서 확인 */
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

    /* 2. 이름: "AT+NAME" + name */
    for (i = 0; "AT+NAME"[i]; i++) {
        cmd[i] = "AT+NAME"[i];
    }
    for (j = 0; name[j] && i < sizeof cmd - 1; j++) {
        cmd[i++] = name[j];
    }
    cmd[i] = '\0';
    at_cmd(cmd, r, sizeof r, 1500);

    /* 3. PIN */
    at_cmd("AT+PIN" BT_PIN_CODE, r, sizeof r, 1500);

    /* 4. 속도 115200 (BAUD8). 응답 직후부터 모듈은 115200으로 바뀜 */
    if (!was_115200) {
        at_cmd("AT+BAUD8", r, sizeof r, 1500);
        bt_set_baud(BT_BAUDRATE);
        delay_ms(500);
    }

    /* 5. 115200에서 다시 응답하는지 확인 */
    at_cmd("AT", r, sizeof r, 1200);
    if (!has_ok(r)) {
        dbg_str("FAIL: no reply after switching to 115200\r\n");
        return 0;
    }
    at_cmd("AT+VERSION", r, sizeof r, 1200);
    dbg_str("===== HC-06 setup OK (pair from PC with PIN " BT_PIN_CODE ") =====\r\n");
    return 1;
}

/* ================= 모드 3용: FSR 뒤꿈치 1채널만 단순 ADC (B의 fsr.c와 별개, 테스트 전용) ================= */
static void adc_heel_init(void)
{
    GPIO_InitTypeDef       gpio;
    ADC_CommonInitTypeDef  common;
    ADC_InitTypeDef        adc;

    RCC_AHB1PeriphClockCmd(FSR_GPIO_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(FSR_ADC_CLK, ENABLE);

    gpio.GPIO_Pin  = GPIO_Pin_0;                 /* PA0 = A0 = 뒤꿈치 */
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
static void handle_pc_cmd_log(void)       /* 모드 2, 3: PC 진동 명령 수신 확인 */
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
            dbg_str("% dur=");
            dbg_u32(cmd.duration_ms);
            dbg_str("ms\r\n");
        }
    }
}

int main(void)
{
    uint32_t t_last, t_start;
    uint8_t  seq = 0;

    clock_init();
    dbg_init();
    bt_init();                            /* C의 bt.c (BT_BAUDRATE로 시작) */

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
        /* ---- 문자열 송수신 ---- */
        uint8_t b;
        while (bt_read_byte(&b)) {
            bt_send(&b, 1);               /* PC로 그대로 되돌려 보냄 */
            dbg_char((char)b);            /* ST-Link 터미널에도 표시 */
        }
        if ((uint32_t)(now_ms() - t_last) >= 1000u) {
            t_last += 1000u;
            static const char hello[] = "hello from ";
            bt_send((const uint8_t *)hello, sizeof hello - 1);
            bt_send((const uint8_t *)BT_NAME, 6);
            bt_send((const uint8_t *)"\r\n", 2);
        }

#elif TEST_MODE == 2 || TEST_MODE == 3
        /* ---- 규격대로 16바이트 패킷 50Hz ---- */
        handle_pc_cmd_log();
        if ((uint32_t)(now_ms() - t_last) >= SAMPLE_PERIOD_MS) {
            fsr_sample_t s;
            uint8_t      pkt[PKT_DATA_LEN];
            uint32_t     t = now_ms() - t_start;

            t_last += SAMPLE_PERIOD_MS;
  #if TEST_MODE == 2
            {   /* 1초 = 한 걸음: 뒤꿈치 -> 엄지 쪽/새끼 쪽 순서로 눌리는 가짜 파형 */
                uint32_t ph = t % 1000u;
                s.heel  = (uint16_t)((ph < 300u) ? ph * 13u : 0u);
                s.inner = (uint16_t)((ph >= 200u && ph < 600u) ? (ph - 200u) * 10u : 0u);
                s.outer = (uint16_t)((ph >= 250u && ph < 550u) ? (ph - 250u) * 8u : 0u);
            }
  #else
            s.heel  = adc_heel_read();     /* A0에 연결한 FSR 1개 */
            s.inner = 0;
            s.outer = 0;
  #endif
            packet_build_data(pkt, seq++, t, &s, 0);   /* C의 packet.c */
            bt_send(pkt, PKT_DATA_LEN);                /* C의 bt.c */
        }
#endif
    }
#endif /* TEST_MODE != 0 */
}