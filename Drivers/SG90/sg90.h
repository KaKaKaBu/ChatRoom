#ifndef SG90_H
#define SG90_H

#include "stm32f1xx_hal.h"
#include <stdint.h>

/** 脉宽范围（微秒），典型 SG90：0.5ms~2.5ms 对应约 0°~180° */
#ifndef SG90_PULSE_MIN_US
#define SG90_PULSE_MIN_US 500u
#endif
#ifndef SG90_PULSE_MAX_US
#define SG90_PULSE_MAX_US 2500u
#endif

void SG90_Init(TIM_HandleTypeDef *htim, uint32_t channel);
void SG90_Start(void);
void SG90_SetAngleDeg(uint8_t angle_deg);

#endif
