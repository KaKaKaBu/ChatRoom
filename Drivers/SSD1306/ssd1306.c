//
// Created by zhu on 2026/3/13.
//

#include "ssd1306.h"

#include <stdio.h>
#include <stdarg.h>

#include "ssd1306_font.h"
#include <string.h>

static SSD1306_t oled;
extern I2C_HandleTypeDef hi2c1;


static const uint8_t init_cmds[]={
    0xAE,0xD5,80,0xA8,0X3F,0xD3,0x00,
    0x40,0x8D,0x14,0x20,0x00,0xA1,0xC8,
    0xDA,0x12,0x81,0xEF,0xD9,0xf1,0xDB,
    0x30,0xA4,0xA6,0xAF
};


 /**
 * @brief 逐行式万能字符显示函数
 * @param x, y 起始坐标
 * @param width 字符宽度 (1206写6, 1608写8, 2412写12, 汉字写16)
 * @param height 字符高度 (12, 16, 24)
 * @param pData 字符数组首地址
 */
static void OLED_ShowGeneric(uint8_t x, uint8_t y, uint8_t width, uint8_t height, const uint8_t *pData)
{
    // 计算每一行占用了多少个字节
    uint8_t byte_per_line = (width % 8 == 0) ? (width / 8) : (width / 8 + 1);

    for (uint8_t i = 0; i < height; i++) // 遍历行
    {
        for (uint8_t j = 0; j < byte_per_line; j++) // 遍历该行的字节
        {
            uint8_t temp = pData[i * byte_per_line + j];
            for (uint8_t k = 0; k < 8; k++) // 遍历字节里的位
            {
                // 检查是否超过了字符宽度（处理12, 6这种非8倍数宽度）
                if ((j * 8 + k) < width)
                {
                    // 顺向：MSB(0x80) 在左侧
                    if (temp & (0x80 >> k))
                        SSD1306_DrawPixel(x + (j * 8) + k, y + i, 1);
                    else
                        SSD1306_DrawPixel(x + (j * 8) + k, y + i, 0);
                }
            }
        }
    }
}

/**
 * @brief 从 UTF-8 字符串读取一个 Unicode 码点。
 * @param s UTF-8 字符串当前位置指针。
 * @param count 输出：本字符占用字节数。
 * @return 解析得到的 Unicode 码点。
 */
static uint32_t Get_Unicode_From_UTF8(const char *s,uint8_t *count)
{
    uint8_t *p=(uint8_t*)s;
    if (p[0]<0x80)
    {
        *count=1;
        return p[0];
    }else if ((p[0]&0xE0)==0xE0)
    {
        *count=3;
        return ((uint32_t)(p[0]&0x0f)<<12)|((uint32_t)(p[1]&0x3f)<<6)|((uint32_t)(p[2]&0x3f));
    }
    *count =1 ;return 0;
}


/**
 * @brief 将中文 Unicode 映射到内置字库索引。
 * @param unicode Unicode 码点。
 * @return 字库索引；不存在时返回 -1。
 */
static int Chinese_UnicodeToIndex(uint32_t unicode)
{
    switch (unicode) {
        case 0x6E29U: return 0;  /* 温 */
        case 0x6E7FU: return 1;  /* 湿 */
        case 0x5EA6U: return 2;  /* 度 */
        case 0x5149U: return 3;  /* 光 */
        case 0x7167U: return 4;  /* 照 */
        case 0x5F3AU: return 5;  /* 强 */
        case 0x6709U: return 6;  /* 有 */
        case 0x65E0U: return 7;  /* 无 */
        case 0x4EBAU: return 8;  /* 人 */
        case 0x7A97U: return 9;  /* 窗 */
        case 0x6237U: return 10; /* 户 */
        case 0x5F00U: return 11; /* 开 */
        case 0x5173U: return 12; /* 关 */
        default: return -1;
    }
}

/**
 * @brief 显示单个字符（支持 ASCII 与部分中文）。
 * @param x 字符左上角 x 坐标。
 * @param y 字符左上角 y 坐标。
 * @param unicode 待显示字符的 Unicode 码点。
 * @param size 字号（12/16）。
 * @return 无。
 */
void OLED_ShowChar(uint8_t x, uint8_t y, uint32_t unicode, uint8_t size)
{
    if (size == 16U) {
        const int cidx = Chinese_UnicodeToIndex(unicode);
        if (cidx >= 0) {
            OLED_ShowGeneric(x, y, 16, 16, Chinese_1616[(unsigned)cidx]);
            return;
        }
    }
    if (unicode < 32U || unicode > 126U) {
        unicode = '?';
    }
    uint32_t idx = unicode - 32U;
    if (size == 12U) {
        OLED_ShowGeneric(x, y, 6, 12, ascii_1206[idx]);
    } else {
        OLED_ShowGeneric(x, y, 8, 16, ascii_1608[idx]);
    }
}

/**
 * @brief 初始化 SSD1306 并清屏刷新。
 * @param hi2c I2C 句柄指针。
 * @return 无。
 */
void SSD1306_Init(I2C_HandleTypeDef* hi2c)
{
    uint8_t len=sizeof(init_cmds);
    for (uint8_t i=0;i<len;i++)
    {
        HAL_I2C_Mem_Write(hi2c,SSD1306_I2C_ADDR,0x00,1,(uint8_t*)&init_cmds[i],1,10);
    }
    oled.write_idx=0;
    oled.send_idx=1;
    oled.lock=false;
    SSD1306_Clear();
    SSD1306_Update(hi2c);
}

/**
 * @brief 通过 I2C DMA 将显存刷新到 OLED。
 * @param hi2c I2C 句柄指针。
 * @return 无。
 */
void SSD1306_Update(I2C_HandleTypeDef* hi2c)
{
    if (oled.lock) return;
    oled.send_idx=oled.write_idx;
    oled.write_idx = !oled.write_idx;

    oled.lock=true;

    uint8_t pos_cmd[]={
        0x21,0x00,127,
        0x22,0,7
    };
    HAL_I2C_Mem_Write(hi2c,SSD1306_I2C_ADDR,0x00,1,pos_cmd,sizeof(pos_cmd),10);
    HAL_I2C_Mem_Write_DMA(hi2c,SSD1306_I2C_ADDR,0x40,1,oled.v_mem[oled.send_idx],SSD1306_BUFFER_SIZE);

}


/**
 * @brief I2C 内存发送完成回调，用于释放 OLED 发送锁。
 * @param hi2c 触发回调的 I2C 句柄指针。
 * @return 无。
 */
void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c->Instance==I2C1)
    {
        oled.lock=false;
    }

}

/**
 * @brief 在显存中绘制单像素点。
 * @param x 像素 x 坐标。
 * @param y 像素 y 坐标。
 * @param color 像素颜色（0 灭，非 0 亮）。
 * @return 无。
 */
void SSD1306_DrawPixel(uint8_t x, uint8_t y, uint8_t color)
{
    if (x>=SSD1306_WIDTH||y>=SSD1306_HEIGHT) return;

    uint8_t page = (y / 8);
    uint8_t bit_pos = (y % 8);
    uint32_t index=x + page * SSD1306_WIDTH;
    if (color)
    {
        oled.v_mem[oled.write_idx][index]|=(1<<bit_pos);

    }
    else
    {
        oled.v_mem[oled.write_idx][index]&= ~(1<<bit_pos);
    }
}

/**
 * @brief 清空当前写缓冲显存。
 * @param 无。
 * @return 无。
 */
void SSD1306_Clear(void)
{
    memset(oled.v_mem[oled.write_idx],0,SSD1306_BUFFER_SIZE);

}





/**
 * @brief 格式化输出字符串到 OLED（支持换行与 UTF-8 基本解析）。
 * @param x 起始 x 坐标。
 * @param y 起始 y 坐标。
 * @param size 字号（12/16）。
 * @param fmt 格式化字符串。
 * @return 无。
 */
void OLED_Printf(uint8_t x, uint8_t y, uint8_t size, const char* fmt, ...)
{
    char buffer[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    uint8_t cur_x = x;
    uint8_t cur_y = y;

    for (int i = 0; buffer[i] != '\0'; )
    {
        uint8_t step = 0;
        uint32_t unicode = Get_Unicode_From_UTF8(&buffer[i], &step);

        if (buffer[i] == '\n') {
            cur_x = x;
            cur_y += size; // 根据当前字体大小换行
            i++;
            continue;
        }

        // 检查屏幕边界，避免画出界
        if (cur_x + (unicode < 128 ? size/2 : size) > 128) {
            cur_x = x;
            cur_y += size;
        }

        if (cur_y + size > 64) break; // 超过高度停止绘制

        OLED_ShowChar(cur_x, cur_y, unicode, size);
        cur_x += (unicode < 128) ? (size / 2) : size;
        i += step;
    }

}


// void OLED_PlayGIF(uint8_t frame_idx)
// {
//     if (frame_idx >= GIF_TOTAL_FRAMES) return;
//
//     // 1. 等待上一帧 DMA 传输完成
//     if (oled.lock) return;
//
//
//     memcpy(&oled.v_mem[oled.write_idx][256], animation_frames[frame_idx], 768);
//
//
//
// }

