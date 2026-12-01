/* gait.c 를 보드 없이 PC에서 테스트 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gait.c"   

static int      s_step_no;
static uint8_t  s_step_flags;    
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

static int feed(uint32_t t, uint16_t heel, uint16_t inner, uint16_t outer)
{
    fsr_sample_t s = { heel, inner, outer };
    uint8_t f = gait_update(&s, t);

    if (!s_was_contact && s_in_contact) {
        s_step_flags = 0;                        
    }
    s_step_flags |= f;

    if (s_was_contact && !s_in_contact) {        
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

typedef enum { W_NORMAL, W_INNER_HEAVY, W_OUTER_HEAVY, W_HEEL_STRIKE, W_STANDING, W_TAP } walk_t;

static uint16_t ramp(uint32_t t, uint32_t t0, uint32_t t1, uint32_t t2, uint32_t t3, uint16_t peak)
{   
    if (t <= t0 || t >= t3) return 0;
    if (t < t1) return (uint16_t)((uint32_t)peak * (t - t0) / (t1 - t0));
    if (t <= t2) return peak;
    return (uint16_t)((uint32_t)peak * (t3 - t) / (t3 - t2));
}

static uint32_t s_t;   

static int fake_step(walk_t w)
{
    uint32_t stance = (w == W_STANDING) ? 3000 : (w == W_TAP) ? 100 : 600;
    uint16_t heel_peak  = 200, inner_peak = 150, outer_peak = 150;
    uint32_t heel_up    = 100;                       
    int      result     = -1;

    if (w == W_INNER_HEAVY) { inner_peak = 300; outer_peak = 20;  }   /* 엄지 쪽 ~94% */
    if (w == W_OUTER_HEAVY) { inner_peak = 3;   outer_peak = 300; }   /* 엄지 쪽 ~1% */
    if (w == W_HEEL_STRIKE) { heel_peak  = 450; heel_up = 20; }

    for (uint32_t t = 0; t < stance + 400; t += 20) {
        uint16_t h, i, o;
        if (w == W_STANDING) {                      
            h = ramp(t, 0, 100, stance - 100, stance, 190);
            i = ramp(t, 0, 100, stance - 100, stance, 40);
            o = ramp(t, 0, 100, stance - 100, stance, 55);
        } else if (w == W_TAP) {                    
            h = ramp(t, 0, 40, 60, stance, 150);
            i = o = 0;
        } else {                                   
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
        { W_INNER_HEAVY, "inner 1st",   0 },                      
        { W_INNER_HEAVY, "inner 2nd",   GAIT_FLAG_INNER_HEAVY },   
        { W_NORMAL,      "normal",      0 },                       
        { W_OUTER_HEAVY, "outer 1st",   0 },
        { W_OUTER_HEAVY, "outer 2nd",   GAIT_FLAG_OUTER_HEAVY },
        { W_OUTER_HEAVY, "outer 3rd",   GAIT_FLAG_OUTER_HEAVY },  
        { W_HEEL_STRIKE, "heel_strike", GAIT_HEEL_STRIKE_ENABLE ? FLAG_HEEL_STRIKE : 0 },  
        { W_INNER_HEAVY, "inner 1st",   0 },
        { W_TAP,         "tap",         0 },                       
        { W_INNER_HEAVY, "inner 2nd",   GAIT_FLAG_INNER_HEAVY },
        { W_STANDING,    "standing 3s", 0 },                       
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
            if (buf[0] != foot) continue;          
        }
        csv_field(line, c_heel, buf, sizeof buf);
        if (!buf[0]) continue;                        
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