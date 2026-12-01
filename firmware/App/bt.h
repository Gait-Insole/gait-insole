/*
 * bt.h - HC-06 블루투스
 */
#ifndef BT_H
#define BT_H

#include <stdint.h>

void bt_init(void);   

void bt_send(const uint8_t *data, uint16_t len);

uint8_t bt_read_byte(uint8_t *out);

#endif
