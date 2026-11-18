/**
 * bt.c - HC-06 블루투스 송수신
 * 담당: C
 *
 * 받은 바이트는 인터럽트가 링버퍼(원형 배열)에 넣어두고,
 * app.c가 bt_read_byte()로 하나씩 꺼내 감. (우체통에 편지가 쌓이고 나중에 꺼내 읽는 구조)
 *
 * 연결: PA9(USART1 TX) -> HC-06 RXD, PA10(USART1 RX) <- HC-06 TXD   (board_config.h)
 * 속도: BT_BAUDRATE(115200) 8N1. HC-06 모듈도 AT 명령으로 같은 속도로 맞춰 둬야 함
 *       (tools/hc06_setup/hc06_setup_main.c 로 모듈당 한 번 설정)
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "bt.h"

#define RX_BUF_SIZE 64

static volatile uint8_t  s_rx_buf[RX_BUF_SIZE];  /* 받은 바이트 저장 공간 */
static volatile uint16_t s_rx_head;   /* 다음에 넣을 위치 (인터럽트가 증가) */
static volatile uint16_t s_rx_tail;   /* 다음에 꺼낼 위치 (bt_read_byte가 증가) */

void bt_init(void)
{
    GPIO_InitTypeDef  gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef  nvic;

    s_rx_head = 0;
    s_rx_tail = 0;

    /* 1. 클럭 켜기: GPIO 포트(AHB1), USART1(APB2 버스) */
    RCC_AHB1PeriphClockCmd(BT_GPIO_CLK, ENABLE);
    RCC_APB2PeriphClockCmd(BT_USART_CLK, ENABLE);

    /* 2. TX/RX 핀을 USART 대체 기능(AF)으로 연결 */
    GPIO_PinAFConfig(BT_GPIO_PORT, BT_TX_PINSRC, BT_GPIO_AF);
    GPIO_PinAFConfig(BT_GPIO_PORT, BT_RX_PINSRC, BT_GPIO_AF);

    gpio.GPIO_Pin   = BT_TX_PIN | BT_RX_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd  = GPIO_PuPd_UP;       /* HC-06이 빠져 있어도 RX가 흔들리지 않게 풀업 */
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BT_GPIO_PORT, &gpio);

    /* 3. USART: BT_BAUDRATE, 8비트, 정지 비트 1, 패리티 없음, 흐름 제어 없음 */
    usart.USART_BaudRate            = BT_BAUDRATE;
    usart.USART_WordLength          = USART_WordLength_8b;
    usart.USART_StopBits            = USART_StopBits_1;
    usart.USART_Parity              = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(BT_USART, &usart);         /* 실제 클럭을 읽어서 BRR(속도 레지스터)을 계산해 줌 */

    /* 4. 수신(RXNE) 인터럽트 켜기 + NVIC 등록
     *    우선순위: 20ms 타이머(B)보다 낮아도 됨. 링버퍼가 64바이트라 조금 늦게 꺼내도 안 잃어버림 */
    USART_ITConfig(BT_USART, USART_IT_RXNE, ENABLE);

    nvic.NVIC_IRQChannel                   = BT_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 1;
    nvic.NVIC_IRQChannelSubPriority        = 0;
    nvic.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&nvic);

    /* 5. USART 동작 시작 */
    USART_Cmd(BT_USART, ENABLE);
}

void bt_send(const uint8_t *data, uint16_t len)
{
    for (uint16_t i = 0; i < len; i++) {
        while (USART_GetFlagStatus(BT_USART, USART_FLAG_TXE) == RESET) {
            /* 송신 버퍼가 빌 때까지 대기 */
        }
        USART_SendData(BT_USART, data[i]);
    }
    while (USART_GetFlagStatus(BT_USART, USART_FLAG_TC) == RESET) {
        /* 마지막 바이트가 선으로 다 나갈 때까지 대기 (115200bps에서 16바이트 = 약 1.4ms) */
    }
}

uint8_t bt_read_byte(uint8_t *out)
{
    /* volatile 변수는 지역 변수에 한 번씩만 복사해서 사용 (IAR 경고 Pa082 방지) */
    uint16_t tail = s_rx_tail;
    uint16_t head = s_rx_head;

    if (tail == head) {
        return 0;                                    /* 비어 있음 */
    }
    *out = s_rx_buf[tail];
    s_rx_tail = (uint16_t)((tail + 1) % RX_BUF_SIZE);   /* 끝에 도달하면 0으로 돌아감 */
    return 1;
}

/* 블루투스 수신 인터럽트. BT_IRQHandler는 board_config.h에서 USART1_IRQHandler로 바뀜.
 * 인터럽트 안에서는 짧게: 받은 바이트를 링버퍼에 넣기만 함. 해석은 app.c가 packet_parse_byte()로 */
void BT_IRQHandler(void)
{
    if (USART_GetITStatus(BT_USART, USART_IT_RXNE) != RESET) {
        uint8_t  b    = (uint8_t)USART_ReceiveData(BT_USART);   /* 읽으면 RXNE 플래그가 자동으로 지워짐 */
        uint16_t head = s_rx_head;
        uint16_t tail = s_rx_tail;
        uint16_t next = (uint16_t)((head + 1) % RX_BUF_SIZE);
        if (next != tail) {               /* 버퍼가 가득 찼으면 새 바이트는 버림 (덮어쓰지 않음) */
            s_rx_buf[head] = b;
            s_rx_head = next;
        }
    }

    /* 오버런(ORE): 바이트를 꺼내기 전에 다음 바이트가 들어와 버린 경우.
     * SR 읽기 -> DR 읽기 순서로 지워야 하며, 안 지우면 인터럽트가 계속 걸려 프로그램이 멈춘 것처럼 됨 */
    if (USART_GetFlagStatus(BT_USART, USART_FLAG_ORE) != RESET) {
        (void)USART_ReceiveData(BT_USART);
    }
}