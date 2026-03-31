#include "sg90.h"

#include "stm32f1xx.h"

static TIM_HandleTypeDef *s_htim;
static uint32_t s_channel;

/**
 * 关闭 CCR 预装载，使 SetCompare 立即生效；舵机用 TIM2 时强制无重映射（CH4→PA3）。
 */
/**
 * @brief 修正舵机 PWM 相关定时器硬件配置（关闭预装载并设置重映射）。
 * @param htim 定时器句柄指针。
 * @param channel PWM 通道。
 * @return 无。
 */
static void sg90_tim_hw_fix(TIM_HandleTypeDef *htim, uint32_t channel)
{
  __HAL_RCC_AFIO_CLK_ENABLE();
  if (htim->Instance == TIM2) {
    MODIFY_REG(AFIO->MAPR, AFIO_MAPR_TIM2_REMAP, AFIO_MAPR_TIM2_REMAP_NOREMAP);
    if (channel == TIM_CHANNEL_4) {
      htim->Instance->CCMR2 &= (uint32_t)~TIM_CCMR2_OC4PE;
    }
  } else if (htim->Instance == TIM3) {
    MODIFY_REG(AFIO->MAPR, AFIO_MAPR_TIM3_REMAP, AFIO_MAPR_TIM3_REMAP_NOREMAP);
    if (channel == TIM_CHANNEL_3) {
      htim->Instance->CCMR2 &= (uint32_t)~TIM_CCMR2_OC3PE;
    } else if (channel == TIM_CHANNEL_4) {
      htim->Instance->CCMR2 &= (uint32_t)~TIM_CCMR2_OC4PE;
    }
  }
}

/** TIM 计数器频率 Hz = TIMxCLK / (PSC+1)，在 SetCompare 里换算微秒→CCR */
/**
 * @brief 计算定时器计数频率（Hz）。
 * @param htim 定时器句柄指针。
 * @return 定时器计数频率，单位 Hz。
 */
static uint32_t tim_counter_hz(const TIM_HandleTypeDef *htim)
{
  uint32_t timclk_hz;
  uint32_t cfg = RCC->CFGR;
  if (htim->Instance == TIM1) {
    timclk_hz = HAL_RCC_GetPCLK2Freq();
    if ((cfg & RCC_CFGR_PPRE2) != RCC_CFGR_PPRE2_DIV1) {
      timclk_hz *= 2U;
    }
  } else {
    timclk_hz = HAL_RCC_GetPCLK1Freq();
    if ((cfg & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1) {
      timclk_hz *= 2U;
    }
  }
  uint32_t psc = (uint32_t)htim->Instance->PSC + 1U;
  return timclk_hz / psc;
}

/**
 * @brief 将脉宽微秒值换算为 CCR 比较值。
 * @param htim 定时器句柄指针。
 * @param pulse_us 脉宽，单位微秒。
 * @return 对应的 CCR 值。
 */
static uint16_t pulse_us_to_ccr(const TIM_HandleTypeDef *htim, uint16_t pulse_us)
{
  uint64_t hz = (uint64_t)tim_counter_hz(htim);
  uint64_t ccr = ((uint64_t)pulse_us * hz + 500000ULL) / 1000000ULL;
  uint32_t arr = htim->Instance->ARR;
  if (ccr > arr) {
    ccr = arr;
  }
  return (uint16_t)ccr;
}

/**
 * @brief 将舵机角度映射为目标脉宽（us）。
 * @param angle_deg 舵机角度（0~180）。
 * @return 角度对应脉宽，单位微秒。
 */
static uint16_t sg90_pulse_us_from_angle(uint8_t angle_deg)
{
  if (angle_deg > 180U) {
    angle_deg = 180U;
  }
  uint32_t span = (uint32_t)SG90_PULSE_MAX_US - (uint32_t)SG90_PULSE_MIN_US;
  return (uint16_t)((uint32_t)SG90_PULSE_MIN_US + (span * (uint32_t)angle_deg) / 180U);
}

/**
 * @brief 初始化 SG90 驱动并绑定 PWM 定时器通道。
 * @param htim 定时器句柄指针。
 * @param channel PWM 通道。
 * @return 无。
 */
void SG90_Init(TIM_HandleTypeDef *htim, uint32_t channel)
{
  s_htim = htim;
  s_channel = channel;
  sg90_tim_hw_fix(htim, channel);
}

/**
 * @brief 启动 SG90 PWM 输出。
 * @param 无。
 * @return 无。
 */
void SG90_Start(void)
{
  if (s_htim != NULL) {
    (void)HAL_TIM_PWM_Start(s_htim, s_channel);
    SET_BIT(s_htim->Instance->CR1, TIM_CR1_CEN);
    if (s_htim->Instance == TIM2) {
      if (s_channel == TIM_CHANNEL_4) {
        SET_BIT(s_htim->Instance->CCER, TIM_CCER_CC4E);
      }
    } else if (s_htim->Instance == TIM3) {
      if (s_channel == TIM_CHANNEL_3) {
        SET_BIT(s_htim->Instance->CCER, TIM_CCER_CC3E);
      } else if (s_channel == TIM_CHANNEL_4) {
        SET_BIT(s_htim->Instance->CCER, TIM_CCER_CC4E);
      }
    }
  }
}

/**
 * @brief 设置 SG90 目标角度。
 * @param angle_deg 目标角度（0~180）。
 * @return 无。
 */
void SG90_SetAngleDeg(uint8_t angle_deg)
{
  if (s_htim == NULL) {
    return;
  }
  uint16_t us = sg90_pulse_us_from_angle(angle_deg);
  uint16_t ccr = pulse_us_to_ccr(s_htim, us);
  __HAL_TIM_SET_COMPARE(s_htim, s_channel, ccr);
}
