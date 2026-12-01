/**
 * 한쪽 발의 잘못된 착지 판정 (내번, 외번, 뒤꿈치 강타)
 */
#ifndef GAIT_H
#define GAIT_H

#include <stdint.h>
#include "fsr.h"

void gait_init(void);

uint8_t gait_update(const fsr_sample_t *s, uint32_t time_ms);

#endif 
