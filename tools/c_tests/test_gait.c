/**
 * test_gait.c - gait.c 를 보드 없이 PC에서 테스트 (담당: C)
 *
 * 저장소 루트에서 컴파일 (gait.c를 이 파일이 직접 include 하므로 따로 넣지 않음):
 *   gcc -std=c99 -Wall -I firmware/App tools/c_tests/test_gait.c -o test_gait
 *   (뒤꿈치 강타를 켠 상태로 테스트: 위 명령에 -DGAIT_HEEL_STRIKE_ENABLE=1 추가)
 *
 * 사용법
 *   ./test_gait                       가짜 걸음(정상/내번/외번/강타/서 있기/툭 건드림)으로 판정 확인
 *   ./test_gait 녹화.csv [L|R]         GaitVisualizer가 저장한 CSV를 넣어서 걸음별 숫자 표 출력
 *                                     (L/R: 그 발 데이터만. 기본 L)
 *
 * 걸음별 표의 숫자를 정상 걸음 vs 이상한 걸음끼리 비교해서 gait.c 맨 위 기준값을 정하면 됨
 *   heel_peak : 닿은 직후 뒤꿈치 최고값          -> GAIT_HEEL_PEAK_MIN
 *   heel_rise : 닿은 직후 20ms 최대 증가량       -> GAIT_HEEL_RISE_MAX
 *   inner%    : 걸음 동안 엄지 쪽 비율           -> GAIT_INNER_HEAVY_PCT (안쪽 쏠림, 큼) / GAIT_OUTER_HEAVY_PCT (바깥쪽 쏠림, 작음)
 *   (안쪽/바깥쪽 쏠림은 GAIT_CONSEC_STEPS 걸음 연속일 때만 flag가 나옴)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gait.c"   /* static 변수(s_step 등)를 읽어서 걸음별 숫자를 출력하려고 직접 포함 */

/* ---------------- 걸음별 출력 ---------------- */
static int      s_step_no;
static uint8_t  s_step_flags;     /* 이번 걸음 동안 나온 flag 전부 */
static uint8_t  s_was_contact;

static void flag_text(uint8_t f, char *buf)
{
    buf[0] = '\0';
    if (f & FLAG_HEEL_STRIKE) strcat(buf, "HEEL ");
    if (f & FLAG_INVERSION)   strcat(buf, "INV ");
    if (f & FLAG_EVERSION)    strcat(buf, "EVE ");
    if (!buf[0])              strcpy(buf, "-");
}

static void print_header(void)
{
    printf("step  start_ms  stance_ms  heel_peak  heel_rise  fore_n  inner%%  flags\n");
    printf("----  --------  ---------  ---------  ---------  ------  ------  -----\n");
}

/* 샘플 1개 넣기. 걸음이 끝나면 한 줄 출력하고 그 걸음의 flag를 돌려줌 (안 끝났으면 -1) */
static int feed(uint32_t t, uint16_t heel, uint16_t inner, uint16_t outer)
{
    fsr_sample_t s = { heel, inner, outer };
    uint8_t f = gait_update(&s, t);

    if (!s_was_contact && s_in_contact) {
        s_step_flags = 0;                          /* 새 걸음 시작 */
    }
    s_step_flags |= f;

    if (s_was_contact && !s_in_contact) {          /* 걸음 끝 */
        char buf[32];
        flag_text(s_step_flags, buf);
        s_step_no++;
        printf("%4d  %8lu  %9lu  %9u  %9u  %6u  %5u%%  %s\n",
               s_step_no, (unsigned long)s_step.start_ms, (unsigned long)(t - s_step.start_ms),
               s_step.heel_peak, s_step.heel_rise_max, s_step.fore_samples,
               step_inner_pct(), buf);
        s_was_contact = s_in_contact;
        return s_step_flags;
    }
    s_was_contact = s_in_contact;
    return -1;
}

/* ---------------- 가짜 걸음 ---------------- */
typedef enum { W_NORMAL, W_INNER_HEAVY, W_OUTER_HEAVY, W_HEEL_STRIKE, W_STANDING, W_TAP } walk_t;

static uint16_t ramp(uint32_t t, uint32_t t0, uint32_t t1, uint32_t t2, uint32_t t3, uint16_t peak)
{   /* t0~t1 올라감, t1~t2 유지, t2~t3 내려감 */
    if (t <= t0 || t >= t3) return 0;
    if (t < t1) return (uint16_t)((uint32_t)peak * (t - t0) / (t1 - t0));
    if (t <= t2) return peak;
    return (uint16_t)((uint32_t)peak * (t3 - t) / (t3 - t2));
}

static uint32_t s_t;   /* 가짜 데이터의 현재 시각 */

/* 한 걸음(입각기 + 유각기 400ms)을 20ms 간격으로 넣고, 그 걸음의 flag를 돌려줌 */
static int fake_step(walk_t w)
{
    uint32_t stance = (w == W_STANDING) ? 3000 : (w == W_TAP) ? 100 : 600;
    /* 값 크기는 A의 보행 측정(슬리퍼, 220옴)에 맞춤: 걸을 때 뒤꿈치 ~200, 평소 엄지 쪽 비율 ~50% */
    uint16_t heel_peak  = 200, inner_peak = 150, outer_peak = 150;
    uint32_t heel_up    = 100;                       /* 0 -> 최고값까지 걸리는 시간 */
    int      result     = -1;

    if (w == W_INNER_HEAVY) { inner_peak = 300; outer_peak = 20;  }   /* 엄지 쪽 ~94% */
    if (w == W_OUTER_HEAVY) { inner_peak = 3;   outer_peak = 300; }   /* 엄지 쪽 ~1% */
    if (w == W_HEEL_STRIKE) { heel_peak  = 450; heel_up = 20; }

    for (uint32_t t = 0; t < stance + 400; t += 20) {
        uint16_t h, i, o;
        if (w == W_STANDING) {                       /* 가만히 서 있음 (엄지 쪽 많이) */
            h = ramp(t, 0, 100, stance - 100, stance, 190);
            i = ramp(t, 0, 100, stance - 100, stance, 40);
            o = ramp(t, 0, 100, stance - 100, stance, 55);
        } else if (w == W_TAP) {                     /* 살짝 툭 */
            h = ramp(t, 0, 40, 60, stance, 150);
            i = o = 0;
        } else {                                     /* 뒤꿈치 -> 앞꿈치 순서로 실림 */
            h = ramp(t, 0, heel_up, heel_up, 350, heel_peak);
            i = ramp(t, 150, 400, 400, stance, inner_peak);
            o = ramp(t, 150, 400, 400, stance, outer_peak);
        }
        int r = feed(s_t + t, h, i, o);
        if (r >= 0) result = r;
    }
    s_t += stance + 400;
    return result;
}

static int run_fake(void)
{
    struct { walk_t w; const char *name; uint8_t expect; } plan[] = {
        { W_NORMAL,      "normal",      0 },
        { W_NORMAL,      "normal",      0 },
        { W_INNER_HEAVY, "inner 1st",   0 },                       /* 1걸음만으로는 안 울림 */
        { W_INNER_HEAVY, "inner 2nd",   GAIT_FLAG_INNER_HEAVY },   /* 2걸음 연속 -> 알림 */
        { W_NORMAL,      "normal",      0 },                       /* 연속 끊김 */
        { W_OUTER_HEAVY, "outer 1st",   0 },
        { W_OUTER_HEAVY, "outer 2nd",   GAIT_FLAG_OUTER_HEAVY },
        { W_OUTER_HEAVY, "outer 3rd",   GAIT_FLAG_OUTER_HEAVY },   /* 계속 쏠리면 계속 알림 */
        { W_HEEL_STRIKE, "heel_strike", GAIT_HEEL_STRIKE_ENABLE ? FLAG_HEEL_STRIKE : 0 },   /* 켜져 있으면 1걸음에 바로 */
        { W_INNER_HEAVY, "inner 1st",   0 },
        { W_TAP,         "tap",         0 },                       /* 툭 건드림은 연속을 안 끊음 */
        { W_INNER_HEAVY, "inner 2nd",   GAIT_FLAG_INNER_HEAVY },
        { W_STANDING,    "standing 3s", 0 },                       /* 서 있기는 연속을 끊음 */
        { W_INNER_HEAVY, "inner 1st",   0 },
        { W_NORMAL,      "normal",      0 },
    };
    int n = (int)(sizeof plan / sizeof plan[0]);
    int fail = 0;
    int got[32];

    printf("== fake walk ==\n");
    print_header();
    for (int k = 0; k < n; k++) {
        got[k] = fake_step(plan[k].w);
    }

    printf("\n== check ==\n");
    for (int k = 0; k < n; k++) {
        char want[32], have[32];
        flag_text(plan[k].expect, want);
        flag_text(got[k] < 0 ? 0 : (uint8_t)got[k], have);
        int ok = (got[k] == plan[k].expect);
        printf("%-4s step %d %-12s expect %-6s got %s\n", ok ? "ok" : "FAIL", k + 1, plan[k].name, want, have);
        if (!ok) fail++;
    }
    printf(fail ? "\n%d FAILED\n" : "\nALL PASSED\n", fail);
    return fail ? 1 : 0;
}

/* ---------------- CSV (GaitVisualizer 저장 파일) ---------------- */
/* 쉼표로 나눈 칸 중 idx번째를 out에 복사 (빈 칸도 칸으로 셈) */
static int csv_field(const char *line, int idx, char *out, int size)
{
    int col = 0, n = 0;
    for (const char *p = line; ; p++) {
        if (*p == ',' || *p == '\0' || *p == '\n' || *p == '\r') {
            if (col == idx) { out[n] = '\0'; return 1; }
            if (*p != ',') break;
            col++;
            n = 0;
        } else if (col == idx && n < size - 1 && *p != '"') {
            out[n++] = *p;
        }
    }
    out[0] = '\0';
    return 0;
}

static int csv_find(const char *header, const char *name)
{
    char buf[64];
    for (int i = 0; i < 64; i++) {
        if (!csv_field(header, i, buf, sizeof buf)) return -1;
        if (strcmp(buf, name) == 0) return i;
    }
    return -1;
}

static int run_csv(const char *path, char foot)
{
    FILE *fp = fopen(path, "r");
    char  line[1024], buf[64];
    int   c_time, c_heel, c_inner, c_outer, c_foot;
    long  rows = 0;

    if (!fp) { printf("cannot open %s\n", path); return 1; }
    if (!fgets(line, sizeof line, fp)) { printf("empty file\n"); fclose(fp); return 1; }

    if (strncmp(line, "\xEF\xBB\xBF", 3) == 0) memmove(line, line + 3, strlen(line + 3) + 1);   /* BOM 제거 */
    c_time  = csv_find(line, "time_ms");
    c_heel  = csv_find(line, "heel");
    c_inner = csv_find(line, "inner");
    c_outer = csv_find(line, "outer");
    c_foot  = csv_find(line, "foot");
    if (c_time < 0 || c_heel < 0 || c_inner < 0 || c_outer < 0) {
        printf("need columns: time_ms, heel, inner, outer\n");
        fclose(fp);
        return 1;
    }

    printf("== %s (foot %c) ==\n", path, foot);
    print_header();
    while (fgets(line, sizeof line, fp)) {
        unsigned long t;
        unsigned h, i, o;
        if (c_foot >= 0) {
            csv_field(line, c_foot, buf, sizeof buf);
            if (buf[0] != foot) continue;            /* 다른 발 */
        }
        csv_field(line, c_heel, buf, sizeof buf);
        if (!buf[0]) continue;                        /* 진동 명령 행 등 센서 값이 빈 행 */
        h = (unsigned)atoi(buf);
        csv_field(line, c_inner, buf, sizeof buf); i = (unsigned)atoi(buf);
        csv_field(line, c_outer, buf, sizeof buf); o = (unsigned)atoi(buf);
        csv_field(line, c_time,  buf, sizeof buf); t = strtoul(buf, NULL, 10);
        feed((uint32_t)t, (uint16_t)h, (uint16_t)i, (uint16_t)o);
        rows++;
    }
    fclose(fp);
    printf("\n%ld samples, %d steps\n", rows, s_step_no);
    return 0;
}

int main(int argc, char **argv)
{
    gait_init();
    if (argc >= 2) {
        return run_csv(argv[1], (argc >= 3) ? argv[2][0] : 'L');
    }
    return run_fake();
}