/* 착지 판정 알고리즘 */
#include "protocol.h"
#include "gait.h"

/* ================= 판정 기준값 ================= */
#ifndef GAIT_HEEL_STRIKE_ENABLE
#define GAIT_HEEL_STRIKE_ENABLE 1
#endif

#define GAIT_CONTACT_MIN        100     /* 센서 3개 합이 이 값 이상 -> 발이 닿음 */
#define GAIT_RELEASE_MAX        50      /* 센서 3개 합이 이 값 이하 -> 발이 떨어짐 (흔들림 방지로 CONTACT_MIN보다 낮게) */
#define GAIT_HEEL_WINDOW_MS     100     /* 발이 닿은 뒤 이 시간 안에서만 뒤꿈치 강타를 봄 */
#define GAIT_HEEL_PEAK_MIN      350     /* 강타 조건1 */
#define GAIT_HEEL_RISE_MAX      200     /* 강타 조건2 */
#define GAIT_FOREFOOT_MIN       100     /* 엄지+새끼 합이 이 값 이상인 순간만 비율 계산에 넣음*/
#define GAIT_INNER_HEAVY_PCT    80      /* 엄지 쪽 비율이 이 % 이상 -> 안쪽(엄지 쪽) 쏠림 */
#define GAIT_OUTER_HEAVY_PCT    10      /* 엄지 쪽 비율이 이 % 이하 -> 바깥쪽(새끼 쪽) 쏠림 */
#define GAIT_CONSEC_STEPS       2       /* 같은 쪽 쏠림이 이만큼 연속이어야 알림 */
#define GAIT_MIN_RATIO_SAMPLES  3       /* 앞꿈치 샘플이 이보다 적으면 비율 판정 안 함 */
#define GAIT_MIN_STANCE_MS      200     /* 이보다 짧게 닿은 건 걸음이 아님 */
#define GAIT_MAX_STANCE_MS      2000    /* 이보다 오래 닿아 있으면 걷기가 아니라 서 있기 -> 쏠림 판정 안 함 */


#define GAIT_FLAG_INNER_HEAVY   FLAG_EVERSION
#define GAIT_FLAG_OUTER_HEAVY   FLAG_INVERSION

typedef struct {
    uint32_t start_ms;        /* 발이 닿은 시각 */
    uint16_t heel_peak;       /* 강타 판정 구간의 뒤꿈치 최고값 */
    uint16_t heel_rise_max;   /* 강타 판정 구간의 20ms 최대 증가량 */
    uint32_t inner_sum;       /* 앞꿈치가 실린 동안 엄지 쪽 값의 합 */
    uint32_t outer_sum;       /* 앞꿈치가 실린 동안 새끼 쪽 값의 합 */
    uint16_t fore_samples;    /* 위 합에 들어간 샘플 수 */
    uint8_t  heel_flagged;    /* 이번 걸음에 강타를 이미 알렸으면 1 */
} gait_step_t;

static fsr_sample_t s_prev;         /* 바로 전(20ms 전) 값. 변화량 계산용 */
static uint8_t      s_in_contact;   /* 1 = 발이 땅에 닿아 있음(입각기), 0 = 떠 있음(유각기) */
static gait_step_t  s_step;         /* 지금(또는 방금 끝난) 걸음의 기록 */
static uint8_t      s_lean_flag;    /* 직전 걸음들의 쏠림 방향 (GAIT_FLAG_... 또는 0) */
static uint8_t      s_lean_count;   /* 그 방향 쏠림이 몇 걸음 연속인지 */

static void step_start(uint32_t time_ms)
{
    s_step.start_ms      = time_ms;
    s_step.heel_peak     = 0;
    s_step.heel_rise_max = 0;
    s_step.inner_sum     = 0;
    s_step.outer_sum     = 0;
    s_step.fore_samples  = 0;
    s_step.heel_flagged  = 0;
}

static uint8_t step_inner_pct(void)
{
    uint32_t total = s_step.inner_sum + s_step.outer_sum;
    if (total == 0) {
        return 50;
    }
    return (uint8_t)((s_step.inner_sum * 100u + total / 2u) / total);   
}

static uint8_t judge_lean(uint32_t time_ms)
{
    uint32_t stance_ms = time_ms - s_step.start_ms;
    uint8_t  inner_pct;
    uint8_t  lean = 0;

    if (stance_ms < GAIT_MIN_STANCE_MS) {
        return 0;                             
    }
    if (stance_ms <= GAIT_MAX_STANCE_MS && s_step.fore_samples >= GAIT_MIN_RATIO_SAMPLES) {
        inner_pct = step_inner_pct();
        if (inner_pct >= GAIT_INNER_HEAVY_PCT) {
            lean = GAIT_FLAG_INNER_HEAVY;      
        } else if (inner_pct <= GAIT_OUTER_HEAVY_PCT) {
            lean = GAIT_FLAG_OUTER_HEAVY;     
        }
    }
    

    if (lean == 0) {
        s_lean_flag  = 0;
        s_lean_count = 0;
        return 0;
    }
    if (lean == s_lean_flag) {
        if (s_lean_count < 0xFFu) {
            s_lean_count++;
        }
    } else {
        s_lean_flag  = lean;                  
        s_lean_count = 1;
    }
    return (s_lean_count >= GAIT_CONSEC_STEPS) ? lean : 0;
}

void gait_init(void)
{
    s_prev.heel = s_prev.inner = s_prev.outer = 0;
    s_in_contact = 0;
    s_lean_flag  = 0;
    s_lean_count = 0;
    step_start(0);
}

uint8_t gait_update(const fsr_sample_t *s, uint32_t time_ms)
{
    uint8_t  flags = 0;
    uint32_t total = (uint32_t)s->heel + s->inner + s->outer;

    /* 1. 발이 닿았는지 / 떨어졌는지 */
    if (!s_in_contact) {
        if (total >= GAIT_CONTACT_MIN) {
            s_in_contact = 1;                 
            step_start(time_ms);
        }
    } else if (total <= GAIT_RELEASE_MAX) {
        s_in_contact = 0;                      
        flags |= judge_lean(time_ms);
    }

    if (s_in_contact) {
        /* 2. 뒤꿈치 강타 */
        if ((uint32_t)(time_ms - s_step.start_ms) <= GAIT_HEEL_WINDOW_MS) {
            int32_t rise = (int32_t)s->heel - (int32_t)s_prev.heel;
            if (s->heel > s_step.heel_peak) {
                s_step.heel_peak = s->heel;
            }
            if (rise > (int32_t)s_step.heel_rise_max) {
                s_step.heel_rise_max = (uint16_t)rise;
            }
#if GAIT_HEEL_STRIKE_ENABLE
            if (!s_step.heel_flagged &&
                s_step.heel_peak >= GAIT_HEEL_PEAK_MIN &&
                s_step.heel_rise_max >= GAIT_HEEL_RISE_MAX) {
                s_step.heel_flagged = 1;      
                flags |= FLAG_HEEL_STRIKE;
            }
#endif
        }

        /* 3. 쏠림 판정용 */
        if ((uint32_t)s->inner + s->outer >= GAIT_FOREFOOT_MIN && s_step.fore_samples < 0xFFFFu) {
            s_step.inner_sum += s->inner;
            s_step.outer_sum += s->outer;
            s_step.fore_samples++;
        }
    }

    s_prev = *s;   
    return flags;
}