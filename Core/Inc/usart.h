/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.h
  * @brief   This file contains all the function prototypes for
  *          the usart.c file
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
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __USART_H__
#define __USART_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#define TX_BUFFER_SIZE 256
#define  RX_BUFFER_SIZE 2048
/* USER CODE END Includes */

extern UART_HandleTypeDef huart1;
extern DMA_HandleTypeDef hdma_usart1_rx;

/* USER CODE BEGIN Private defines */
  typedef struct
  {
    volatile uint16_t tail; //读指针
    volatile uint16_t head; //写指针
    uint8_t buffer[TX_BUFFER_SIZE];
  } usart_fifo_t;
/* USER CODE END Private defines */

void MX_USART1_UART_Init(void);

/* USER CODE BEGIN Prototypes */
  uint8_t* USART_Get_Buf(uint8_t huart);
  usart_fifo_t* USART_Get_RingBuffer(uint8_t huart);
  void usart_write_async(UART_HandleTypeDef *huart, usart_fifo_t *fifo, const uint8_t *data, uint16_t len);
  void USART_SendBytes(const uint8_t *data, uint16_t len);
  void USART1_RxIdle_Start(void);

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __USART_H__ */

