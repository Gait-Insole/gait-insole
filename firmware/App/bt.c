/**
 * bt.c - HC-06 블루투스 송수신
 * 담당: C
 *
 * 받은 바이트는 인터럽트가 링버퍼(원형 배열)에 넣어두고,
 * app.c가 bt_read_byte()로 하나씩 꺼내 감. (우체통에 편지가 쌓이고 나중에 꺼내 읽는 구조)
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
    /* TODO(C): BT_TX_PIN/BT_RX_PIN을 BT_GPIO_AF로, BT_USART를 BT_BAUDRATE 속도로,
     *          수신(RXNE) 인터럽트 + NVIC에 BT_IRQn 활성화 (lec9 USART 참고) */
}

void bt_send(const uint8_t *data, uint16_t len)
{
    /* TODO(C): 바이트마다 TXE(송신 준비) 플래그 기다렸다가 데이터 레지스터에 쓰기 */
    (void)data;
    (void)len;
}

uint8_t bt_read_byte(uint8_t *out)
{
    if (s_rx_tail == s_rx_head) {
        return 0;                                    /* 비어 있음 */
    }
    *out = s_rx_buf[s_rx_tail];
    s_rx_tail = (uint16_t)((s_rx_tail + 1) % RX_BUF_SIZE);   /* 끝에 도달하면 0으로 돌아감 */
    return 1;
}

/* 블루투스 수신 인터럽트. BT_IRQHandler는 board_config.h에서 USART1_IRQHandler로 바뀜.
 * TODO(C): 수신(RXNE)이 오면: s_rx_buf[s_rx_head] = 받은 값; s_rx_head를 1 증가 (끝이면 0으로) */
void BT_IRQHandler(void)
{
}
