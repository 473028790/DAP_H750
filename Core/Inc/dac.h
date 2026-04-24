/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    dac.h
  * @brief   This file contains all the function prototypes for
  *          the dac.c file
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
#ifndef __DAC_H__
#define __DAC_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#include <math.h>
/* USER CODE END Includes */

extern DAC_HandleTypeDef hdac1;

/* USER CODE BEGIN Private defines */
#define VOLTAGE_TO_DAC_VAL(v) ((uint32_t)(((v) / 5.0f) * 4095.0f))
#define CLAMP_DAC_VAL(val)    ((val) > 4095 ? 4095 : ((val) < 0 ? 0 : (val)))
#define PI 3.14159265358979f
typedef enum {
    WAVE_NONE = 0,
    WAVE_SINE,
    WAVE_TRIANGLE,
    WAVE_SQUARE
} WaveType_t;
typedef struct {
    uint32_t high_dac_val;
    uint32_t low_dac_val;
    uint32_t period_ticks;
    uint32_t high_ticks;
    uint32_t tick_counter;
    uint8_t  is_running;
} Custom_PWM_t;

typedef struct {
    WaveType_t type;
    float v_offset;
    float v_pp;
    uint32_t phase_acc;
    uint32_t phase_inc;
    uint8_t  is_running;
} WaveGenerator_t;

/* USER CODE END Private defines */

void MX_DAC1_Init(void);

/* USER CODE BEGIN Prototypes */
void DAC_CustomPWM_Start(float v_high, float v_low, float freq_hz, float duty);
void DAC_CustomPWM_Tick(void);
void DAC_SetVoltage(float voltage);
void DAC_Wave_Start(WaveType_t type, float freq_hz, float v_pp, float v_offset);
void DAC_Wave_Tick(void);
void DAC_CustomPWM_Stop(void);
void DAC_Signal_Stop(void);
void DAC_Wave_Stop(void);
void DAC_All_Stop(void);
/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __DAC_H__ */

