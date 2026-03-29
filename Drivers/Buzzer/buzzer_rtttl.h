#ifndef BUZZER_RTTTL_H
#define BUZZER_RTTTL_H

#include "stm32f1xx_hal.h"
#include <stdint.h>

void Buzzer_Init(TIM_HandleTypeDef *htim);
void Buzzer_Mute(void);
void Buzzer_SetToneHz(uint16_t hz);
void Buzzer_PlayRtttl(const char *rtttl);

void Buzzer_RtttlAppend(const uint8_t *data, uint16_t len);
void Buzzer_RtttlClear(void);
const char *Buzzer_RtttlGetBuffer(void);

#endif
