#include "am2302.h"

#include <string.h>

uint16_t dma_buf[AM2302_IC_BUF_SIZE];

extern TIM_HandleTypeDef htim1;
extern DMA_HandleTypeDef hdma_tim1_ch4_trig_com;
extern void delay_us(uint16_t us);

/*
 * TIM1 CH4 输入捕获：PSC=71。APB2=36MHz 时 TIM1=36MHz -> 计数频率 0.5MHz，1 计数 = 2us。
 * AM2302 每位：约 50us 低 + 高电平 26~28us(0) 或 ~70us(1)，相邻上升沿间隔约 76us(0) / 120us(1)。
 * 用 dma_buf[k+1]-dma_buf[k] 的间隔（与常见例程一致，跳过前若干同步沿）时，阈值取约 50 计数（100us）区分 0/1。
 * 若你修改了 TIM1 预分频或系统时钟，请相应调整 AM2302_BIT_THRESHOLD_TICKS。
 */
#ifndef AM2302_BIT_THRESHOLD_TICKS
#define AM2302_BIT_THRESHOLD_TICKS 50u
#endif

/**
 * @brief 配置 AM2302 数据引脚工作模式。
 * @param mode GPIO 模式（如推挽输出/输入）。
 * @return 无。
 */
static void AM2302_Pin_Mode(uint32_t mode)
{
  GPIO_InitTypeDef gpio_init = {
      .Mode = mode,
      .Pin = GPIO_PIN_11,
      .Pull = GPIO_NOPULL,
      .Speed = GPIO_SPEED_FREQ_HIGH,
  };
  HAL_GPIO_Init(GPIOA, &gpio_init);
}

/**
 * @brief 读取 AM2302 温湿度数据（温湿度均为 x10 定点值）。
 * @param data 输出结构体指针，成功时写入温湿度数据。
 * @return 0 表示成功，1 表示读取失败或校验失败。
 */
uint8_t AM2302_Read(AM2302_Data_t *data)
{
  uint8_t bytes[5];

  if (data == NULL) {
    return 1u;
  }
  memset(bytes, 0, sizeof(bytes));

  /* AM2302：主机拉低 >=1ms（常用 1~2ms），再拉高 20~40us 后释放总线 */
  AM2302_Pin_Mode(GPIO_MODE_OUTPUT_PP);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_11, GPIO_PIN_RESET);
  HAL_Delay(2);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_11, GPIO_PIN_SET);
  delay_us(30);

  AM2302_Pin_Mode(GPIO_MODE_INPUT);

  if (HAL_TIM_IC_Start_DMA(&htim1, TIM_CHANNEL_4, (uint32_t *)dma_buf, AM2302_IC_BUF_SIZE) != HAL_OK) {
    return 1u;
  }

  uint32_t t0 = HAL_GetTick();
  while (__HAL_DMA_GET_COUNTER(&hdma_tim1_ch4_trig_com) > 0u) {
    if ((HAL_GetTick() - t0) > 10u) {
      break;
    }
  }
  HAL_TIM_IC_Stop_DMA(&htim1, TIM_CHANNEL_4);

  /* 与原先 DHT11 例程相同的下标关系解码 40 位 */
  for (int i = 0; i < 40; i++) {
    uint16_t val = (uint16_t)(dma_buf[i + 2u] - dma_buf[i + 1u]);
    bytes[i / 8] <<= 1u;
    if (val > AM2302_BIT_THRESHOLD_TICKS) {
      bytes[i / 8] |= 1u;
    }
  }

  if (bytes[4] != (uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3])) {
    return 1u;
  }

  uint16_t rh = ((uint16_t)bytes[0] << 8) | bytes[1];
  int16_t tc = (int16_t)(((uint16_t)bytes[2] << 8) | bytes[3]);

  data->humidity_x10 = rh;
  data->temperature_x10 = tc;
  return 0u;
}
