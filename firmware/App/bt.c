/**
 * bt.c - HC-06 블루투스 송수신
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "bt.h"

#define RX_BUF_SIZE 64

static volatile uint8_t  s_rx_buf[RX_BUF_SIZE]; 
static volatile uint16_t s_rx_head;   
static volatile uint16_t s_rx_tail;   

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
    gpio.GPIO_PuPd  = GPIO_PuPd_UP;      
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BT_GPIO_PORT, &gpio);

    /* 3. USART: BT_BAUDRATE, 8비트, 정지 비트 1, 패리티 없음, 흐름 제어 없음 */
    usart.USART_BaudRate            = BT_BAUDRATE;
    usart.USART_WordLength          = USART_WordLength_8b;
    usart.USART_StopBits            = USART_StopBits_1;
    usart.USART_Parity              = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(BT_USART, &usart);        

    /* 4. 수신(RXNE) 인터럽트 켜기 + NVIC 등록*/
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
        }
        USART_SendData(BT_USART, data[i]);
    }
    while (USART_GetFlagStatus(BT_USART, USART_FLAG_TC) == RESET) {
    }
}

uint8_t bt_read_byte(uint8_t *out)
{
    uint16_t tail = s_rx_tail;
    uint16_t head = s_rx_head;

    if (tail == head) {
        return 0;                                 
    }
    *out = s_rx_buf[tail];
    s_rx_tail = (uint16_t)((tail + 1) % RX_BUF_SIZE);   
    return 1;
}

/* 블루투스 수신 인터럽트.*/
void BT_IRQHandler(void)
{
    if (USART_GetITStatus(BT_USART, USART_IT_RXNE) != RESET) {
        uint8_t  b    = (uint8_t)USART_ReceiveData(BT_USART);
        uint16_t head = s_rx_head;
        uint16_t tail = s_rx_tail;
        uint16_t next = (uint16_t)((head + 1) % RX_BUF_SIZE);
        if (next != tail) {           
            s_rx_buf[head] = b;
            s_rx_head = next;
        }
    }

    
    if (USART_GetFlagStatus(BT_USART, USART_FLAG_ORE) != RESET) {
        (void)USART_ReceiveData(BT_USART);
    }
}