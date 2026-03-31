/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ssd1306.h"
#include "am2302.h"
#include "sr501.h"
#include "ld2410c.h"
#include "Photoresistor.h"
#include "sg90.h"
#include "buzzer_rtttl.h"
#include "usart_proto.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define TEMP_THRESHOLD_C 28
#define TEMP_THRESHOLD_X10 ((TEMP_THRESHOLD_C) * 10)
/** PA12 按下：两声短促提示（RTTTL） */
#define PA12_BEEP_RTTTL "Kb:d=32,o=5,b=240: c6,c6"
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
extern I2C_HandleTypeDef hi2c1;
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim4;
extern ADC_HandleTypeDef hadc1;

static LDR_Handler_t s_ldr;
static volatile uint8_t s_btn_toggle;
static volatile uint8_t s_pa12_beep_req;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void delay_us(uint16_t us);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief 微秒级阻塞延时（基于 TIM4 计数器）。
 * @param us 延时时长，单位为微秒。
 * @return 无。
 */
void delay_us(uint16_t us)
{
  __HAL_TIM_SET_COUNTER(&htim4, 0);
  HAL_TIM_Base_Start(&htim4);
  while (__HAL_TIM_GET_COUNTER(&htim4) < (uint32_t)us) {
  }
  HAL_TIM_Base_Stop(&htim4);
}

/**
 * @brief GPIO 外部中断回调，处理用户按键翻转与蜂鸣提示请求。
 * @param GPIO_Pin 触发中断的 GPIO 引脚号。
 * @return 无。
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  static uint32_t last_pa12_ms;
  uint32_t t = HAL_GetTick();

  if (GPIO_Pin != USER_BTN_Pin) {
    return;
  }
  if (last_pa12_ms != 0U && (t - last_pa12_ms) < 40U) {
    return;
  }
  last_pa12_ms = t;
  s_btn_toggle ^= 1U;
  s_pa12_beep_req = 1U;
}

/* USER CODE END 0 */

/**
  * @brief 应用程序入口，完成外设初始化并执行主循环业务逻辑。
  * @param 无。
  * @return 程序返回码（嵌入式场景通常不返回）。
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2C1_Init();
  MX_TIM1_Init();
  MX_ADC1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  MX_TIM4_Init();
  /* USER CODE BEGIN 2 */
  SR501_Init();
  LD2410C_Init();
  LDR_Init(&hadc1, &s_ldr, ADC_CHANNEL_4);
  SSD1306_Init(&hi2c1);
  HAL_ADC_Start(&hadc1);
  SG90_Init(&htim2, TIM_CHANNEL_4);
  SG90_Start();
  SG90_SetAngleDeg(0);
  Buzzer_Init(&htim3);
  /* 上电可取消注释试听 RTTTL：Buzzer_PlayRtttl("Beep:d=4,o=5,b=200: c,e,g"); */
  g_proto_temp_threshold_x10 = (int16_t)TEMP_THRESHOLD_X10;
  g_proto_ldr_threshold_pct = 30u;
  g_proto_servo_manual = 0u;
  g_proto_servo_manual_angle = 0u;
  s_btn_toggle = 0;
  s_pa12_beep_req = 0U;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    AM2302_Data_t dht = {0};
    (void)AM2302_Read(&dht);

    float lux_pct = LDR_ReadBrightnessPercent(&s_ldr);
    if (lux_pct < 0.0f) {
      lux_pct = 0.0f;
    }

    uint8_t presence = (LD2410C_IsPresent() != 0U);

    /*
     * 温度决定“基准角”：高于阈值为 180°，否则为 0°。
     * 按键在“基准”与“反向”之间切换：常温下按一次到 180°再按回 0°；
     * 高温默认 180°时，再按可转到 0°（否则仅 OR 逻辑时高温下 PWM 不变，舵机看起来不动）。
     * 串口可切换手动模式，直接设定角度。
     */
    uint8_t temp_hot = (dht.temperature_x10 > g_proto_temp_threshold_x10) ? 1U : 0U;
    uint8_t servo_angle;
    if (g_proto_servo_manual != 0U) {
      servo_angle = g_proto_servo_manual_angle;
    } else {
      uint8_t base_deg = temp_hot ? 180U : 0U;
      servo_angle = s_btn_toggle ? (uint8_t)(180U - base_deg) : base_deg;
    }
    SG90_SetAngleDeg(servo_angle);

    if (s_pa12_beep_req != 0U) {
      s_pa12_beep_req = 0U;
      Buzzer_PlayRtttl(PA12_BEEP_RTTTL);
    }

    if (lux_pct >= (float)g_proto_ldr_threshold_pct) {
      HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin, GPIO_PIN_RESET);
      HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, GPIO_PIN_RESET);
    } else if (presence) {
      HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin, GPIO_PIN_SET);
      HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, GPIO_PIN_RESET);
    } else {
      HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin, GPIO_PIN_RESET);
      HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, GPIO_PIN_SET);
    }

    SSD1306_Clear();
    {
      int16_t tx = dht.temperature_x10;
      int t_whole = (int)(tx / 10);
      int rem = (int)(tx % 10);
      int t_frac = rem < 0 ? -rem : rem;
      uint16_t hx = dht.humidity_x10;
      int h_whole = (int)(hx / 10u);
      int h_frac = (int)(hx % 10u);
      OLED_Printf(0, 0, 16, "温度: %d.%d度 \n湿度: %d.%d%%", t_whole, t_frac, h_whole, h_frac);
    }
    //OLED_Printf(0, 16, 16, "窗%d 温%d 开%d", (int)servo_angle, (int)temp_hot, (int)s_btn_toggle);
    OLED_Printf(0, 32, 16, "%s人, 窗户:%s", presence ? "有" : "无",servo_angle ? "开" : "关");
    OLED_Printf(0, 48, 16, "光照: %d%%", (int)(lux_pct + 0.5f));
    SSD1306_Update(&hi2c1);

    {
      uint8_t ldr_pct_u8 = (uint8_t)(lux_pct + 0.5f);
      if (ldr_pct_u8 > 100u) {
        ldr_pct_u8 = 100u;
      }
      usart_proto_tick_telemetry(dht.temperature_x10, dht.humidity_x10, presence, servo_angle, temp_hot,
                                 s_btn_toggle, g_proto_servo_manual, g_proto_temp_threshold_x10,
                                 g_proto_ldr_threshold_pct, ldr_pct_u8, 500u);
    }

    if (usart_proto_consume_rtttl_play() != 0U) {
      Buzzer_PlayRtttl(Buzzer_RtttlGetBuffer());
    }

    HAL_Delay(150);
    /* USER CODE END 3 */
  }
}

/**
  * @brief 配置系统时钟与 ADC 外设时钟。
  * @param 无。
  * @return 无。
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV4;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief 错误处理函数，发生错误后关闭中断并停机。
  * @param 无。
  * @return 无。
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief 断言失败回调，报告参数断言错误位置。
  * @param file 触发断言的源文件名指针。
  * @param line 触发断言的源文件行号。
  * @return 无。
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
