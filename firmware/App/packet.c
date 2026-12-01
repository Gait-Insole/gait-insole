/**
 * 패킷 만들기 / 해석
 */
#include "app_config.h"   
#include "packet.h"

#define PKT_CMD_OFS_CODE    2
#define PKT_CMD_OFS_DUTY    3
#define PKT_CMD_OFS_COUNT   4
#define PKT_CMD_OFS_CSUM    5

static uint8_t s_cmd_buf[PKT_CMD_LEN];   
static uint8_t s_cmd_idx;               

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
    out[0]             = PKT_HEADER0;        
    out[1]             = PKT_HEADER_DATA;   
    out[PKT_OFS_FOOT]  = (uint8_t)FOOT_ID;   
    out[PKT_OFS_SEQ]   = seq;
    put_u32le(&out[PKT_OFS_TIME], time_ms);
    put_u16le(&out[PKT_OFS_ADC + 0], s->heel);
    put_u16le(&out[PKT_OFS_ADC + 2], s->inner);
    put_u16le(&out[PKT_OFS_ADC + 4], s->outer);
    out[PKT_OFS_FLAGS] = flags;
    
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
            s_cmd_idx = 0;            
        }
        return 0;
    }

    /* 상태 2~5: 명령코드, 세기, 횟수, 체크섬을 차례로 모음 */
    s_cmd_buf[s_cmd_idx++] = b;
    if (s_cmd_idx < PKT_CMD_LEN) {
        return 0;
    }

    s_cmd_idx = 0;                    
    if (packet_checksum(&s_cmd_buf[PKT_CMD_OFS_CODE], 3) != s_cmd_buf[PKT_CMD_OFS_CSUM]) {
        return 0;                     
    }

    out->cmd         = s_cmd_buf[PKT_CMD_OFS_CODE];
    out->duty_pct    = (s_cmd_buf[PKT_CMD_OFS_DUTY] > 100) ? 100 : s_cmd_buf[PKT_CMD_OFS_DUTY];
    out->count       = (s_cmd_buf[PKT_CMD_OFS_COUNT] > CMD_VIB_COUNT_MAX)
                       ? CMD_VIB_COUNT_MAX : s_cmd_buf[PKT_CMD_OFS_COUNT];
    return 1;
}