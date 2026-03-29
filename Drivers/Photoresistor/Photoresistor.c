#include "Photoresistor.h"

#include <string.h>

LDR_Status_t LDR_Init(ADC_HandleTypeDef *hadc, LDR_Handler_t *ldr, uint32_t channel)
{
  if (ldr == NULL || hadc == NULL) {
    return LDR_ERROR;
  }
  memset(ldr, 0, sizeof(LDR_Handler_t));
  ldr->hadc = hadc;
  ldr->channel = channel;
  ldr->status = LDR_OK;
  return LDR_OK;
}

float LDR_ReadBrightnessPercent(LDR_Handler_t *ldr)
{
  if (ldr == NULL || ldr->hadc == NULL) {
    return -1.0f;
  }
  if (HAL_ADC_PollForConversion(ldr->hadc, 50) != HAL_OK) {
    ldr->status = LDR_ERROR;
    return -1.0f;
  }
  uint32_t v = 4095-HAL_ADC_GetValue(ldr->hadc);
  ldr->lux = (v / 4095.0f) * 100.0f;
  ldr->status = LDR_OK;
  return ldr->lux;
}

float LDR_GetLux(const LDR_Handler_t *ldr)
{
  if (ldr == NULL || ldr->status == LDR_ERROR) {
    return -1.0f;
  }
  return ldr->lux;
}
