#include "sg90.h"

#include "stm32f1xx.h"

static TIM_HandleTypeDef *s_htim;
static uint32_t s_channel;

/**
 * 关闭 CCR 预装载，使 SetCompare 立即生效；舵机用 TIM2 时强制无重映射（CH4→PA3）。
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

static uint16_t sg90_pulse_us_from_angle(uint8_t angle_deg)
{
  if (angle_deg > 180U) {
    angle_deg = 180U;
  }
  uint32_t span = (uint32_t)SG90_PULSE_MAX_US - (uint32_t)SG90_PULSE_MIN_US;
  return (uint16_t)((uint32_t)SG90_PULSE_MIN_US + (span * (uint32_t)angle_deg) / 180U);
}

void SG90_Init(TIM_HandleTypeDef *htim, uint32_t channel)
{
  s_htim = htim;
  s_channel = channel;
  sg90_tim_hw_fix(htim, channel);
}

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

void SG90_SetAngleDeg(uint8_t angle_deg)
{
  if (s_htim == NULL) {
    return;
  }
  uint16_t us = sg90_pulse_us_from_angle(angle_deg);
  uint16_t ccr = pulse_us_to_ccr(s_htim, us);
  __HAL_TIM_SET_COMPARE(s_htim, s_channel, ccr);
}
