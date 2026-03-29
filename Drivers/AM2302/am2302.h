#ifndef AM2302_H
#define AM2302_H

#include "main.h"
#include <stdint.h>

/** IC DMA 缓冲区：40 数据位 + 起始/响应边沿余量 */
#define AM2302_IC_BUF_SIZE 42

/**
 * AM2302（DHT22 协议）：湿度、温度为定点数，单位为 0.1（×10）
 * 例：temperature_x10=235 -> 23.5°C；humidity_x10=652 -> 65.2%RH
 */
typedef struct {
  int16_t temperature_x10;
  uint16_t humidity_x10;
} AM2302_Data_t;

uint8_t AM2302_Read(AM2302_Data_t *data);

#endif
