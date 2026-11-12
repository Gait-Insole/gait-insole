/**
 * packet.c - 패킷 만들기 / 해석
 * 담당: C
 * 순수 C 코드: stm32 헤더를 include하지 않음 -> PC에서도 컴파일해서 테스트 가능
 */
#include "app_config.h"   /* FOOT_ID (stm32 헤더 없는 순수 C 설정) */
#include "packet.h"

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
    /* TODO(C): 헤더(AA 55), FOOT_ID, seq, 시간(4바이트, 작은 자리부터),
     *          센서 3개(각 2바이트, 작은 자리부터), flags 채우기
     *          마지막 바이트 = packet_checksum(&out[2], 13) */
    (void)out;
    (void)seq;
    (void)time_ms;
    (void)s;
    (void)flags;
}

uint8_t packet_parse_byte(uint8_t b, pc_cmd_t *out)
{
    /* TODO(C): 상태 머신으로 순서대로 기다리기: AA -> 56 -> 명령코드 -> 세기 -> 시간 -> 체크섬
     *          중간에 틀린 바이트가 오면 처음(AA 기다리기)으로 돌아감
     *          시간 바이트는 10ms 단위 -> out->duration_ms = 값 * 10 */
    (void)b;
    (void)out;
    return 0;
}
