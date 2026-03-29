//
// Created by zhu on 2026/3/13.
//

#ifndef INTELLIGENTENVIRONMENTALMONITORINGSYSTEM_SSD1306_H
#define INTELLIGENTENVIRONMENTALMONITORINGSYSTEM_SSD1306_H

#include "stm32f1xx_hal.h"
#include "stdbool.h"
#include "string.h"

#define SSD1306_I2C_ADDR (0x3c<<1)
#define SSD1306_WIDTH 128
#define SSD1306_HEIGHT 64
#define SSD1306_BUFFER_SIZE (SSD1306_HEIGHT*SSD1306_WIDTH/8)

typedef struct
{
    uint8_t v_mem[2][SSD1306_BUFFER_SIZE];
    uint8_t write_idx;
    uint8_t send_idx;
    volatile bool lock;
}SSD1306_t;

typedef struct {
    char index[4];       // 存放汉字字符串（UTF-8占3字节 + '\0'）
    uint8_t font_idx;    // 对应你数组中的索引
} Chip_Map_t;

void SSD1306_Init(I2C_HandleTypeDef *hi2c);
void SSD1306_Update(I2C_HandleTypeDef *hi2c);
void SSD1306_DrawPixel(uint8_t x,uint8_t y,uint8_t color);
void SSD1306_Clear(void);
void OLED_ShowChar(uint8_t x, uint8_t y, uint32_t unicode, uint8_t size);
void OLED_Printf(uint8_t x, uint8_t y, uint8_t size, const char *fmt, ...);
//void OLED_PlayGIF(uint8_t frame_idx);
#endif //INTELLIGENTENVIRONMENTALMONITORINGSYSTEM_SSD1306_H