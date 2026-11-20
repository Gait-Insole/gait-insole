/**
- app.c - 전체 흐름 담당 (식당의 홀 매니저 역할)
- 담당: B
 *
- 직접 하드웨어를 다루지 않고, 다른 모듈의 함수를 순서대로 호출만 함.
- (예외: 20ms마다 신호를 주는 타이머 설정만 여기에 있음)
 *
- 20ms마다 하는 일:
-   fsr_read(센서 읽기) -> gait_update(이상 판정) -> 이상하면 진동
-   -> packet_build_data(패킷 만들기) -> bt_send(PC로 전송)
- 항상 하는 일:
-   bt_read_byte(PC에서 온 바이트) -> packet_parse_byte(명령 해석) -> vib_pattern(횟수 진동)
 */
#include "stm32f4xx.h"
#include "board_config.h"
#include "protocol.h"
#include "fsr.h"
#include "vib.h"
#include "button.h"
#include "bt.h"
#include "packet.h"
#include "gait.h"
#include "app.h"

/* 보드의 현재 상태. 버튼을 누를 때마다 다음 상태로 넘어감 */
typedef enum {
    APP_IDLE,        /* 대기 중. 버튼 누르면 -> 영점 보정 후 READY */
    APP_READY,       /* 보정 완료. 버튼 누르면 -> 측정 시작(RUNNING) */
    APP_RUNNING      /* 측정 + 전송 중. 버튼 누르면 -> 측정 정지(READY) */
} app_state_t;

static app_state_t       s_state = APP_IDLE;
static volatile uint8_t  s_tick;        /* 타이머 인터럽트가 20ms마다 1로 바꿔줌 */
static volatile uint32_t s_time_ms;     /* 전원 켜진 후 경과 시간(ms) */
static uint32_t          s_run_start_ms;/* 측정을 시작한 시각 (패킷 시간 = 지금 - 이 값) */
static uint8_t           s_seq;         /* 패킷 순서 번호 (0~255 반복) */
static uint8_t           s_calibrated;  /* 영점 보정을 했으면 1 */

/* 20ms마다 인터럽트가 걸리도록 타이머 설정 */
static void tick_timer_init(void)
{
    /* TODO(B): TICK_TIM(TIM2) 업데이트 인터럽트를 SAMPLE_PERIOD_MS 주기로 설정
-          클럭: TICK_TIM_CLK, NVIC: TICK_IRQn  (lec7 실습 TIM2_Configuration 참고) */
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB1PeriphClockCmd(TICK_TIM_CLK, ENABLE);

    /* 26.88MHz / (26880 * 20) = 50Hz (20ms 주기) */
    TIM_TimeBaseStructure.TIM_Prescaler = SAMPLE_PRESCALER_MS - 1;
    TIM_TimeBaseStructure.TIM_Period = SAMPLE_PERIOD_MS - 1;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TICK_TIM, &TIM_TimeBaseStructure);

    TIM_ClearITPendingBit(TICK_TIM, TIM_IT_Update);
    TIM_ITConfig(TICK_TIM, TIM_IT_Update, ENABLE);
    TIM_Cmd(TICK_TIM, ENABLE);

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    NVIC_InitStructure.NVIC_IRQChannel = TICK_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

/* 20ms 타이머 인터럽트. TICK_IRQHandler는 board_config.h에서 TIM2_IRQHandler로 바뀜.
- 인터럽트 안에서는 짧게: 플래그 지우기 -> 시간 더하기 -> s_tick = 1 만 함.
- 무거운 작업(측정, 전송)은 app_loop()에서 처리. */
void TICK_IRQHandler(void)
{
    /* TODO(B): TIM_ClearITPendingBit(TICK_TIM, TIM_IT_Update); */
    if (TIM_GetITStatus(TICK_TIM, TIM_IT_Update) != RESET) {
        TIM_ClearITPendingBit(TICK_TIM, TIM_IT_Update);
        s_time_ms += SAMPLE_PERIOD_MS;
        s_tick = 1;
    }
}

void app_init(void)
{
    fsr_init();
    vib_init();
    button_init();
    bt_init();
    gait_init();
    tick_timer_init();   /* 타이머는 맨 마지막에 켜기 (다른 준비가 끝난 뒤 측정 시작) */
}

/* 버튼이 눌렸으면 상태를 한 단계 넘김 */
static void handle_button(void)
{
    if (!button_take_press()) {
        return;              /* 안 눌렸으면 아무것도 안 함 */
    }
    switch (s_state) {
    case APP_IDLE:           /* 대기 -> 영점 보정 */
        fsr_calibrate_zero();
        s_calibrated = 1;
        s_state = APP_READY;
        break;
    case APP_READY:          /* 보정 완료 -> 측정 시작 */
        s_run_start_ms = s_time_ms;
        s_seq = 0;
        s_state = APP_RUNNING;
        break;
    case APP_RUNNING:        /* 측정 중 -> 정지 */
        s_state = APP_READY;
        break;
    }
}

/* PC에서 온 바이트를 모두 꺼내서, 진동 명령이 완성되면 진동 */
static void handle_pc_commands(void)
{
    uint8_t  b;
    pc_cmd_t cmd;
    while (bt_read_byte(&b)) {
        if (packet_parse_byte(b, &cmd) && cmd.cmd == CMD_VIBRATE) {
            //vib_pattern(cmd.duty_pct, cmd.count);       /* 좌우 쏠림 경고 (PC가 판정), count번 진동 */
            vib_pulse(cmd.duty_pct, cmd.duration_ms); //아래와 같은 에러가 나서 위 코드 주석 처리하고 임의로 수정했습니다.
            /*1.Error[Pe136]: struct "<unnamed>#117" (declared at line 13 of "C:\gait-insole\firmware\App
            \packet.h") has no field "count" C:\gait-insole\firmware\App\app.c 121*/

            /*=> pc_cmd_t가 진동 시간(duration_ms)을 넘겨주는 구조이므로, vib_pattern(..., cmd.count) 
            대신 vib_pulse(cmd.duty_pct, cmd.duration_ms)를 호출해야 packet.h의 구조체 정의와 일치하게 돼. 
            (만약 PC 명령 프로토콜이 횟수 기반으로 바뀌어서 packet.h에 count를 추가하는 쪽이 맞다면 packet.h와 
            packet.c를 수정하는 것이고, 현재 packet.h를 기준으로 한다면 app.c의 이 줄을 
            vib_pulse(cmd.duty_pct, cmd.duration_ms)로 맞추는 게 맞지.) - 라고 하네요.*/
        }
    }
}

/* 20ms마다 1번: 측정 -> 판정 -> 전송 */
static void run_one_tick(void)
{
    fsr_sample_t s;
    uint8_t      pkt[PKT_DATA_LEN];
    uint8_t      flags;

    fsr_read(&s);                          /* 1. 센서 3개 값 읽기 */
    flags = gait_update(&s, s_time_ms);    /* 2. 잘못된 착지인지 판정 */
    if (flags & (FLAG_HEEL_STRIKE | FLAG_INVERSION | FLAG_EVERSION)) {
        vib_pulse(80, 200);                /* 3. 이상하면 세기 80%로 0.2초 진동 */
                                           /* TODO(C): 이벤트마다 세기/길이 다르게 할지 결정 */
    }
    if (s_calibrated) {
        flags |= FLAG_CALIBRATED;
    }
    packet_build_data(pkt, s_seq++, s_time_ms - s_run_start_ms, &s, flags);   /* 4. 패킷 만들기 */
    bt_send(pkt, PKT_DATA_LEN);                                               /* 5. PC로 전송 */
}

void app_loop(void)
{
    handle_button();         /* 버튼은 항상 확인 */
    handle_pc_commands();    /* PC 명령도 항상 확인 */

    if (s_tick) {            /* 20ms가 지났으면 */
        s_tick = 0;
        if (s_state == APP_RUNNING) {
            run_one_tick();  /* 측정 중일 때만 측정/전송 */
        }
        vib_update();        /* 진동 시간이 끝났으면 멈추기 */
    }
}