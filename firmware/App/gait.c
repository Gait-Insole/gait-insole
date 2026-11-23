/**
 * gait.c - 착지 판정 알고리즘
 * 담당: C
 * 순수 C 코드: stm32 헤더를 include하지 않음
 *   테스트: tools/c_tests/test_gait.c (가짜 걸음 또는 녹화 CSV를 넣어서 판정 결과 확인)
 *
 * 한 걸음 = 발이 닿음(입각기 시작) -> ... -> 발이 떨어짐(입각기 끝, 유각기 시작)
 *   - 뒤꿈치 강타: 발이 닿은 직후 GAIT_HEEL_WINDOW_MS 안에서 판정 -> 바로 FLAG_HEEL_STRIKE
 *                  (지금은 GAIT_HEEL_STRIKE_ENABLE 0 으로 꺼 둠. 기준값 확정 후 켤 것)
 *   - 안쪽/바깥쪽 쏠림: 발이 떨어지는 순간, 이번 걸음 동안 모은 엄지 쪽 비율로 판정
 *                      같은 쪽 쏠림이 GAIT_CONSEC_STEPS 걸음 연속일 때만 알림 (튀는 걸음 1개로 울리지 않게)
 *   - 각 판정은 한 걸음에 한 번만 (20ms마다 진동이 계속 울리지 않게)
 *
 * 엄지 쪽 비율 = 엄지 쪽 / (엄지 쪽 + 새끼 쪽) x 100  (A의 docs/hardware.md 와 같은 정의)
 *   엄지 쪽(안쪽 날)으로 쏠림 -> 비율이 큼,  새끼 쪽(바깥 날)으로 쏠림 -> 비율이 작음
 *   어느 쪽을 FLAG_INVERSION / FLAG_EVERSION 으로 보낼지는 아래 GAIT_FLAG_INNER_HEAVY / OUTER_HEAVY 두 줄에서 정함
 */
#include "protocol.h"
#include "gait.h"

/* ================= 판정 기준값 (2차, A 보행 측정 반영) =================
 * 근거: docs/hardware.md, data/calibration/walk_snapshots.csv (왼발, 슬리퍼, 220옴, 2026-11-22)
 *   3초 간격 스냅샷 중 엄지+새끼 >= 100 인 순간의 엄지 쪽 비율
 *     평소 걷기          15 ~ 69%  (18개)
 *     안쪽으로 걷기      61 ~ 98%  (8개 중 7개가 88% 이상)
 *     바깥쪽으로 걷기     0 ~ 3%   (11개)
 *     가만히 서 있기     38 ~ 42%
 *   -> 안쪽 쏠림 80% 이상, 바깥쪽 쏠림 10% 이하 (A 제안과 같음)
 *   발 닿음: A 제안 센서 3개 합 100 (걸을 때 무게 실린 순간 합 최소 ~60, 중앙값 ~370)
 * TODO(C): 뒤꿈치 강타는 3초 스냅샷으로는 알 수 없음 -> 50Hz 녹화(D의 GaitVisualizer CSV)로 확정 */
/* 뒤꿈치 강타 판정 스위치: 1 = 켜기, 0 = 끄기
 *   아래 HEEL 기준값이 아직 추측값(3초 스냅샷으로는 착지 순간을 볼 수 없음)이라 일단 끔.
 *   0이어도 강타 관련 값은 계속 계산함 (test_gait.c 표에 heel_peak / heel_rise 로 나옴) -> 50Hz 녹화로 기준을 정한 뒤 1로 */
#ifndef GAIT_HEEL_STRIKE_ENABLE
#define GAIT_HEEL_STRIKE_ENABLE 0
#endif

#define GAIT_CONTACT_MIN        100     /* 센서 3개 합이 이 값 이상 -> 발이 닿음 */
#define GAIT_RELEASE_MAX        50      /* 센서 3개 합이 이 값 이하 -> 발이 떨어짐 (흔들림 방지로 CONTACT_MIN보다 낮게) */
#define GAIT_HEEL_WINDOW_MS     100     /* 발이 닿은 뒤 이 시간 안에서만 뒤꿈치 강타를 봄 */
#define GAIT_HEEL_PEAK_MIN      350     /* 강타 조건1: 뒤꿈치 최고값 (걸을 때 뒤꿈치 중앙값 ~190, 한 발 서기 ~450). 추측값 */
#define GAIT_HEEL_RISE_MAX      200     /* 강타 조건2: 20ms 사이 뒤꿈치 증가량. 추측값, 50Hz 녹화로 꼭 확인 */
#define GAIT_FOREFOOT_MIN       100     /* 엄지+새끼 합이 이 값 이상인 순간만 비율 계산에 넣음 (A 제안) */
#define GAIT_INNER_HEAVY_PCT    80      /* 엄지 쪽 비율이 이 % 이상 -> 안쪽(엄지 쪽) 쏠림 */
#define GAIT_OUTER_HEAVY_PCT    10      /* 엄지 쪽 비율이 이 % 이하 -> 바깥쪽(새끼 쪽) 쏠림 */
#define GAIT_CONSEC_STEPS       2       /* 같은 쪽 쏠림이 이만큼 연속이어야 알림 (A 제안: 연속 판정) */
#define GAIT_MIN_RATIO_SAMPLES  3       /* 앞꿈치 샘플이 이보다 적으면 비율 판정 안 함 */
#define GAIT_MIN_STANCE_MS      200     /* 이보다 짧게 닿은 건 걸음이 아님 (툭 건드림) */
#define GAIT_MAX_STANCE_MS      2000    /* 이보다 오래 닿아 있으면 걷기가 아니라 서 있기 -> 쏠림 판정 안 함 */

/* 쏠림 방향 -> 보낼 flag. 팀에서 정한 이름에 맞춰 이 두 줄만 바꾸면 됨
 *   지금: 해부학 용어 기준 (내번 = 발바닥이 안쪽을 향해 새끼 쪽으로 디딤)
 *   protocol.h 주석 "발이 안쪽으로 꺾임 = INVERSION" 기준으로 하려면 두 값을 서로 바꿀 것 */
#define GAIT_FLAG_INNER_HEAVY   FLAG_EVERSION
#define GAIT_FLAG_OUTER_HEAVY   FLAG_INVERSION

/* 이번 걸음 동안 모은 값. 발이 새로 닿을 때 초기화 */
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

/* 이번 걸음의 엄지 쪽 비율 (0~100%). 앞꿈치 데이터가 없으면 50 */
static uint8_t step_inner_pct(void)
{
    uint32_t total = s_step.inner_sum + s_step.outer_sum;
    if (total == 0) {
        return 50;
    }
    return (uint8_t)((s_step.inner_sum * 100u + total / 2u) / total);   /* 반올림 */
}

/* 발이 떨어지는 순간 호출: 이번 걸음이 어느 쪽으로 쏠렸는지 -> 연속이면 flag */
static uint8_t judge_lean(uint32_t time_ms)
{
    uint32_t stance_ms = time_ms - s_step.start_ms;
    uint8_t  inner_pct;
    uint8_t  lean = 0;

    if (stance_ms < GAIT_MIN_STANCE_MS) {
        return 0;                              /* 툭 건드림 -> 걸음으로 안 셈 (연속 기록도 그대로) */
    }
    if (stance_ms <= GAIT_MAX_STANCE_MS && s_step.fore_samples >= GAIT_MIN_RATIO_SAMPLES) {
        inner_pct = step_inner_pct();
        if (inner_pct >= GAIT_INNER_HEAVY_PCT) {
            lean = GAIT_FLAG_INNER_HEAVY;      /* 엄지 쪽(안쪽 날)으로 디딤 */
        } else if (inner_pct <= GAIT_OUTER_HEAVY_PCT) {
            lean = GAIT_FLAG_OUTER_HEAVY;      /* 새끼 쪽(바깥 날)으로 디딤 */
        }
    }
    /* 서 있기, 앞꿈치가 거의 안 실린 걸음, 정상 걸음 -> lean = 0 -> 연속 기록 끊김 */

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
        s_lean_flag  = lean;                   /* 방향이 바뀌면 1부터 다시 셈 */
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

    /* 1. 발이 닿았는지 / 떨어졌는지 (두 기준값 사이에서는 상태 유지) */
    if (!s_in_contact) {
        if (total >= GAIT_CONTACT_MIN) {
            s_in_contact = 1;                  /* 발이 막 닿음 -> 새 걸음 시작 */
            step_start(time_ms);
        }
    } else if (total <= GAIT_RELEASE_MAX) {
        s_in_contact = 0;                      /* 발이 막 떨어짐 -> 이번 걸음 판정 */
        flags |= judge_lean(time_ms);
    }

    if (s_in_contact) {
        /* 2. 뒤꿈치 강타: 닿은 직후 짧은 구간에서 최고값과 상승 속도를 봄 */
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
                s_step.heel_flagged = 1;       /* 한 걸음에 한 번만 */
                flags |= FLAG_HEEL_STRIKE;
            }
#endif
        }

        /* 3. 쏠림 판정용: 앞꿈치가 실린 순간의 엄지 쪽/새끼 쪽 값을 모아 둠 */
        if ((uint32_t)s->inner + s->outer >= GAIT_FOREFOOT_MIN && s_step.fore_samples < 0xFFFFu) {
            s_step.inner_sum += s->inner;
            s_step.outer_sum += s->outer;
            s_step.fore_samples++;
        }
    }

    s_prev = *s;   /* 다음 호출 때 비교하려고 지금 값을 저장 */
    return flags;
}