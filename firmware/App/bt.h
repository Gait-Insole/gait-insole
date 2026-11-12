/**
 * bt.h - HC-06 블루투스 (USART로 바이트를 보내고 받기만 함, 패킷 해석은 안 함)
 * 담당: C
 */
#ifndef BT_H
#define BT_H

#include <stdint.h>

void bt_init(void);   /* USART 핀, 속도, 수신 인터럽트 초기화 */

/* data에서 len 바이트를 보냄. 다 보낼 때까지 기다림 */
void bt_send(const uint8_t *data, uint16_t len);

/* 받은 바이트 1개를 꺼냄. 있으면 *out에 넣고 1, 없으면 0 */
uint8_t bt_read_byte(uint8_t *out);

#endif /* BT_H */
