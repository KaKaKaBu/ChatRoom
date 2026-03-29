#include "sr501.h"

void SR501_Init(void)
{
}

uint8_t SR501_IsMotion(void)
{
  GPIO_PinState s = HAL_GPIO_ReadPin(SR501_GPIO_Port, SR501_Pin);
  return (s == SR501_MOTION_ACTIVE_LEVEL) ? 1U : 0U;
}
