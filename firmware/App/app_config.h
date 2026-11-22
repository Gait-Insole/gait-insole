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

/* ---- 진동 패턴 (PC 명령의 "횟수"로 울릴 때 1회 길이 / 쉬는 간격) ----
 * SAMPLE_PERIOD_MS(20ms)의 배수로 정할 것 (아니면 20ms 단위로 올림됨). 예: 횟수 3 -> 켜짐-꺼짐-켜짐-꺼짐-켜짐 = 1000ms
 * TODO(B): 진동 모듈로 직접 느껴보고 값 확정 */
#define VIB_ON_MS           160     /* 1회 진동 켜짐 시간 (B가 정한 150 -> 20ms 배수로 맞춤, 실제 동작은 같음) */
#define VIB_OFF_MS          160     /* 진동 사이 쉬는 시간 */

/* ---- 블루투스 ---- */
#define BT_BAUDRATE         115200  /* 통신 속도. HC-06도 AT 명령으로 같은 값으로 맞춰야 함 */

/* HC-06 모듈 설정 (확정 2026-11-12, AT 명령으로 모듈 자체에 저장하는 값. 코드에서 쓰지는 않음)
 *   이름: 왼발 GAIT_L / 오른발 GAIT_R
 *   PIN : 1234 (기본값 유지)
 *   속도: 115200 (위 BT_BAUDRATE와 같아야 함) */

#endif /* APP_CONFIG_H */
