/**
 * protocol.h - 보드와 PC가 주고받는 패킷 형식 (양쪽이 지켜야 하는 약속)
 * 담당: C (바꾸려면 B, C, D 세 명 합의 필요)
 *
 * PC 쪽 pc_visualizer/gaitProtocol.m (MATLAB) 과 값이 항상 같아야 함. 하나를 바꾸면 둘 다 바꿀 것.
 * (pc_visualizer/protocol.py 는 예전 Python 버전으로, 참고용으로만 남아 있고 갱신하지 않음)
 * 자세한 규격: docs/project-plan.md 4장
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H

/* ---- 보드 -> PC 데이터 패킷 (16바이트, 초당 50번) ---- */
#define PKT_HEADER0         0xAA    /* 패킷 시작 표시 1번째 바이트 */
#define PKT_HEADER_DATA     0x55    /* 시작 표시 2번째 바이트: "데이터 패킷"이라는 뜻 */
#define PKT_DATA_LEN        16      /* 패킷 전체 길이 */

/* 각 값이 패킷의 몇 번째 바이트에 들어가는지 (0부터 셈) */
#define PKT_OFS_FOOT        2   /* 'L' 또는 'R' (어느 발인지) */
#define PKT_OFS_SEQ         3   /* 순서 번호 0~255 반복. PC가 빠진 패킷을 찾는 데 사용 */
#define PKT_OFS_TIME        4   /* 측정 시작 후 경과 시간(ms), 4바이트, 작은 자리부터 저장(little endian) */
#define PKT_OFS_ADC         8   /* 센서 3개 값, 각 2바이트 (뒤꿈치, 엄지 쪽, 새끼 쪽 순서) */
#define PKT_OFS_FLAGS       14  /* 감지된 이벤트 (아래 FLAG_ 비트) */
#define PKT_OFS_CSUM        15  /* 체크섬: 2~14번 바이트를 전부 XOR 한 값. 전송 중 깨졌는지 확인용 */

/* 14번 바이트(Flags)의 각 비트 의미. 여러 개가 동시에 1일 수 있음 */
#define FLAG_HEEL_STRIKE    (1u << 0)   /* 뒤꿈치를 너무 세게 디딤 */
#define FLAG_INVERSION      (1u << 1)   /* 발이 안쪽으로 꺾임 */
#define FLAG_EVERSION       (1u << 2)   /* 발이 바깥쪽으로 꺾임 */
#define FLAG_CALIBRATED     (1u << 3)   /* 영점 보정이 끝난 상태 */

/* ---- PC -> 보드 명령 패킷 (좌우 쏠림 진동 명령) ----
 * AA 56 | 명령코드 | 세기(0~100%) | 횟수 | 체크섬(2~4번 바이트 XOR)
 * 진동 1회 켜짐 시간과 쉬는 간격은 패킷에 없음 -> 보드에 고정 (app_config.h, 담당 B) */
#define PKT_HEADER_CMD      0x56    /* 시작 표시 2번째 바이트: "명령 패킷"이라는 뜻 */
#define PKT_CMD_LEN         6       /* AA 56 명령코드 세기 횟수 체크섬 */
#define CMD_VIBRATE         0x01    /* 명령코드: 진동 */
#define CMD_VIB_COUNT_MAX   5       /* 횟수 최대값. 더 크면 보드가 이 값으로 자름. 0이면 진동 즉시 정지 */

#endif /* PROTOCOL_H */
