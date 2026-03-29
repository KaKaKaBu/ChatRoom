#ifndef INTELLIGENTENVIRONMENTALMONITORINGSYSTEM_PHOTORESISTOR_H
#define INTELLIGENTENVIRONMENTALMONITORINGSYSTEM_PHOTORESISTOR_H

#include "main.h"

typedef enum {
  LDR_OK = 0x00,
  LDR_ERROR = 0x01,
  LDR_BUSY = 0x02,
  LDR_TIMEOUT = 0x03
} LDR_Status_t;

typedef struct {
  ADC_HandleTypeDef *hadc;
  uint32_t channel;
  float lux;
  LDR_Status_t status;
} LDR_Handler_t;

LDR_Status_t LDR_Init(ADC_HandleTypeDef *hadc, LDR_Handler_t *ldr, uint32_t channel);
float LDR_ReadBrightnessPercent(LDR_Handler_t *ldr);
float LDR_GetLux(const LDR_Handler_t *ldr);

#endif
