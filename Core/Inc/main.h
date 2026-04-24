/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32h7xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "User_knob.h"
#include "User_Fatfs.h"

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define CLK_OUT_DIR_Pin GPIO_PIN_3
#define CLK_OUT_DIR_GPIO_Port GPIOE
#define SPI_SCREEN_EXTCOMIN_Pin GPIO_PIN_8
#define SPI_SCREEN_EXTCOMIN_GPIO_Port GPIOB
#define DIO_OUT_DIR_Pin GPIO_PIN_4
#define DIO_OUT_DIR_GPIO_Port GPIOB
#define SPI_SCREEN_MOSI_Pin GPIO_PIN_7
#define SPI_SCREEN_MOSI_GPIO_Port GPIOD
#define TX_OUT_DIR_Pin GPIO_PIN_15
#define TX_OUT_DIR_GPIO_Port GPIOA
#define MCU_3_3V_EN_Pin GPIO_PIN_6
#define MCU_3_3V_EN_GPIO_Port GPIOD
#define SDA_OUT_DIR_Pin GPIO_PIN_0
#define SDA_OUT_DIR_GPIO_Port GPIOD
#define IO3_DIR_Pin GPIO_PIN_13
#define IO3_DIR_GPIO_Port GPIOC
#define CS_Pin GPIO_PIN_4
#define CS_GPIO_Port GPIOH
#define DISP_Pin GPIO_PIN_5
#define DISP_GPIO_Port GPIOH
#define KNOB_B_Pin GPIO_PIN_6
#define KNOB_B_GPIO_Port GPIOG
#define V5V_OUT_EN_Pin GPIO_PIN_12
#define V5V_OUT_EN_GPIO_Port GPIOH
#define KNOB_IN_Pin GPIO_PIN_3
#define KNOB_IN_GPIO_Port GPIOG
#define KNOB_IN_EXTI_IRQn EXTI3_IRQn
#define IO1_DIR_Pin GPIO_PIN_15
#define IO1_DIR_GPIO_Port GPIOD
#define KNOB_A_Pin GPIO_PIN_2
#define KNOB_A_GPIO_Port GPIOG
#define KNOB_A_EXTI_IRQn EXTI2_IRQn
#define RX_OUT_DIR_Pin GPIO_PIN_14
#define RX_OUT_DIR_GPIO_Port GPIOD
#define WS2812_Pin GPIO_PIN_14
#define WS2812_GPIO_Port GPIOE
#define IO2_DIR_Pin GPIO_PIN_8
#define IO2_DIR_GPIO_Port GPIOD
#define BEEP_Pin GPIO_PIN_14
#define BEEP_GPIO_Port GPIOB
#define POWER_CHOOSE_Pin GPIO_PIN_15
#define POWER_CHOOSE_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */
typedef uint8_t u8;
typedef uint16_t u16;
#define SWCLK_Pin GPIO_PIN_2
#define SWCLK_GPIO_Port GPIOE
#define SWDIO_Pin GPIO_PIN_5
#define SWDIO_GPIO_Port GPIOE
#define USER_POWER_3V3 0
#define USER_POWER_5V  1
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
