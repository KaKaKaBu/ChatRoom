#include "ld2410c.h"

/**
 * @brief 初始化 LD2410C 存在检测模块（当前版本无需额外配置）。
 * @param 无。
 * @return 无。
 */
void LD2410C_Init(void)
{
}

/**
 * @brief 读取 LD2410C 人体存在状态。
 * @param 无。
 * @return 1 表示有人存在，0 表示无人存在。
 */
uint8_t LD2410C_IsPresent(void)
{
  GPIO_PinState s = HAL_GPIO_ReadPin(LD2410C_GPIO_Port, LD2410C_Pin);
  return (s == LD2410C_PRESENCE_ACTIVE_LEVEL) ? 1U : 0U;
}
