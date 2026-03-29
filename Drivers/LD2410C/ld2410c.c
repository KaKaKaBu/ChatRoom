#include "ld2410c.h"

void LD2410C_Init(void)
{
}

uint8_t LD2410C_IsPresent(void)
{
  GPIO_PinState s = HAL_GPIO_ReadPin(LD2410C_GPIO_Port, LD2410C_Pin);
  return (s == LD2410C_PRESENCE_ACTIVE_LEVEL) ? 1U : 0U;
}
