/**
 * packet.c - 패킷 만들기 / 해석
 * 담당: C
 * 순수 C 코드: stm32 헤더를 include하지 않음 -> PC에서도 컴파일해서 테스트 가능
 *   테스트: tools/c_tests/test_packet.c  (gcc로 컴파일하는 방법은 그 파일 맨 위에 있음)
 *
 * 패킷 형식은 protocol.h / pc_visualizer/gaitProtocol.m 기준 (project-plan.md 4장)
 */
#include "app_config.h"   /* FOOT_ID (stm32 헤더 없는 순수 C 설정) */
#include "packet.h"

/* PC -> 보드 명령 패킷 안의 위치: AA 56 | 명령코드 | 세기 | 횟수 | 체크섬 */
#define PKT_CMD_OFS_CODE    2
#define PKT_CMD_OFS_DUTY    3
#define PKT_CMD_OFS_COUNT   4
#define PKT_CMD_OFS_CSUM    5

static uint8_t s_cmd_buf[PKT_CMD_LEN];   /* 명령 패킷을 모으는 공간 */
static uint8_t s_cmd_idx;                /* 지금까지 모은 바이트 수 (0이면 AA를 기다리는 중) */

/* 숫자를 작은 자리부터(little endian) 바이트로 쪼개 넣기 */
static void put_u16le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
}

static void put_u32le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

uint8_t packet_checksum(const uint8_t *data, uint16_t len)
{
    uint8_t x = 0;
    for (uint16_t i = 0; i < len; i++) {
        x ^= data[i];
    }
    return x;
}

void packet_build_data(uint8_t out[PKT_DATA_LEN], uint8_t seq, uint32_t time_ms,
                       const fsr_sample_t *s, uint8_t flags)
{
    out[0]             = PKT_HEADER0;        /* AA */
    out[1]             = PKT_HEADER_DATA;    /* 55 */
    out[PKT_OFS_FOOT]  = (uint8_t)FOOT_ID;   /* 'L' / 'R' */
    out[PKT_OFS_SEQ]   = seq;
    put_u32le(&out[PKT_OFS_TIME], time_ms);
    put_u16le(&out[PKT_OFS_ADC + 0], s->heel);
    put_u16le(&out[PKT_OFS_ADC + 2], s->inner);
    put_u16le(&out[PKT_OFS_ADC + 4], s->outer);
    out[PKT_OFS_FLAGS] = flags;
    /* 체크섬 = 2~14번 바이트(13개) XOR. 헤더 2바이트는 제외 */
    out[PKT_OFS_CSUM]  = packet_checksum(&out[PKT_OFS_FOOT], PKT_OFS_CSUM - PKT_OFS_FOOT);
}

uint8_t packet_parse_byte(uint8_t b, pc_cmd_t *out)
{
    /* 상태 0: AA 기다리기 */
    if (s_cmd_idx == 0) {
        if (b == PKT_HEADER0) {
            s_cmd_buf[s_cmd_idx++] = b;
        }
        return 0;
    }

    /* 상태 1: 56 기다리기 */
    if (s_cmd_idx == 1) {
        if (b == PKT_HEADER_CMD) {
            s_cmd_buf[s_cmd_idx++] = b;
        } else if (b != PKT_HEADER0) {
            s_cmd_idx = 0;            /* 틀린 바이트 -> 처음부터 */
        }
        /* b == AA 이면: "AA AA 56 ..."처럼 온 경우라 방금 AA를 새 시작으로 보고 상태 1 유지 */
        return 0;
    }

    /* 상태 2~5: 명령코드, 세기, 횟수, 체크섬을 차례로 모음 */
    s_cmd_buf[s_cmd_idx++] = b;
    if (s_cmd_idx < PKT_CMD_LEN) {
        return 0;
    }

    s_cmd_idx = 0;                    /* 6바이트 다 모였으니 다음 패킷은 처음부터 */
    if (packet_checksum(&s_cmd_buf[PKT_CMD_OFS_CODE], 3) != s_cmd_buf[PKT_CMD_OFS_CSUM]) {
        return 0;                     /* 전송 중 깨짐 -> 버림 */
    }

    out->cmd         = s_cmd_buf[PKT_CMD_OFS_CODE];
    out->duty_pct    = (s_cmd_buf[PKT_CMD_OFS_DUTY] > 100) ? 100 : s_cmd_buf[PKT_CMD_OFS_DUTY];
    out->count       = (s_cmd_buf[PKT_CMD_OFS_COUNT] > CMD_VIB_COUNT_MAX)
                       ? CMD_VIB_COUNT_MAX : s_cmd_buf[PKT_CMD_OFS_COUNT];
    return 1;
}