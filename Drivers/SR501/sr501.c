#include "sr501.h"

/**
 * @brief 初始化 SR501 人体红外模块（当前版本无需额外配置）。
 * @param 无。
 * @return 无。
 */
void SR501_Init(void)
{
}

/**
 * @brief 读取 SR501 运动检测状态。
 * @param 无。
 * @return 1 表示检测到运动，0 表示未检测到。
 */
uint8_t SR501_IsMotion(void)
{
  GPIO_PinState s = HAL_GPIO_ReadPin(SR501_GPIO_Port, SR501_Pin);
  return (s == SR501_MOTION_ACTIVE_LEVEL) ? 1U : 0U;
}
