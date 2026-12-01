/**
 * 데이터 패킷 만들기 / PC 명령 패킷 해석
 */
#ifndef PACKET_H
#define PACKET_H

#include <stdint.h>
#include "fsr.h"
#include "protocol.h"

typedef struct {
    uint8_t  cmd;          /* 명령 종류 (CMD_VIBRATE) */
    uint8_t  duty_pct;     /* 진동 세기 0~100% */
    uint8_t  count;        /* 진동 횟수 0~CMD_VIB_COUNT_MAX (0이면 정지) */
} pc_cmd_t;

void packet_build_data(uint8_t out[PKT_DATA_LEN], uint8_t seq, uint32_t time_ms,
                       const fsr_sample_t *s, uint8_t flags);

uint8_t packet_parse_byte(uint8_t b, pc_cmd_t *out);

uint8_t packet_checksum(const uint8_t *data, uint16_t len);

#endif
