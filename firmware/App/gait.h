/**
 * gait.h - 한쪽 발의 잘못된 착지 판정 (내번, 외번, 뒤꿈치 강타)
 * 담당: C
 * 규칙: 여기서는 stm32 / StdPeriph 함수를 쓰지 않음.
 *       그래야 data 폴더의 CSV로 PC에서 테스트할 수 있음.
 * 좌우 쏠림은 양발 데이터가 필요해서 여기가 아니라 PC(D)에서 판정함.
 */
#ifndef GAIT_H
#define GAIT_H

#include <stdint.h>
#include "fsr.h"

void gait_init(void);

/* 20ms마다 센서 값을 하나씩 넣어줌.
 * 이번에 감지된 이벤트를 FLAG_ 비트(protocol.h)로 돌려줌. 없으면 0 */
uint8_t gait_update(const fsr_sample_t *s, uint32_t time_ms);

#endif /* GAIT_H */
