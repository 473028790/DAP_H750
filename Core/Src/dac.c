/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    dac.c
  * @brief   This file provides code for the configuration
  *          of the DAC instances.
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
/* Includes ------------------------------------------------------------------*/
#include "dac.h"

/* USER CODE BEGIN 0 */
#include "tim.h"
#include "dap_main.h"

static float DAC_GetSampleRateHz(void)
{
    RCC_ClkInitTypeDef clk_init = {0};
    uint32_t flash_latency = 0U;
    uint32_t timer_clk_hz = HAL_RCC_GetPCLK1Freq();

    HAL_RCC_GetClockConfig(&clk_init, &flash_latency);
    if (clk_init.APB1CLKDivider != RCC_HCLK_DIV1) {
        timer_clk_hz *= 2U;
    }

    return (float)timer_clk_hz /
           (float)((htim2.Init.Prescaler + 1U) * (htim2.Init.Period + 1U));
}

static uint32_t DAC_VoltageToValue(float voltage)
{
    if (voltage < 0.0f) {
        voltage = 0.0f;
    } else if (voltage > 5.0f) {
        voltage = 5.0f;
    }

    return (uint32_t)((voltage / 5.0f) * 4095.0f);
}

typedef enum {
    DAC_OWNER_NONE = 0,
    DAC_OWNER_PWM,
    DAC_OWNER_SIGNAL
} DAC_Owner_t;

Custom_PWM_t dac_pwm = {0};
WaveGenerator_t dac_wave = {0};
static uint8_t dac_dc_is_running = 0;
static volatile DAC_Owner_t dac_owner = DAC_OWNER_NONE;

static uint32_t DAC_EnterCritical(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void DAC_ExitCritical(uint32_t primask)
{
    __set_PRIMASK(primask);
}

static void DAC_ResetRuntimeState(void)
{
    dac_pwm.is_running = 0;
    dac_pwm.tick_counter = 0;
    dac_wave.is_running = 0;
    dac_wave.phase_acc = 0;
    dac_dc_is_running = 0;
}

static void DAC_ClaimOwner(DAC_Owner_t owner)
{
    uint32_t primask = DAC_EnterCritical();

    if (owner == DAC_OWNER_SIGNAL &&
        pwm_ctrl.is_running == USER_PWM_START &&
        pwm_ctrl.mode == USER_PWM_MODE_DAC) {
        pwm_ctrl.is_running = USER_PWM_STOP;
    }

    DAC_ResetRuntimeState();
    dac_owner = owner;

    DAC_ExitCritical(primask);
}
/* USER CODE END 0 */

DAC_HandleTypeDef hdac1;

/* DAC1 init function */
void MX_DAC1_Init(void)
{

  /* USER CODE BEGIN DAC1_Init 0 */

  /* USER CODE END DAC1_Init 0 */

  DAC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN DAC1_Init 1 */

  /* USER CODE END DAC1_Init 1 */

  /** DAC Initialization
  */
  hdac1.Instance = DAC1;
  if (HAL_DAC_Init(&hdac1) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT1 config
  */
  sConfig.DAC_SampleAndHold = DAC_SAMPLEANDHOLD_DISABLE;
  sConfig.DAC_Trigger = DAC_TRIGGER_NONE;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  sConfig.DAC_ConnectOnChipPeripheral = DAC_CHIPCONNECT_DISABLE;
  sConfig.DAC_UserTrimming = DAC_TRIMMING_FACTORY;
  if (HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DAC1_Init 2 */

  /* USER CODE END DAC1_Init 2 */

}

void HAL_DAC_MspInit(DAC_HandleTypeDef* dacHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(dacHandle->Instance==DAC1)
  {
  /* USER CODE BEGIN DAC1_MspInit 0 */

  /* USER CODE END DAC1_MspInit 0 */
    /* DAC1 clock enable */
    __HAL_RCC_DAC12_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**DAC1 GPIO Configuration
    PA4     ------> DAC1_OUT1
    */
    GPIO_InitStruct.Pin = GPIO_PIN_4;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN DAC1_MspInit 1 */

  /* USER CODE END DAC1_MspInit 1 */
  }
}

void HAL_DAC_MspDeInit(DAC_HandleTypeDef* dacHandle)
{

  if(dacHandle->Instance==DAC1)
  {
  /* USER CODE BEGIN DAC1_MspDeInit 0 */

  /* USER CODE END DAC1_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_DAC12_CLK_DISABLE();

    /**DAC1 GPIO Configuration
    PA4     ------> DAC1_OUT1
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_4);

  /* USER CODE BEGIN DAC1_MspDeInit 1 */

  /* USER CODE END DAC1_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */
/* ====================================================================
 * 功能 1：自定义电压的软件 PWM
 * ==================================================================== */
void DAC_CustomPWM_Start(float v_high, float v_low, float freq_hz, float duty)
{
    float sample_rate_hz = 0.0f;

    if (freq_hz <= 0.0f) {
        DAC_CustomPWM_Stop();
        return;
    }

    if (duty < 0.0f) {
        duty = 0.0f;
    } else if (duty > 1.0f) {
        duty = 1.0f;
    }

    sample_rate_hz = DAC_GetSampleRateHz();
    if (sample_rate_hz <= 0.0f) {
        DAC_CustomPWM_Stop();
        return;
    }

    DAC_ClaimOwner(DAC_OWNER_PWM);
    dac_pwm.high_dac_val = DAC_VoltageToValue(v_high);
    dac_pwm.low_dac_val  = DAC_VoltageToValue(v_low);
    dac_pwm.period_ticks = (uint32_t)(sample_rate_hz / freq_hz);
    if (dac_pwm.period_ticks == 0U) {
        dac_pwm.period_ticks = 1U;
    }
    dac_pwm.high_ticks = (uint32_t)(dac_pwm.period_ticks * duty);
    if (dac_pwm.high_ticks > dac_pwm.period_ticks) {
        dac_pwm.high_ticks = dac_pwm.period_ticks;
    }
    dac_pwm.tick_counter = 0;
    dac_pwm.is_running = 1;

    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R,
                     (dac_pwm.high_ticks > 0U) ? dac_pwm.high_dac_val : dac_pwm.low_dac_val);
    HAL_DAC_Start(&hdac1, DAC_CHANNEL_1);
}

void DAC_CustomPWM_Tick(void)
{
    if (dac_owner != DAC_OWNER_PWM || !dac_pwm.is_running) return;

    uint32_t current_dac_val = (dac_pwm.tick_counter < dac_pwm.high_ticks) ? 
                                dac_pwm.high_dac_val : dac_pwm.low_dac_val;

    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, current_dac_val);

    dac_pwm.tick_counter++;
    if (dac_pwm.tick_counter >= dac_pwm.period_ticks) {
        dac_pwm.tick_counter = 0;
    }
}

void DAC_SetVoltage(float voltage)
{
    DAC_ClaimOwner(DAC_OWNER_SIGNAL);
    dac_dc_is_running = 1;

    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, DAC_VoltageToValue(voltage));
    HAL_DAC_Start(&hdac1, DAC_CHANNEL_1);
}

/* ====================================================================
 * 功能 2：多参数波形发生器
 * ==================================================================== */
void DAC_Wave_Start(WaveType_t type, float freq_hz, float v_pp, float v_offset)
{
    float sample_rate_hz = DAC_GetSampleRateHz();

    if (freq_hz <= 0.0f || sample_rate_hz <= 0.0f) {
        DAC_Wave_Stop();
        return;
    }

    DAC_ClaimOwner(DAC_OWNER_SIGNAL);
    dac_wave.type = type;
    dac_wave.v_pp = v_pp;
    dac_wave.v_offset = v_offset;
    dac_wave.phase_inc = (uint32_t)((freq_hz / sample_rate_hz) * 4294967296.0f);
    dac_wave.phase_acc = 0;
    dac_wave.is_running = 1;
    
    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R,
                     DAC_VoltageToValue(v_offset));
    HAL_DAC_Start(&hdac1, DAC_CHANNEL_1);
}

void DAC_Wave_Tick(void)
{
    if (dac_owner != DAC_OWNER_SIGNAL || !dac_wave.is_running) return;

    dac_wave.phase_acc += dac_wave.phase_inc;
    float phase_normalized = (float)dac_wave.phase_acc / 4294967296.0f;
    float v_out = 0.0f;

    switch (dac_wave.type) {
        case WAVE_SINE:
            v_out = dac_wave.v_offset + (dac_wave.v_pp / 2.0f) * sinf(2.0f * PI * phase_normalized);
            break;
            
        case WAVE_TRIANGLE:
            if (phase_normalized < 0.5f) {
                v_out = dac_wave.v_offset + (dac_wave.v_pp / 2.0f) * (4.0f * phase_normalized - 1.0f);
            } else {
                v_out = dac_wave.v_offset + (dac_wave.v_pp / 2.0f) * (3.0f - 4.0f * phase_normalized);
            }
            break;
            
        case WAVE_SQUARE:
            if (phase_normalized < 0.5f) {
                v_out = dac_wave.v_offset + (dac_wave.v_pp / 2.0f);
            } else {
                v_out = dac_wave.v_offset - (dac_wave.v_pp / 2.0f);
            }
            break;
            
        default:
            v_out = dac_wave.v_offset;
            break;
    }

    uint32_t dac_val = DAC_VoltageToValue(v_out);
    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, dac_val);
}
/* ====================================================================
 * 停止函数
 * ==================================================================== */
/**
 * @brief  停止自定义 PWM 输出
 */
void DAC_CustomPWM_Stop(void)
{
    uint32_t primask = DAC_EnterCritical();
    if (dac_owner != DAC_OWNER_PWM) {
        DAC_ExitCritical(primask);
        return;
    }
    DAC_ResetRuntimeState();
    dac_owner = DAC_OWNER_NONE;
    DAC_ExitCritical(primask);

    // 2. 将 DAC 输出值设为 0（即输出 0V），确保安全关断
    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, 0);
    
    // 3. 关闭 DAC 硬件通道
    HAL_DAC_Stop(&hdac1, DAC_CHANNEL_1);
}

/**
 * @brief  停止波形发生器
 */
/* Stop signal-side DAC ownership only; do not touch PWM-side DAC output. */
void DAC_Signal_Stop(void)
{
    uint32_t primask = DAC_EnterCritical();
    if (dac_owner != DAC_OWNER_SIGNAL) {
        DAC_ExitCritical(primask);
        return;
    }
    DAC_ResetRuntimeState();
    dac_owner = DAC_OWNER_NONE;
    DAC_ExitCritical(primask);

    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, 0);
    HAL_DAC_Stop(&hdac1, DAC_CHANNEL_1);
}

/**
 * @brief  鍋滄娉㈠舰鍙戠敓鍣?
 */
void DAC_Wave_Stop(void)
{
    uint32_t primask = DAC_EnterCritical();
    if (dac_owner != DAC_OWNER_SIGNAL || !dac_wave.is_running) {
        DAC_ExitCritical(primask);
        return;
    }
    DAC_ResetRuntimeState();
    dac_owner = DAC_OWNER_NONE;
    DAC_ExitCritical(primask);

    // 2. 将 DAC 输出归零 (或者你也可以改成输出偏置电压 v_offset)
    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, 0);
    
    // 3. 关闭 DAC 硬件通道
    HAL_DAC_Stop(&hdac1, DAC_CHANNEL_1);
}

/**
 * @brief  一键停止所有 DAC 软件输出功能
 */
void DAC_All_Stop(void)
{
    uint32_t primask = DAC_EnterCritical();
    DAC_ResetRuntimeState();
    dac_owner = DAC_OWNER_NONE;
    DAC_ExitCritical(primask);

    HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, 0);
    HAL_DAC_Stop(&hdac1, DAC_CHANNEL_1);
}
/* USER CODE END 1 */
