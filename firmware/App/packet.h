/**
 * packet.h - 데이터 패킷 만들기 / PC 명령 패킷 해석 (하드웨어 안 건드림)
 * 담당: C
 */
#ifndef PACKET_H
#define PACKET_H

#include <stdint.h>
#include "fsr.h"
#include "protocol.h"

/* PC가 보낸 명령을 해석한 결과 */
typedef struct {
    uint8_t  cmd;          /* 명령 종류 (CMD_VIBRATE) */
    uint8_t  duty_pct;     /* 진동 세기 0~100% */
    uint8_t  count;        /* 진동 횟수 0~CMD_VIB_COUNT_MAX (0이면 정지) */
} pc_cmd_t;

/* 센서 값 등을 protocol.h 형식대로 16바이트 배열 out에 채움 */
void packet_build_data(uint8_t out[PKT_DATA_LEN], uint8_t seq, uint32_t time_ms,
                       const fsr_sample_t *s, uint8_t flags);

/* 받은 바이트를 1개씩 넣어줌. 명령 하나가 완성되고 체크섬도 맞으면 *out을 채우고 1, 아니면 0 */
uint8_t packet_parse_byte(uint8_t b, pc_cmd_t *out);

/* data[0] ~ data[len-1]을 전부 XOR 한 값 */
uint8_t packet_checksum(const uint8_t *data, uint16_t len);

#endif /* PACKET_H */
