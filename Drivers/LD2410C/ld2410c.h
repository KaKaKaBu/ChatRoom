#ifndef LD2410C_H
#define LD2410C_H

#include "main.h"
#include <stdint.h>

#ifndef LD2410C_PRESENCE_ACTIVE_LEVEL
#define LD2410C_PRESENCE_ACTIVE_LEVEL GPIO_PIN_SET
#endif

void LD2410C_Init(void);
uint8_t LD2410C_IsPresent(void);

#endif
