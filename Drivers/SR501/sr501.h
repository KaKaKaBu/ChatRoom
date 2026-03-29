#ifndef SR501_H
#define SR501_H

#include "main.h"
#include <stdint.h>

#ifndef SR501_MOTION_ACTIVE_LEVEL
#define SR501_MOTION_ACTIVE_LEVEL GPIO_PIN_SET
#endif

void SR501_Init(void);
uint8_t SR501_IsMotion(void);

#endif
