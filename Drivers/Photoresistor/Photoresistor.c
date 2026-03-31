#include "Photoresistor.h"

#include <string.h>

/**
 * @brief 初始化光敏电阻驱动句柄。
 * @param hadc ADC 句柄指针。
 * @param ldr 光敏驱动句柄指针。
 * @param channel ADC 通道号。
 * @return 初始化结果状态码。
 */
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

/**
 * @brief 读取当前光照强度百分比（0~100）。
 * @param ldr 光敏驱动句柄指针。
 * @return 光照百分比；失败返回 -1.0f。
 */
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

/**
 * @brief 获取最近一次缓存的光照百分比结果。
 * @param ldr 光敏驱动句柄指针。
 * @return 光照百分比；句柄无效或状态错误时返回 -1.0f。
 */
float LDR_GetLux(const LDR_Handler_t *ldr)
{
  if (ldr == NULL || ldr->status == LDR_ERROR) {
    return -1.0f;
  }
  return ldr->lux;
}
