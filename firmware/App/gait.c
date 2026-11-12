/**
 * gait.c - 착지 판정 알고리즘
 * 담당: C
 * 순수 C 코드: stm32 헤더를 include하지 않음
 */
#include "protocol.h"
#include "gait.h"

/* 판정 기준값 - 실제 보행 데이터로 조정할 것 (근거 데이터는 data/에 저장) */
#define GAIT_CONTACT_MIN        200     /* TODO(C): 이 값보다 크면 "발이 땅에 닿음(입각기)" */
#define GAIT_HEEL_RISE_MAX      0       /* TODO(C): 뒤꿈치 값이 20ms 사이에 이만큼 넘게 오르면 강타 */
#define GAIT_INOUT_RATIO_PCT    0       /* TODO(C): 안쪽/바깥쪽 비율이 이 %를 넘으면 내번/외번 */

static fsr_sample_t s_prev;   /* 바로 전(20ms 전) 값. 변화량 계산용 */

void gait_init(void)
{
    s_prev.heel = s_prev.inner = s_prev.outer = 0;
}

uint8_t gait_update(const fsr_sample_t *s, uint32_t time_ms)
{
    uint8_t flags = 0;
    (void)time_ms;

    /* TODO(C): 발이 땅에 닿았는지(입각기) / 떠 있는지(유각기) 구분
     * TODO(C): 뒤꿈치 값이 너무 빨리 오르면 -> FLAG_HEEL_STRIKE
     * TODO(C): 엄지 쪽(inner)과 새끼 쪽(outer) 비율 비교 -> FLAG_INVERSION / FLAG_EVERSION */

    s_prev = *s;   /* 다음 호출 때 비교하려고 지금 값을 저장 */
    return flags;
}
