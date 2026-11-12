/**
 * app_config.h - 하드웨어와 상관없는 설정값 (순수 C)
 * 담당: B
 *
 * stm32 헤더를 include하지 않음 -> gait.c, packet.c 처럼 PC에서도 테스트하는 파일이 써도 됨.
 * 핀/타이머 같은 하드웨어 설정은 board_config.h 에 있음.
 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* ---- 어느 발 보드인지: 'L'(왼발) 또는 'R'(오른발) ---- */
/* 오른발용으로 빌드할 때는 이 한 줄만 'R'로 바꾸면 됨 */
#define FOOT_ID             'L'

/* ---- 측정 주기 ---- */
#define SAMPLE_PERIOD_MS    20      /* 20ms마다 1번 측정 = 초당 50번(50Hz) */

/* ---- 블루투스 ---- */
#define BT_BAUDRATE         115200  /* 통신 속도. HC-06도 AT 명령으로 같은 값으로 맞춰야 함 */

/* HC-06 모듈 설정 (확정 2026-11-12, AT 명령으로 모듈 자체에 저장하는 값. 코드에서 쓰지는 않음)
 *   이름: 왼발 GAIT_L / 오른발 GAIT_R
 *   PIN : 1234 (기본값 유지)
 *   속도: 115200 (위 BT_BAUDRATE와 같아야 함) */

#endif /* APP_CONFIG_H */
