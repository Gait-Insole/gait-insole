/**
 * gait.c - 착지 판정 알고리즘
 * 담당: C
 * 순수 C 코드: stm32 헤더를 include하지 않음
 *   테스트: tools/c_tests/test_gait.c (가짜 걸음 또는 녹화 CSV를 넣어서 판정 결과 확인)
 *
 * 한 걸음 = 발이 닿음(입각기 시작) -> ... -> 발이 떨어짐(입각기 끝, 유각기 시작)
 *   - 뒤꿈치 강타: 발이 닿은 직후 GAIT_HEEL_WINDOW_MS 안에서 판정 -> 바로 FLAG_HEEL_STRIKE
 *   - 내번/외번 : 발이 떨어지는 순간, 이번 걸음 동안 모은 엄지 쪽/새끼 쪽 압력 비율로 판정
 *   - 각 판정은 한 걸음에 한 번만 (20ms마다 진동이 계속 울리지 않게)
 *
 * 방향 정의 (팀 합의 필요)
 *   내번(INVERSION) = 발이 안쪽으로 꺾여 새끼 쪽(바깥 날)으로 디딤 -> outer 비율이 큼
 *   외번(EVERSION)  = 발이 바깥쪽으로 꺾여 엄지 쪽(안쪽 날)으로 디딤 -> inner 비율이 큼
 */
#include "protocol.h"
#include "gait.h"

/* ================= 판정 기준값 (1차 임시값) =================
 * 근거: A 측정 (분압 저항 220옴, 2026-11-18, docs/hardware.md, data/calibration/fsr_calibration.csv)
 *   값 범위가 작음: 발 뗌 0 / 양발 서기 뒤꿈치 ~300 / 한 발 서기 ~450 / 40kg에서도 ~513
 *   종이 발 자세 측정 (센서 3개):            뒤꿈치  엄지 쪽  새끼 쪽   새끼 쪽 비율
 *     양발로 서기                              286     239      54        18%
 *     한 발로 서기                             157     537     208        28%
 *     안쪽으로 기울기 (외번 쪽)                401     637       1         0%
 *     바깥쪽으로 기울기 (내번 쪽)              237       4     192        98%
 *     까치발                                     1     224     290        56%
 *   -> 정상 자세도 새끼 쪽 비율이 낮음(18~28%). 그래서 내번/외번 기준을 따로 둠
 * TODO(C): 보행 데이터(data/recordings/)로 다시 맞추고 근거를 data/에 기록 */
#define GAIT_CONTACT_MIN        80      /* 센서 3개 합이 이 값 이상 -> 발이 닿음 (2kg ~ 60, 양발 서기 합 ~580) */
#define GAIT_RELEASE_MAX        40      /* 센서 3개 합이 이 값 이하 -> 발이 떨어짐 (흔들림 방지로 CONTACT_MIN보다 낮게) */
#define GAIT_HEEL_WINDOW_MS     100     /* 발이 닿은 뒤 이 시간 안에서만 뒤꿈치 강타를 봄 */
#define GAIT_HEEL_PEAK_MIN      450     /* 강타 조건1: 뒤꿈치 최고값 (한 발 서기 수준 이상. 값이 ~520에서 거의 안 오르므로 보조 조건) */
#define GAIT_HEEL_RISE_MAX      250     /* 강타 조건2: 20ms 사이 뒤꿈치 증가량 (추측값, 50Hz 보행 데이터로 꼭 확인) */
#define GAIT_FOREFOOT_MIN       100     /* 엄지+새끼 합이 이 값 이상인 순간만 비율 계산에 넣음 (앞꿈치가 실린 때) */
#define GAIT_INV_OUTER_PCT_MIN  70      /* 새끼 쪽 비율이 이 % 이상 -> 내번 (바깥 기울기 98%, 정상 18~28%, 까치발 56%) */
#define GAIT_EVE_OUTER_PCT_MAX  8       /* 새끼 쪽 비율이 이 % 이하 -> 외번 (안쪽 기울기 0%, 정상 18~28%) */
#define GAIT_MIN_RATIO_SAMPLES  3       /* 앞꿈치 샘플이 이보다 적으면 비율 판정 안 함 */
#define GAIT_MIN_STANCE_MS      200     /* 이보다 짧게 닿은 건 걸음이 아님 (툭 건드림) */
#define GAIT_MAX_STANCE_MS      2000    /* 이보다 오래 닿아 있으면 걷기가 아니라 서 있기 -> 내번/외번 판정 안 함 */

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

/* 이번 걸음에서 새끼 쪽이 차지한 비율 (0~100%). 앞꿈치 데이터가 없으면 50 */
static uint8_t step_outer_pct(void)
{
    uint32_t total = s_step.inner_sum + s_step.outer_sum;
    if (total == 0) {
        return 50;
    }
    return (uint8_t)((s_step.outer_sum * 100u + total / 2u) / total);   /* 반올림 */
}

/* 발이 떨어지는 순간 호출: 이번 걸음이 내번/외번이었는지 */
static uint8_t judge_inout(uint32_t time_ms)
{
    uint32_t stance_ms = time_ms - s_step.start_ms;
    uint8_t  outer_pct;

    if (stance_ms < GAIT_MIN_STANCE_MS || stance_ms > GAIT_MAX_STANCE_MS) {
        return 0;                              /* 툭 건드림이거나 그냥 서 있던 것 */
    }
    if (s_step.fore_samples < GAIT_MIN_RATIO_SAMPLES) {
        return 0;                              /* 앞꿈치가 거의 안 실림 -> 판단할 근거 부족 */
    }

    outer_pct = step_outer_pct();
    if (outer_pct >= GAIT_INV_OUTER_PCT_MIN) {
        return FLAG_INVERSION;                 /* 새끼 쪽(바깥 날)으로 디딤 */
    }
    if (outer_pct <= GAIT_EVE_OUTER_PCT_MAX) {
        return FLAG_EVERSION;                  /* 엄지 쪽(안쪽 날)으로 디딤 */
    }
    return 0;
}

void gait_init(void)
{
    s_prev.heel = s_prev.inner = s_prev.outer = 0;
    s_in_contact = 0;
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
        flags |= judge_inout(time_ms);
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
            if (!s_step.heel_flagged &&
                s_step.heel_peak >= GAIT_HEEL_PEAK_MIN &&
                s_step.heel_rise_max >= GAIT_HEEL_RISE_MAX) {
                s_step.heel_flagged = 1;       /* 한 걸음에 한 번만 */
                flags |= FLAG_HEEL_STRIKE;
            }
        }

        /* 3. 내번/외번용: 앞꿈치가 실린 순간의 엄지 쪽/새끼 쪽 값을 모아 둠 */
        if ((uint32_t)s->inner + s->outer >= GAIT_FOREFOOT_MIN && s_step.fore_samples < 0xFFFFu) {
            s_step.inner_sum += s->inner;
            s_step.outer_sum += s->outer;
            s_step.fore_samples++;
        }
    }

    s_prev = *s;   /* 다음 호출 때 비교하려고 지금 값을 저장 */
    return flags;
}