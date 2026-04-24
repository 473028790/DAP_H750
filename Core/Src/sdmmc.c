/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    sdmmc.c
  * @brief   This file provides code for the configuration
  *          of the SDMMC instances.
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
#include "sdmmc.h"

/* USER CODE BEGIN 0 */
#ifndef SDMMC_BENCH_ENABLE
#define SDMMC_BENCH_ENABLE 0
#endif

static uint8_t sdmmc_test_buffer[32 * 1024] __attribute__((section(".noncacheable"), aligned(32)));

static uint32_t sd_elapsed_ms(uint32_t start_tick)
{
  return HAL_GetTick() - start_tick;
}

static uint32_t sd_kbytes_per_sec(uint32_t sector_count, uint32_t elapsed_ms)
{
  if (elapsed_ms == 0U) {
    return 0U;
  }

  return (sector_count * 512U) / elapsed_ms;
}

static uint32_t sd_mbytes_per_sec_x100(uint32_t sector_count, uint32_t elapsed_ms)
{
  if (elapsed_ms == 0U) {
    return 0U;
  }

  return (sector_count * 51200U) / (1024U * elapsed_ms);
}

void SDMMC1_RunBench(uint32_t start_sector, uint32_t sector_count)
{
#if SDMMC_BENCH_ENABLE
  uint32_t start_tick;
  uint32_t elapsed_ms;
  HAL_StatusTypeDef status;

  if ((sector_count == 0U) || ((sector_count * 512U) > sizeof(sdmmc_test_buffer))) {
    printf("SD bench invalid sector_count=%lu\r\n", sector_count);
    return;
  }

  status = HAL_SD_ConfigWideBusOperation(&hsd1, SDMMC_BUS_WIDE_4B);
  printf("SD wide bus config: %s\r\n", (status == HAL_OK) ? "OK" : "FAIL");
  printf("SD init: BusWide=%lu ClockDiv=%lu HFC=%lu Error=0x%08lx\r\n",
         (uint32_t)hsd1.Init.BusWide,
         (uint32_t)hsd1.Init.ClockDiv,
         (uint32_t)hsd1.Init.HardwareFlowControl,
         hsd1.ErrorCode);
  if (status != HAL_OK) {
    return;
  }

  memset(sdmmc_test_buffer, 0xA5, sector_count * 512U);

  start_tick = HAL_GetTick();
  status = HAL_SD_ReadBlocks(&hsd1, sdmmc_test_buffer, start_sector, sector_count, 2000U);
  if (status != HAL_OK) {
    printf("SD poll read fail, err=0x%08lx\r\n", hsd1.ErrorCode);
    return;
  }
  while (HAL_SD_GetCardState(&hsd1) != HAL_SD_CARD_TRANSFER) {}
  elapsed_ms = sd_elapsed_ms(start_tick);
  printf("SD poll read : %lu sectors, %lu ms, %lu KB/s, %lu.%02lu MB/s\r\n",
         sector_count,
         elapsed_ms,
         sd_kbytes_per_sec(sector_count, elapsed_ms),
         sd_mbytes_per_sec_x100(sector_count, elapsed_ms) / 100U,
         sd_mbytes_per_sec_x100(sector_count, elapsed_ms) % 100U);

  memset(sdmmc_test_buffer, 0x5A, sector_count * 512U);

  start_tick = HAL_GetTick();
  status = HAL_SD_WriteBlocks(&hsd1, sdmmc_test_buffer, start_sector, sector_count, 2000U);
  if (status != HAL_OK) {
    printf("SD poll write fail, err=0x%08lx\r\n", hsd1.ErrorCode);
    return;
  }
  while (HAL_SD_GetCardState(&hsd1) != HAL_SD_CARD_TRANSFER) {}
  elapsed_ms = sd_elapsed_ms(start_tick);
  printf("SD poll write: %lu sectors, %lu ms, %lu KB/s, %lu.%02lu MB/s\r\n",
         sector_count,
         elapsed_ms,
         sd_kbytes_per_sec(sector_count, elapsed_ms),
         sd_mbytes_per_sec_x100(sector_count, elapsed_ms) / 100U,
         sd_mbytes_per_sec_x100(sector_count, elapsed_ms) % 100U);
#else
  (void)start_sector;
  (void)sector_count;
#endif
}
/* USER CODE END 0 */

SD_HandleTypeDef hsd1;

/* SDMMC1 init function */

void MX_SDMMC1_SD_Init(void)
{

  /* USER CODE BEGIN SDMMC1_Init 0 */

  /* USER CODE END SDMMC1_Init 0 */

  /* USER CODE BEGIN SDMMC1_Init 1 */

  /* USER CODE END SDMMC1_Init 1 */
  hsd1.Instance = SDMMC1;
  hsd1.Init.ClockEdge = SDMMC_CLOCK_EDGE_RISING;
  hsd1.Init.ClockPowerSave = SDMMC_CLOCK_POWER_SAVE_DISABLE;
  hsd1.Init.BusWide = SDMMC_BUS_WIDE_4B;
  hsd1.Init.HardwareFlowControl = SDMMC_HARDWARE_FLOW_CONTROL_ENABLE;
  hsd1.Init.ClockDiv = 0;
  if (HAL_SD_Init(&hsd1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SDMMC1_Init 2 */
    // if (HAL_SD_GetCardInfo(&hsd1, &g_sd_card_info_struct) != HAL_OK)
    // {
    //     return 1;
    // }
  /* USER CODE END SDMMC1_Init 2 */

}

void HAL_SD_MspInit(SD_HandleTypeDef* sdHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};
  if(sdHandle->Instance==SDMMC1)
  {
  /* USER CODE BEGIN SDMMC1_MspInit 0 */

  /* USER CODE END SDMMC1_MspInit 0 */

  /** Initializes the peripherals clock
  */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_SDMMC;
    PeriphClkInitStruct.SdmmcClockSelection = RCC_SDMMCCLKSOURCE_PLL;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
      Error_Handler();
    }

    /* SDMMC1 clock enable */
    __HAL_RCC_SDMMC1_CLK_ENABLE();

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    /**SDMMC1 GPIO Configuration
    PC12     ------> SDMMC1_CK
    PC11     ------> SDMMC1_D3
    PC10     ------> SDMMC1_D2
    PD2     ------> SDMMC1_CMD
    PC9     ------> SDMMC1_D1
    PC8     ------> SDMMC1_D0
    */
    GPIO_InitStruct.Pin = GPIO_PIN_12|GPIO_PIN_11|GPIO_PIN_10|GPIO_PIN_9
                          |GPIO_PIN_8;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF12_SDIO1;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_2;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF12_SDIO1;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* SDMMC1 interrupt Init */
    HAL_NVIC_SetPriority(SDMMC1_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(SDMMC1_IRQn);
  /* USER CODE BEGIN SDMMC1_MspInit 1 */

  /* USER CODE END SDMMC1_MspInit 1 */
  }
}

void HAL_SD_MspDeInit(SD_HandleTypeDef* sdHandle)
{

  if(sdHandle->Instance==SDMMC1)
  {
  /* USER CODE BEGIN SDMMC1_MspDeInit 0 */

  /* USER CODE END SDMMC1_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_SDMMC1_CLK_DISABLE();

    /**SDMMC1 GPIO Configuration
    PC12     ------> SDMMC1_CK
    PC11     ------> SDMMC1_D3
    PC10     ------> SDMMC1_D2
    PD2     ------> SDMMC1_CMD
    PC9     ------> SDMMC1_D1
    PC8     ------> SDMMC1_D0
    */
    HAL_GPIO_DeInit(GPIOC, GPIO_PIN_12|GPIO_PIN_11|GPIO_PIN_10|GPIO_PIN_9
                          |GPIO_PIN_8);

    HAL_GPIO_DeInit(GPIOD, GPIO_PIN_2);

    /* SDMMC1 interrupt Deinit */
    HAL_NVIC_DisableIRQ(SDMMC1_IRQn);
  /* USER CODE BEGIN SDMMC1_MspDeInit 1 */

  /* USER CODE END SDMMC1_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
