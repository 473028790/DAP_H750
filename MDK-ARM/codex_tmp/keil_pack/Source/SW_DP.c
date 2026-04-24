/*
 * Copyright (c) 2013-2017 ARM Limited. All rights reserved.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed under the Apache License, Version 2.0 (the License); you may
 * not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an AS IS BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <string.h>
#include "DAP_config.h"
#include "DAP.h"
#include "spi.h"

#define SWD_SPI_TIMEOUT_MS 50U

#define SWD_SWDIO_DIR_INPUT    0U
#define SWD_SWDIO_DIR_OUTPUT   1U
#define SWD_SWDIO_DIR_UNKNOWN  0xFFU

#define SWD_SPI_LINE_RX        0U
#define SWD_SPI_LINE_TX        1U
#define SWD_SPI_LINE_UNKNOWN   0xFFU

#define SWD_SPI_FLAG_CLEAR_MASK (SPI_IFCR_EOTC | SPI_IFCR_TXTFC | SPI_IFCR_OVRC | SPI_IFCR_SUSPC)

static uint8_t  s_swd_spi_ready = 0U;
static uint8_t  s_swd_spi_bits  = 8U;
static uint32_t s_swd_spi_protocol_prescaler = SPI_BAUDRATEPRESCALER_16;
static uint32_t s_swd_spi_fast_prescaler     = SPI_BAUDRATEPRESCALER_16;
static uint32_t s_swd_spi_active_prescaler   = SPI_BAUDRATEPRESCALER_16;
static uint8_t  s_swdio_dir_state            = SWD_SWDIO_DIR_UNKNOWN;
static uint8_t  s_swd_spi_line_state         = SWD_SPI_LINE_UNKNOWN;

#define SWD_SPI_PIN_MODE_INPUT   0x0UL
#define SWD_SPI_PIN_MODE_OUTPUT  0x1UL
#define SWD_SPI_PIN_MODE_AF      0x2UL

typedef struct
{
  uint16_t div;
  uint32_t prescaler;
} SWD_SPI_DivMap_t;

typedef struct
{
  uint32_t protocol_boost_clock;
  uint32_t max_clock;
  uint8_t write_accel;
  uint8_t read_protocol_accel;
  uint8_t read_data_accel;
  uint8_t read_turn1_fast;
  uint8_t read_block_accel;
} SWD_TargetProfileConfig_t;

#if defined(SWD_SPI_PROTOCOL_BOOST_CLOCK)
#define SWD_SPI_PROTOCOL_BOOST_CLOCK_DEFAULT SWD_SPI_PROTOCOL_BOOST_CLOCK
#else
#define SWD_SPI_PROTOCOL_BOOST_CLOCK_DEFAULT 0U
#endif

#if defined(SWD_SPI_MAX_CLOCK)
#define SWD_SPI_MAX_CLOCK_DEFAULT SWD_SPI_MAX_CLOCK
#else
#define SWD_SPI_MAX_CLOCK_DEFAULT 0U
#endif

#if defined(SWD_SPI_WRITE_ACCEL) && (SWD_SPI_WRITE_ACCEL != 0U)
#define SWD_PROFILE_FEATURE_WRITE_ACCEL 1U
#else
#define SWD_PROFILE_FEATURE_WRITE_ACCEL 0U
#endif

#if defined(SWD_SPI_READ_PROTOCOL_ACCEL) && (SWD_SPI_READ_PROTOCOL_ACCEL != 0U)
#define SWD_PROFILE_FEATURE_READ_PROTOCOL_ACCEL 1U
#else
#define SWD_PROFILE_FEATURE_READ_PROTOCOL_ACCEL 0U
#endif

#if defined(SWD_SPI_READ_DATA_ACCEL) && (SWD_SPI_READ_DATA_ACCEL != 0U)
#define SWD_PROFILE_FEATURE_READ_DATA_ACCEL 1U
#else
#define SWD_PROFILE_FEATURE_READ_DATA_ACCEL 0U
#endif

#if defined(SWD_SPI_READ_TURN1_FAST) && (SWD_SPI_READ_TURN1_FAST != 0U)
#define SWD_PROFILE_FEATURE_READ_TURN1_FAST 1U
#else
#define SWD_PROFILE_FEATURE_READ_TURN1_FAST 0U
#endif

#if defined(SWD_SPI_READ_BLOCK_ACCEL) && (SWD_SPI_READ_BLOCK_ACCEL != 0U)
#define SWD_PROFILE_FEATURE_READ_BLOCK_ACCEL 1U
#else
#define SWD_PROFILE_FEATURE_READ_BLOCK_ACCEL 0U
#endif

static const SWD_TargetProfileConfig_t s_swd_profile_safe =
{
  0U,
  1000000U,
  0U,
  0U,
  0U,
  0U,
  0U
};

static const SWD_TargetProfileConfig_t s_swd_profile_cm0 =
{
  0U,
  2000000U,
  SWD_PROFILE_FEATURE_WRITE_ACCEL,
  0U,
  0U,
  0U,
  0U
};

static const SWD_TargetProfileConfig_t s_swd_profile_fast =
{
  SWD_SPI_PROTOCOL_BOOST_CLOCK_DEFAULT,
  SWD_SPI_MAX_CLOCK_DEFAULT,
  SWD_PROFILE_FEATURE_WRITE_ACCEL,
  SWD_PROFILE_FEATURE_READ_PROTOCOL_ACCEL,
  SWD_PROFILE_FEATURE_READ_DATA_ACCEL,
  SWD_PROFILE_FEATURE_READ_TURN1_FAST,
  SWD_PROFILE_FEATURE_READ_BLOCK_ACCEL
};

static const SWD_TargetProfileConfig_t *s_swd_profile_cfg = &s_swd_profile_safe;
static uint8_t s_swd_target_profile = SWD_TARGET_PROFILE_SAFE;
static uint32_t s_swd_requested_clock_hz = DAP_DEFAULT_SWJ_CLOCK;

static uint8_t SWD_SPI_ReadTransferProtocol(uint8_t request_packet, uint32_t request, uint32_t *data);
static uint8_t SWD_GPIO_ReadTransferMixed(uint8_t request_packet, uint32_t request, uint32_t *data);
static const SWD_TargetProfileConfig_t *SWD_TargetProfileResolve(uint8_t profile)
{
  switch (profile)
  {
    case SWD_TARGET_PROFILE_CM0:
      return &s_swd_profile_cm0;

    case SWD_TARGET_PROFILE_FAST:
      return &s_swd_profile_fast;

    case SWD_TARGET_PROFILE_SAFE:
    default:
      return &s_swd_profile_safe;
  }
}

void SWD_TargetProfileReset(void)
{
  s_swd_target_profile = SWD_TARGET_PROFILE_SAFE;
  s_swd_profile_cfg = SWD_TargetProfileResolve(SWD_TARGET_PROFILE_SAFE);
  SWD_SPI_SetClock(s_swd_requested_clock_hz);
}

void SWD_TargetProfileSet(uint8_t profile)
{
  if ((profile != SWD_TARGET_PROFILE_SAFE) &&
      (profile != SWD_TARGET_PROFILE_CM0) &&
      (profile != SWD_TARGET_PROFILE_FAST))
  {
    profile = SWD_TARGET_PROFILE_SAFE;
  }

  s_swd_target_profile = profile;
  s_swd_profile_cfg = SWD_TargetProfileResolve(profile);
  SWD_SPI_SetClock(s_swd_requested_clock_hz);
}

uint8_t SWD_TargetProfileGet(void)
{
  return s_swd_target_profile;
}

uint8_t SWD_TargetProfileUseBlockReadAccel(void)
{
  return s_swd_profile_cfg->read_block_accel;
}

static uint8_t SWD_SPI_ReadTransferPreparedRetry(uint8_t request_packet, uint32_t request, uint32_t *data, uint32_t retry_count)
{
  uint8_t response;

  do
  {
#if defined(SWD_SPI_READ_PROTOCOL_ACCEL) && (SWD_SPI_READ_PROTOCOL_ACCEL != 0U)
    if (s_swd_profile_cfg->read_protocol_accel != 0U)
    {
      response = SWD_SPI_ReadTransferProtocol(request_packet, request, data);
    }
    else
    {
      response = SWD_GPIO_ReadTransferMixed(request_packet, request, data);
    }
#else
    response = SWD_GPIO_ReadTransferMixed(request_packet, request, data);
#endif
  } while ((response == DAP_TRANSFER_WAIT) && retry_count-- && !DAP_TransferAbort);

  return response;
}

static HAL_StatusTypeDef SWD_SPI_WriteBits(const uint8_t *src, uint32_t bit_count, uint8_t pad_bit);
static HAL_StatusTypeDef SWD_SPI_ReadBits(uint8_t *dst, uint32_t bit_count);
static HAL_StatusTypeDef SWD_SPI_RxFrames(uint16_t *values, uint32_t frame_count, uint8_t bits);
static void SWD_SPI_EnsureReady(void);

static __STATIC_FORCEINLINE uint32_t SWD_SPI_PinModeShift(uint16_t pin)
{
  return POSITION_VAL((uint32_t)pin) * 2U;
}

static __STATIC_FORCEINLINE void SWD_SPI_SetPinMode(GPIO_TypeDef *port, uint16_t pin, uint32_t mode)
{
  uint32_t shift = SWD_SPI_PinModeShift(pin);

  MODIFY_REG(port->MODER, (0x3UL << shift), (mode << shift));
}

static __STATIC_FORCEINLINE void SWD_SPI_SwdioToOutput(void)
{
  if (s_swdio_dir_state != SWD_SWDIO_DIR_OUTPUT)
  {
    PIN_SWDIO_OUT_ENABLE();
    s_swdio_dir_state = SWD_SWDIO_DIR_OUTPUT;
  }
}

static __STATIC_FORCEINLINE void SWD_SPI_SwdioToInput(void)
{
  if (s_swdio_dir_state != SWD_SWDIO_DIR_INPUT)
  {
    PIN_SWDIO_OUT_DISABLE();
    s_swdio_dir_state = SWD_SWDIO_DIR_INPUT;
  }
}

static __STATIC_FORCEINLINE void SWD_SPI_ClearTransferFlags(void)
{
  hspi4.Instance->IFCR = SWD_SPI_FLAG_CLEAR_MASK;
}

static __STATIC_FORCEINLINE void SWD_SPI_Enable(SPI_TypeDef *spi)
{
  spi->CR1 |= SPI_CR1_SPE;
}

static __STATIC_FORCEINLINE void SWD_SPI_Disable(SPI_TypeDef *spi)
{
  spi->CR1 &= ~SPI_CR1_SPE;
}

static __STATIC_FORCEINLINE void SWD_SPI_SetTransferSize(SPI_TypeDef *spi, uint32_t count)
{
  spi->CR2 = (spi->CR2 & ~SPI_CR2_TSIZE) | (count & SPI_CR2_TSIZE);
}

static __STATIC_FORCEINLINE void SWD_SPI_SetLineTx(SPI_TypeDef *spi)
{
  if (s_swd_spi_line_state != SWD_SPI_LINE_TX)
  {
    spi->CR1 |= SPI_CR1_HDDIR;
    s_swd_spi_line_state = SWD_SPI_LINE_TX;
  }
}

static __STATIC_FORCEINLINE void SWD_SPI_SetLineRx(SPI_TypeDef *spi)
{
  if (s_swd_spi_line_state != SWD_SPI_LINE_RX)
  {
    spi->CR1 &= ~SPI_CR1_HDDIR;
    s_swd_spi_line_state = SWD_SPI_LINE_RX;
  }
}

static HAL_StatusTypeDef SWD_SPI_WaitFlag(SPI_TypeDef *spi, uint32_t flag)
{
  uint32_t tickstart;
#if defined(SWD_SPI_FLAG_FAST_SPIN) && (SWD_SPI_FLAG_FAST_SPIN != 0U)
  uint32_t spin = SWD_SPI_FLAG_FAST_SPIN;

  while (((spi->SR & flag) == 0U) && (spin != 0U))
  {
    spin--;
  }

  if ((spi->SR & flag) != 0U)
  {
    return HAL_OK;
  }
#endif

  tickstart = HAL_GetTick();

  while ((spi->SR & flag) == 0U)
  {
    if ((((HAL_GetTick() - tickstart) >= SWD_SPI_TIMEOUT_MS) && (SWD_SPI_TIMEOUT_MS != HAL_MAX_DELAY)) ||
        (SWD_SPI_TIMEOUT_MS == 0U))
    {
      return HAL_TIMEOUT;
    }
  }

  return HAL_OK;
}

static uint32_t SWD_SPI_Parity32(uint32_t value)
{
  value ^= value >> 16;
  value ^= value >> 8;
  value ^= value >> 4;
  value &= 0x0FU;
  return (0x6996U >> value) & 1U;
}

static __STATIC_FORCEINLINE uint16_t SWD_SPI_FrameMask(uint8_t bits)
{
  if (bits >= 16U)
  {
    return 0xFFFFU;
  }

  return (uint16_t)((1UL << bits) - 1UL);
}

static uint32_t SWD_SPI_GetBits(const uint8_t *buf, uint32_t start_bit, uint32_t count)
{
  uint32_t i;
  uint32_t value = 0U;

  for (i = 0U; i < count; i++)
  {
    if (((buf[(start_bit + i) >> 3] >> ((start_bit + i) & 7U)) & 1U) != 0U)
    {
      value |= (1UL << i);
    }
  }

  return value;
}

static uint8_t SWD_SPI_BuildRequestPacket(uint32_t request)
{
  uint8_t request_packet = 0U;
  uint32_t parity;

  request_packet |= (1U << 0);                                          /* Start */
  request_packet |= (uint8_t)((request & DAP_TRANSFER_APnDP) ? (1U << 1) : 0U);
  request_packet |= (uint8_t)((request & DAP_TRANSFER_RnW)   ? (1U << 2) : 0U);
  request_packet |= (uint8_t)((request & DAP_TRANSFER_A2)    ? (1U << 3) : 0U);
  request_packet |= (uint8_t)((request & DAP_TRANSFER_A3)    ? (1U << 4) : 0U);

  parity = (((request_packet >> 1) & 1U) +
            ((request_packet >> 2) & 1U) +
            ((request_packet >> 3) & 1U) +
            ((request_packet >> 4) & 1U)) & 1U;

  request_packet |= (uint8_t)(parity << 5);                              /* Parity */
  request_packet |= (0U << 6);                                           /* Stop */
  request_packet |= (1U << 7);                                           /* Park */

  return request_packet;
}

static uint32_t SWD_SPI_SelectPrescaler(uint32_t target_hz)
{
  static const SWD_SPI_DivMap_t div_map[] =
  {
    {2U,   SPI_BAUDRATEPRESCALER_2},
    {4U,   SPI_BAUDRATEPRESCALER_4},
    {8U,   SPI_BAUDRATEPRESCALER_8},
    {16U,  SPI_BAUDRATEPRESCALER_16},
    {32U,  SPI_BAUDRATEPRESCALER_32},
    {64U,  SPI_BAUDRATEPRESCALER_64},
    {128U, SPI_BAUDRATEPRESCALER_128},
    {256U, SPI_BAUDRATEPRESCALER_256}
  };
  uint32_t spi_clk_src;
  uint32_t i;

  if (target_hz == 0U)
  {
    target_hz = 1000000U;
  }

  spi_clk_src = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_SPI45);
  if (spi_clk_src == 0U)
  {
    return SPI_BAUDRATEPRESCALER_256;
  }

  for (i = 0U; i < (sizeof(div_map) / sizeof(div_map[0])); i++)
  {
    if ((spi_clk_src / div_map[i].div) <= target_hz)
    {
      return div_map[i].prescaler;
    }
  }

  return SPI_BAUDRATEPRESCALER_256;
}

static HAL_StatusTypeDef SWD_SPI_ApplyBaseConfig(void)
{
  if (hspi4.Instance != SPI4)
  {
    hspi4.Instance = SPI4;
  }

  hspi4.Init.Mode = SPI_MODE_MASTER;
  hspi4.Init.Direction = SPI_DIRECTION_1LINE;
  hspi4.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi4.Init.CLKPolarity = SPI_POLARITY_HIGH;
  hspi4.Init.CLKPhase = SPI_PHASE_2EDGE;
  hspi4.Init.NSS = SPI_NSS_SOFT;
  hspi4.Init.BaudRatePrescaler = s_swd_spi_active_prescaler;
  hspi4.Init.FirstBit = SPI_FIRSTBIT_LSB;
  hspi4.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi4.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi4.Init.CRCPolynomial = 0x0U;
  hspi4.Init.NSSPMode = SPI_NSS_PULSE_ENABLE;
  hspi4.Init.NSSPolarity = SPI_NSS_POLARITY_LOW;
  hspi4.Init.FifoThreshold = SPI_FIFO_THRESHOLD_01DATA;
  hspi4.Init.TxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  hspi4.Init.RxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  hspi4.Init.MasterSSIdleness = SPI_MASTER_SS_IDLENESS_00CYCLE;
  hspi4.Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
  hspi4.Init.MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE;
  hspi4.Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_ENABLE;
  hspi4.Init.IOSwap = SPI_IO_SWAP_ENABLE;

  if (HAL_SPI_Init(&hspi4) != HAL_OK)
  {
    return HAL_ERROR;
  }

  s_swd_spi_bits = 8U;
  s_swdio_dir_state = SWD_SWDIO_DIR_UNKNOWN;
  s_swd_spi_line_state = SWD_SPI_LINE_UNKNOWN;
  return HAL_OK;
}

static void SWD_SPI_SetPrescaler(uint32_t prescaler)
{
  if (prescaler == s_swd_spi_active_prescaler)
  {
    return;
  }

  SPI_TypeDef *spi;

  SWD_SPI_EnsureReady();
  spi = hspi4.Instance;

  SWD_SPI_Disable(spi);
  spi->CFG1 = (spi->CFG1 & ~SPI_CFG1_MBR) | prescaler;
  hspi4.Init.BaudRatePrescaler = prescaler;
  s_swd_spi_active_prescaler = prescaler;
}

static __STATIC_FORCEINLINE void SWD_SPI_SelectProtocolSpeed(void)
{
  SWD_SPI_SetPrescaler(s_swd_spi_protocol_prescaler);
}

static __STATIC_FORCEINLINE void SWD_SPI_SelectFastSpeed(void)
{
  SWD_SPI_SetPrescaler(s_swd_spi_fast_prescaler);
}

static void SWD_SPI_EnsureReady(void)
{
  if (s_swd_spi_ready == 0U)
  {
    if (SWD_SPI_ApplyBaseConfig() != HAL_OK)
    {
      Error_Handler();
      return;
    }
    s_swd_spi_ready = 1U;
  }
}

static uint8_t SWD_SPI_NextChunk(uint32_t remaining_bits)
{
  uint32_t rem_after_16;

  if (remaining_bits == 0U)
  {
    return 0U;
  }

  if (remaining_bits < 4U)
  {
    return 4U;
  }

  if (remaining_bits <= 16U)
  {
    return (uint8_t)remaining_bits;
  }

  rem_after_16 = remaining_bits - 16U;
  if (rem_after_16 >= 4U)
  {
    return 16U;
  }

  return (uint8_t)(16U - (4U - rem_after_16));
}

static void SWD_SPI_SetFrameBits(uint8_t bits)
{
  uint32_t dsize;

  if (bits < 4U)
  {
    bits = 4U;
  }
  else if (bits > 16U)
  {
    bits = 16U;
  }

  if (bits == s_swd_spi_bits)
  {
    return;
  }

  SPI_TypeDef *spi;

  SWD_SPI_EnsureReady();
  spi = hspi4.Instance;

  SWD_SPI_Disable(spi);
  dsize = ((uint32_t)bits - 1U) << SPI_CFG1_DSIZE_Pos;
  spi->CFG1 = (spi->CFG1 & ~SPI_CFG1_DSIZE) | dsize;
  hspi4.Init.DataSize = bits - 1U;
  s_swd_spi_bits = bits;
}

static HAL_StatusTypeDef SWD_SPI_TxFrame(uint16_t value, uint8_t bits)
{
  SPI_TypeDef *spi;

  SWD_SPI_SetFrameBits(bits);
  SWD_SPI_SwdioToOutput();
  spi = hspi4.Instance;
  SWD_SPI_SetLineTx(spi);

  SWD_SPI_ClearTransferFlags();
  SWD_SPI_SetTransferSize(spi, 1U);
  SWD_SPI_Enable(spi);
  spi->CR1 |= SPI_CR1_CSTART;

  if (SWD_SPI_WaitFlag(spi, SPI_FLAG_TXP) != HAL_OK)
  {
    SWD_SPI_ClearTransferFlags();
    SWD_SPI_Disable(spi);
    return HAL_TIMEOUT;
  }

  if (bits <= 8U)
  {
    *((__IO uint8_t *)&spi->TXDR) = (uint8_t)value;
  }
  else
  {
    *((__IO uint16_t *)&spi->TXDR) = value;
  }

  if (SWD_SPI_WaitFlag(spi, SPI_FLAG_EOT) != HAL_OK)
  {
    SWD_SPI_ClearTransferFlags();
    SWD_SPI_Disable(spi);
    return HAL_TIMEOUT;
  }

  SWD_SPI_ClearTransferFlags();
  SWD_SPI_Disable(spi);

  return HAL_OK;
}

static HAL_StatusTypeDef SWD_SPI_TxFrames(const uint16_t *values, uint32_t frame_count, uint8_t bits)
{
  uint32_t i;
  uint16_t mask;
  SPI_TypeDef *spi;

  if ((values == NULL) || (frame_count == 0U))
  {
    return HAL_ERROR;
  }

  mask = SWD_SPI_FrameMask(bits);

  SWD_SPI_SetFrameBits(bits);
  SWD_SPI_SwdioToOutput();
  spi = hspi4.Instance;
  SWD_SPI_SetLineTx(spi);

  SWD_SPI_ClearTransferFlags();
  SWD_SPI_SetTransferSize(spi, frame_count);
  SWD_SPI_Enable(spi);
  spi->CR1 |= SPI_CR1_CSTART;

  for (i = 0U; i < frame_count; i++)
  {
    if (SWD_SPI_WaitFlag(spi, SPI_FLAG_TXP) != HAL_OK)
    {
      SWD_SPI_ClearTransferFlags();
      SWD_SPI_Disable(spi);
      return HAL_TIMEOUT;
    }

    if (bits <= 8U)
    {
      *((__IO uint8_t *)&spi->TXDR) = (uint8_t)(values[i] & mask);
    }
    else
    {
      *((__IO uint16_t *)&spi->TXDR) = (uint16_t)(values[i] & mask);
    }
  }

  if (SWD_SPI_WaitFlag(spi, SPI_FLAG_EOT) != HAL_OK)
  {
    SWD_SPI_ClearTransferFlags();
    SWD_SPI_Disable(spi);
    return HAL_TIMEOUT;
  }

  SWD_SPI_ClearTransferFlags();
  SWD_SPI_Disable(spi);

  return HAL_OK;
}

static HAL_StatusTypeDef SWD_SPI_RxFrame(uint16_t *value, uint8_t bits)
{
  SPI_TypeDef *spi;

  if (value == NULL)
  {
    return HAL_ERROR;
  }

  SWD_SPI_SetFrameBits(bits);
  SWD_SPI_SwdioToInput();
  spi = hspi4.Instance;
  SWD_SPI_SetLineRx(spi);

  SWD_SPI_ClearTransferFlags();
  SWD_SPI_SetTransferSize(spi, 1U);
  SWD_SPI_Enable(spi);
  spi->CR1 |= SPI_CR1_CSTART;

  if (SWD_SPI_WaitFlag(spi, SPI_FLAG_RXP) != HAL_OK)
  {
    SWD_SPI_ClearTransferFlags();
    SWD_SPI_Disable(spi);
    return HAL_TIMEOUT;
  }

  if (bits <= 8U)
  {
    *value = *((__IO uint8_t *)&spi->RXDR);
  }
  else
  {
    *value = *((__IO uint16_t *)&spi->RXDR);
  }

  if (SWD_SPI_WaitFlag(spi, SPI_FLAG_EOT) != HAL_OK)
  {
    SWD_SPI_ClearTransferFlags();
    SWD_SPI_Disable(spi);
    return HAL_TIMEOUT;
  }

  SWD_SPI_ClearTransferFlags();
  SWD_SPI_Disable(spi);

  return HAL_OK;
}

static HAL_StatusTypeDef SWD_SPI_RxFrames(uint16_t *values, uint32_t frame_count, uint8_t bits)
{
  uint32_t i;
  SPI_TypeDef *spi;

  if ((values == NULL) || (frame_count == 0U))
  {
    return HAL_ERROR;
  }

  SWD_SPI_SetFrameBits(bits);
  SWD_SPI_SwdioToInput();
  spi = hspi4.Instance;
  SWD_SPI_SetLineRx(spi);

  SWD_SPI_ClearTransferFlags();
  SWD_SPI_SetTransferSize(spi, frame_count);
  SWD_SPI_Enable(spi);
  spi->CR1 |= SPI_CR1_CSTART;

  for (i = 0U; i < frame_count; i++)
  {
    if (SWD_SPI_WaitFlag(spi, SPI_FLAG_RXP) != HAL_OK)
    {
      SWD_SPI_ClearTransferFlags();
      SWD_SPI_Disable(spi);
      return HAL_TIMEOUT;
    }

    if (bits <= 8U)
    {
      values[i] = *((__IO uint8_t *)&spi->RXDR);
    }
    else
    {
      values[i] = *((__IO uint16_t *)&spi->RXDR);
    }
  }

  if (SWD_SPI_WaitFlag(spi, SPI_FLAG_EOT) != HAL_OK)
  {
    SWD_SPI_ClearTransferFlags();
    SWD_SPI_Disable(spi);
    return HAL_TIMEOUT;
  }

  SWD_SPI_ClearTransferFlags();
  SWD_SPI_Disable(spi);

  return HAL_OK;
}

static void SWD_SPI_UseGpioPins(uint32_t swdio_mode)
{
  uint32_t swdio_pin_mode;

  SWD_SPI_Disable(hspi4.Instance);

  swdio_pin_mode = (swdio_mode == GPIO_MODE_INPUT) ? SWD_SPI_PIN_MODE_INPUT : SWD_SPI_PIN_MODE_OUTPUT;

  /* Alternate-function selection remains latched while MODER switches between GPIO and AF. */
  SWD_SPI_SetPinMode(SWCLK_GPIO_Port, SWCLK_Pin, SWD_SPI_PIN_MODE_OUTPUT);
  SWD_SPI_SetPinMode(SWDIO_GPIO_Port, SWDIO_Pin, swdio_pin_mode);

  PIN_SWCLK_TCK_SET();
}

static void SWD_SPI_RestoreSpiPins(void)
{
  SWD_SPI_SetPinMode(SWCLK_GPIO_Port, SWCLK_Pin, SWD_SPI_PIN_MODE_AF);
  SWD_SPI_SetPinMode(SWDIO_GPIO_Port, SWDIO_Pin, SWD_SPI_PIN_MODE_AF);
}

static __STATIC_FORCEINLINE void SWD_GPIO_Delay(void)
{
  if (DAP_Data.fast_clock != 0U)
  {
    PIN_DELAY_FAST();
  }
  else
  {
    PIN_DELAY_SLOW(DAP_Data.clock_delay);
  }
}

static HAL_StatusTypeDef SWD_SPI_WriteBitsShort(const uint8_t *src, uint32_t bit_count, uint8_t pad_bit)
{
  uint32_t i;

  if (bit_count == 0U)
  {
    return HAL_OK;
  }

  SWD_SPI_UseGpioPins(GPIO_MODE_OUTPUT_PP);
  SWD_SPI_SwdioToOutput();

  for (i = 0U; i < bit_count; i++)
  {
    uint8_t bit = pad_bit;

    if (src != NULL)
    {
      bit = (uint8_t)((src[i >> 3] >> (i & 7U)) & 1U);
    }

    PIN_SWDIO_OUT(bit);
    PIN_SWCLK_TCK_CLR();
    SWD_GPIO_Delay();
    PIN_SWCLK_TCK_SET();
    SWD_GPIO_Delay();
  }

  SWD_SPI_RestoreSpiPins();
  return HAL_OK;
}

static HAL_StatusTypeDef SWD_SPI_ReadBitsShort(uint8_t *dst, uint32_t bit_count)
{
  uint32_t i;

  if ((dst == NULL) || (bit_count == 0U))
  {
    return HAL_OK;
  }

  memset(dst, 0, (size_t)((bit_count + 7U) >> 3));

  SWD_SPI_UseGpioPins(GPIO_MODE_INPUT);
  SWD_SPI_SwdioToInput();

  for (i = 0U; i < bit_count; i++)
  {
    PIN_SWCLK_TCK_CLR();
    SWD_GPIO_Delay();

    if (PIN_SWDIO_IN() != 0U)
    {
      dst[i >> 3] |= (uint8_t)(1U << (i & 7U));
    }

    PIN_SWCLK_TCK_SET();
    SWD_GPIO_Delay();
  }

  SWD_SPI_RestoreSpiPins();
  return HAL_OK;
}

static HAL_StatusTypeDef SWD_SPI_WriteValue33Fast(uint32_t value)
{
  SWD_SPI_SelectFastSpeed();

#if defined(SWD_SPI_WRITE_DATA_3X11) && (SWD_SPI_WRITE_DATA_3X11 != 0U)
  {
    uint16_t frames[3];

    /* SPI4 tops out at 16-bit frames, so keep the 33-bit data phase in one 3x11 burst. */
    frames[0] = (uint16_t)(value & 0x07FFU);
    frames[1] = (uint16_t)((value >> 11) & 0x07FFU);
    frames[2] = (uint16_t)((value >> 22) & 0x03FFU);
    frames[2] |= (uint16_t)(SWD_SPI_Parity32(value) << 10);

    return SWD_SPI_TxFrames(frames, 3U, 11U);
  }
#else
  HAL_StatusTypeDef ret;
  uint16_t frame;

  /* Conservative fallback: preserve the older 16 + 13 + 4 split. */
  frame = (uint16_t)(value & 0xFFFFU);
  ret = SWD_SPI_TxFrame(frame, 16U);
  if (ret != HAL_OK)
  {
    return ret;
  }

  frame = (uint16_t)((value >> 16) & 0x1FFFU);
  ret = SWD_SPI_TxFrame(frame, 13U);
  if (ret != HAL_OK)
  {
    return ret;
  }

  frame = (uint16_t)((value >> 29) & 0x07U);
  frame |= (uint16_t)(SWD_SPI_Parity32(value) << 3);
  return SWD_SPI_TxFrame(frame, 4U);
#endif
}

static __STATIC_FORCEINLINE void SWD_GPIO_SessionToOutput(void)
{
  SWD_SPI_SetPinMode(SWDIO_GPIO_Port, SWDIO_Pin, SWD_SPI_PIN_MODE_OUTPUT);
  SWD_SPI_SwdioToOutput();
}

static __STATIC_FORCEINLINE void SWD_GPIO_SessionToInput(void)
{
  SWD_SPI_SetPinMode(SWDIO_GPIO_Port, SWDIO_Pin, SWD_SPI_PIN_MODE_INPUT);
  SWD_SPI_SwdioToInput();
}

static void SWD_GPIO_WriteBitsValue(uint32_t value, uint32_t bit_count, uint8_t pad_bit)
{
  uint32_t i;

  for (i = 0U; i < bit_count; i++)
  {
    uint32_t bit = pad_bit;

    if (i < 32U)
    {
      bit = (value >> i) & 1U;
    }

    PIN_SWDIO_OUT(bit);
    PIN_SWCLK_TCK_CLR();
    SWD_GPIO_Delay();
    PIN_SWCLK_TCK_SET();
    SWD_GPIO_Delay();
  }
}

static uint8_t SWD_GPIO_ReadAckBits(uint32_t turn, uint8_t is_write)
{
  uint32_t i;
  uint32_t count = is_write ? ((turn << 1U) + 3U) : (turn + 3U);
  uint8_t ack = 0U;

  for (i = 0U; i < count; i++)
  {
    PIN_SWCLK_TCK_CLR();
    SWD_GPIO_Delay();

    if ((i >= turn) && (i < (turn + 3U)) && (PIN_SWDIO_IN() != 0U))
    {
      ack |= (uint8_t)(1U << (i - turn));
    }

    PIN_SWCLK_TCK_SET();
    SWD_GPIO_Delay();
  }

  return ack;
}

static void SWD_GPIO_ReadDataBits(uint32_t total_bits, uint32_t *value, uint32_t *parity)
{
  uint32_t i;
  uint32_t data_value = 0U;
  uint32_t data_parity = 0U;

  for (i = 0U; i < total_bits; i++)
  {
    PIN_SWCLK_TCK_CLR();
    SWD_GPIO_Delay();

    if (PIN_SWDIO_IN() != 0U)
    {
      if (i < 32U)
      {
        data_value |= (1UL << i);
      }
      else if (i == 32U)
      {
        data_parity = 1U;
      }
    }

    PIN_SWCLK_TCK_SET();
    SWD_GPIO_Delay();
  }

  if (value != NULL)
  {
    *value = data_value;
  }
  if (parity != NULL)
  {
    *parity = data_parity;
  }
}

static void SWD_GPIO_DrainBits(uint32_t bit_count)
{
  uint32_t i;

  for (i = 0U; i < bit_count; i++)
  {
    PIN_SWCLK_TCK_CLR();
    SWD_GPIO_Delay();
    (void)PIN_SWDIO_IN();
    PIN_SWCLK_TCK_SET();
    SWD_GPIO_Delay();
  }
}

static uint8_t SWD_SPI_WriteTransferMixed(uint8_t request_packet, uint32_t request, uint32_t value)
{
  HAL_StatusTypeDef ret;
  uint32_t ack = DAP_TRANSFER_ERROR;
  uint32_t turn = DAP_Data.swd_conf.turnaround;

  SWD_SPI_UseGpioPins(GPIO_MODE_OUTPUT_PP);
  SWD_GPIO_SessionToOutput();
  SWD_GPIO_WriteBitsValue(request_packet, 8U, 1U);

  SWD_GPIO_SessionToInput();
  ack = SWD_GPIO_ReadAckBits(turn, 1U);

  if (ack == DAP_TRANSFER_OK)
  {
    SWD_SPI_RestoreSpiPins();
    ret = SWD_SPI_WriteValue33Fast(value);
    if (ret != HAL_OK)
    {
      goto transfer_error;
    }

    if ((request & DAP_TRANSFER_TIMESTAMP) != 0U)
    {
      DAP_Data.timestamp = TIMESTAMP_GET();
    }

    if (DAP_Data.transfer.idle_cycles != 0U)
    {
      SWD_SPI_UseGpioPins(GPIO_MODE_OUTPUT_PP);
      SWD_GPIO_SessionToOutput();
      SWD_GPIO_WriteBitsValue(0U, DAP_Data.transfer.idle_cycles, 0U);
      SWD_SPI_RestoreSpiPins();
    }
  }
  else if ((ack == DAP_TRANSFER_WAIT) || (ack == DAP_TRANSFER_FAULT))
  {
    if (DAP_Data.swd_conf.data_phase != 0U)
    {
      SWD_GPIO_SessionToOutput();
      SWD_GPIO_WriteBitsValue(0U, 33U, 0U);
    }
    SWD_SPI_RestoreSpiPins();
  }
  else
  {
    SWD_GPIO_DrainBits(33U);
    SWD_SPI_RestoreSpiPins();
  }

  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);

  return (uint8_t)ack;

transfer_error:
  SWD_SPI_RestoreSpiPins();
  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);
  return DAP_TRANSFER_ERROR;
}

static uint8_t SWD_SPI_WriteTransferFast(uint8_t request_packet, uint32_t request, uint32_t value)
{
  HAL_StatusTypeDef ret;
  uint8_t rx_buf[5];
  uint16_t ack_frame = 0U;
  uint32_t ack = DAP_TRANSFER_ERROR;
  uint32_t turn = DAP_Data.swd_conf.turnaround;

  SWD_SPI_SelectProtocolSpeed();
  ret = SWD_SPI_TxFrame(request_packet, 8U);
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }

  ret = SWD_SPI_RxFrame(&ack_frame, (uint8_t)((turn << 1U) + 3U));
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }
  ack = (ack_frame >> turn) & 0x07U;

  if (ack == DAP_TRANSFER_OK)
  {
    ret = SWD_SPI_WriteValue33Fast(value);
    if (ret != HAL_OK)
    {
      goto transfer_error;
    }

    if ((request & DAP_TRANSFER_TIMESTAMP) != 0U)
    {
      DAP_Data.timestamp = TIMESTAMP_GET();
    }

    if (DAP_Data.transfer.idle_cycles != 0U)
    {
      SWD_SPI_SelectProtocolSpeed();
      ret = SWD_SPI_WriteBits(NULL, DAP_Data.transfer.idle_cycles, 0U);
      if (ret != HAL_OK)
      {
        goto transfer_error;
      }
    }
  }
  else if ((ack == DAP_TRANSFER_WAIT) || (ack == DAP_TRANSFER_FAULT))
  {
    if (DAP_Data.swd_conf.data_phase != 0U)
    {
      SWD_SPI_SelectProtocolSpeed();
      ret = SWD_SPI_WriteBits(NULL, 33U, 0U);
      if (ret != HAL_OK)
      {
        goto transfer_error;
      }
    }
  }
  else
  {
    memset(rx_buf, 0, sizeof(rx_buf));
    SWD_SPI_SelectProtocolSpeed();
    ret = SWD_SPI_ReadBits(rx_buf, 33U);
    if (ret != HAL_OK)
    {
      goto transfer_error;
    }
  }

  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);

  return (uint8_t)ack;

transfer_error:
  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);
  return DAP_TRANSFER_ERROR;
}

static uint8_t SWD_SPI_WriteTransferSelected(uint8_t request_packet, uint32_t request, uint32_t value)
{
#if defined(SWD_SPI_WRITE_ACCEL) && (SWD_SPI_WRITE_ACCEL != 0U)
  if (s_swd_profile_cfg->write_accel != 0U)
  {
    return SWD_SPI_WriteTransferFast(request_packet, request, value);
  }

  return SWD_SPI_WriteTransferMixed(request_packet, request, value);
#else
  return SWD_SPI_WriteTransferMixed(request_packet, request, value);
#endif
}

static uint8_t SWD_SPI_ReadTransferTurn1FastNoIdle(uint8_t request_packet, uint32_t *data)
{
  HAL_StatusTypeDef ret;
  uint16_t frames[2];
  uint16_t tail = 0U;
  uint32_t ack;
  uint32_t value;
  uint32_t parity;

  SWD_SPI_SelectProtocolSpeed();
  ret = SWD_SPI_TxFrame(request_packet, 8U);
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }

  ret = SWD_SPI_RxFrames(frames, 2U, 16U);
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }

  ret = SWD_SPI_RxFrame(&tail, 6U);
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }

  ack = (frames[0] >> 1) & 0x07U;
  if (ack == DAP_TRANSFER_OK)
  {
    value = ((uint32_t)(frames[0] >> 4) & 0x0FFFU) |
            ((uint32_t)frames[1] << 12) |
            (((uint32_t)tail & 0x0FU) << 28);
    parity = ((uint32_t)tail >> 4) & 0x01U;

    if ((SWD_SPI_Parity32(value) ^ parity) != 0U)
    {
      ack = DAP_TRANSFER_ERROR;
    }
    else if (data != NULL)
    {
      *data = value;
    }
  }

  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);
  return (uint8_t)ack;

transfer_error:
  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);
  return DAP_TRANSFER_ERROR;
}

static uint8_t SWD_SPI_ReadTransferTurn1Fast(uint8_t request_packet, uint32_t request, uint32_t *data)
{
  uint8_t ack;

  ack = SWD_SPI_ReadTransferTurn1FastNoIdle(request_packet, data);
  if (ack == DAP_TRANSFER_OK)
  {
    if ((request & DAP_TRANSFER_TIMESTAMP) != 0U)
    {
      DAP_Data.timestamp = TIMESTAMP_GET();
    }

    if (DAP_Data.transfer.idle_cycles != 0U)
    {
      SWD_SPI_SelectProtocolSpeed();
      if (SWD_SPI_WriteBits(NULL, DAP_Data.transfer.idle_cycles, 0U) != HAL_OK)
      {
        return DAP_TRANSFER_ERROR;
      }
    }
  }

  return ack;
}

static uint8_t SWD_SPI_ReadTransferTurn1FastNoIdleRetry(uint8_t request_packet, uint32_t *data, uint32_t retry_count)
{
  uint8_t response;

  do
  {
    response = SWD_SPI_ReadTransferTurn1FastNoIdle(request_packet, data);
  } while ((response == DAP_TRANSFER_WAIT) && retry_count-- && !DAP_TransferAbort);

  return response;
}

static uint8_t SWD_SPI_ReadTransferProtocol(uint8_t request_packet, uint32_t request, uint32_t *data)
{
  HAL_StatusTypeDef ret;
  uint8_t rx_buf[6];
  uint16_t ack_frame = 0U;
  uint32_t ack = DAP_TRANSFER_ERROR;
  uint32_t turn = DAP_Data.swd_conf.turnaround;
  uint32_t value = 0U;
  uint32_t parity = 0U;

#if defined(SWD_SPI_READ_TURN1_FAST) && (SWD_SPI_READ_TURN1_FAST != 0U) && defined(SWD_SPI_READ_DATA_ACCEL) && (SWD_SPI_READ_DATA_ACCEL != 0U)
  if ((s_swd_profile_cfg->read_turn1_fast != 0U) &&
      (s_swd_profile_cfg->read_data_accel != 0U) &&
      (turn == 1U) &&
      (DAP_Data.swd_conf.data_phase != 0U))
  {
    return SWD_SPI_ReadTransferTurn1Fast(request_packet, request, data);
  }
#endif

  SWD_SPI_SelectProtocolSpeed();
  ret = SWD_SPI_TxFrame(request_packet, 8U);
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }

#if defined(SWD_SPI_READ_DATA_ACCEL) && (SWD_SPI_READ_DATA_ACCEL != 0U)
  if (s_swd_profile_cfg->read_data_accel != 0U)
  {
    memset(rx_buf, 0, sizeof(rx_buf));

    if (DAP_Data.swd_conf.data_phase != 0U)
    {
      SWD_SPI_SelectProtocolSpeed();
      ret = SWD_SPI_ReadBits(rx_buf, (turn << 1U) + 36U);
      if (ret != HAL_OK)
      {
        goto transfer_error;
      }

      ack = SWD_SPI_GetBits(rx_buf, turn, 3U);
      if (ack == DAP_TRANSFER_OK)
      {
        value = SWD_SPI_GetBits(rx_buf, turn + 3U, 32U);
        parity = SWD_SPI_GetBits(rx_buf, turn + 35U, 1U);
        if ((SWD_SPI_Parity32(value) ^ parity) != 0U)
        {
          ack = DAP_TRANSFER_ERROR;
        }
        else if (data != NULL)
        {
          *data = value;
        }

        if ((request & DAP_TRANSFER_TIMESTAMP) != 0U)
        {
          DAP_Data.timestamp = TIMESTAMP_GET();
        }

        if (DAP_Data.transfer.idle_cycles != 0U)
        {
          SWD_SPI_SelectProtocolSpeed();
          ret = SWD_SPI_WriteBits(NULL, DAP_Data.transfer.idle_cycles, 0U);
          if (ret != HAL_OK)
          {
            goto transfer_error;
          }
        }
      }
    }
    else
    {
      ret = SWD_SPI_RxFrame(&ack_frame, (uint8_t)(turn + 3U));
      if (ret != HAL_OK)
      {
        goto transfer_error;
      }
      ack = (ack_frame >> turn) & 0x07U;

      if (ack == DAP_TRANSFER_OK)
      {
        SWD_SPI_SelectProtocolSpeed();
        ret = SWD_SPI_ReadBits(rx_buf, 33U + turn);
        if (ret != HAL_OK)
        {
          goto transfer_error;
        }

        value = SWD_SPI_GetBits(rx_buf, 0U, 32U);
        parity = SWD_SPI_GetBits(rx_buf, 32U, 1U);
        if ((SWD_SPI_Parity32(value) ^ parity) != 0U)
        {
          ack = DAP_TRANSFER_ERROR;
        }
        else if (data != NULL)
        {
          *data = value;
        }

        if ((request & DAP_TRANSFER_TIMESTAMP) != 0U)
        {
          DAP_Data.timestamp = TIMESTAMP_GET();
        }

        if (DAP_Data.transfer.idle_cycles != 0U)
        {
          SWD_SPI_SelectProtocolSpeed();
          ret = SWD_SPI_WriteBits(NULL, DAP_Data.transfer.idle_cycles, 0U);
          if (ret != HAL_OK)
          {
            goto transfer_error;
          }
        }
      }
      else if ((ack == DAP_TRANSFER_WAIT) || (ack == DAP_TRANSFER_FAULT))
      {
        if (turn != 0U)
        {
          SWD_SPI_SelectProtocolSpeed();
          ret = SWD_SPI_ReadBits(rx_buf, turn);
          if (ret != HAL_OK)
          {
            goto transfer_error;
          }
        }
      }
      else
      {
        SWD_SPI_SelectProtocolSpeed();
        ret = SWD_SPI_ReadBits(rx_buf, turn + 33U);
        if (ret != HAL_OK)
        {
          goto transfer_error;
        }
      }
    }
  }
  else
#endif
  {
    ret = SWD_SPI_RxFrame(&ack_frame, (uint8_t)(turn + 3U));
    if (ret != HAL_OK)
    {
      goto transfer_error;
    }
    ack = (ack_frame >> turn) & 0x07U;

    SWD_SPI_UseGpioPins(GPIO_MODE_INPUT);

    if (ack == DAP_TRANSFER_OK)
    {
      SWD_GPIO_ReadDataBits(33U + turn, &value, &parity);
      if ((SWD_SPI_Parity32(value) ^ parity) != 0U)
      {
        ack = DAP_TRANSFER_ERROR;
      }
      else if (data != NULL)
      {
        *data = value;
      }

      if ((request & DAP_TRANSFER_TIMESTAMP) != 0U)
      {
        DAP_Data.timestamp = TIMESTAMP_GET();
      }

      if (DAP_Data.transfer.idle_cycles != 0U)
      {
        SWD_GPIO_SessionToOutput();
        SWD_GPIO_WriteBitsValue(0U, DAP_Data.transfer.idle_cycles, 0U);
      }
    }
    else if ((ack == DAP_TRANSFER_WAIT) || (ack == DAP_TRANSFER_FAULT))
    {
      if (DAP_Data.swd_conf.data_phase != 0U)
      {
        SWD_GPIO_DrainBits(33U + turn);
      }
      else if (turn != 0U)
      {
        SWD_GPIO_DrainBits(turn);
      }
    }
    else
    {
      SWD_GPIO_DrainBits(turn + 33U);
    }

    SWD_SPI_RestoreSpiPins();
  }

  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);

  return (uint8_t)ack;

transfer_error:
#if defined(SWD_SPI_READ_DATA_ACCEL) && (SWD_SPI_READ_DATA_ACCEL != 0U)
  if (s_swd_profile_cfg->read_data_accel == 0U)
  {
    SWD_SPI_RestoreSpiPins();
  }
#else
  SWD_SPI_RestoreSpiPins();
#endif
  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);
  return DAP_TRANSFER_ERROR;
}

static uint8_t SWD_GPIO_ReadTransferMixed(uint8_t request_packet, uint32_t request, uint32_t *data)
{
  uint32_t ack = DAP_TRANSFER_ERROR;
  uint32_t turn = DAP_Data.swd_conf.turnaround;
  uint32_t value = 0U;
  uint32_t parity = 0U;

  SWD_SPI_UseGpioPins(GPIO_MODE_OUTPUT_PP);
  SWD_GPIO_SessionToOutput();
  SWD_GPIO_WriteBitsValue(request_packet, 8U, 1U);

  SWD_GPIO_SessionToInput();
  ack = SWD_GPIO_ReadAckBits(turn, 0U);

  if (ack == DAP_TRANSFER_OK)
  {
    SWD_GPIO_ReadDataBits(33U + turn, &value, &parity);
    if ((SWD_SPI_Parity32(value) ^ parity) != 0U)
    {
      ack = DAP_TRANSFER_ERROR;
    }
    else if (data != NULL)
    {
      *data = value;
    }

    if ((request & DAP_TRANSFER_TIMESTAMP) != 0U)
    {
      DAP_Data.timestamp = TIMESTAMP_GET();
    }

    if (DAP_Data.transfer.idle_cycles != 0U)
    {
      SWD_GPIO_SessionToOutput();
      SWD_GPIO_WriteBitsValue(0U, DAP_Data.transfer.idle_cycles, 0U);
    }
  }
  else if ((ack == DAP_TRANSFER_WAIT) || (ack == DAP_TRANSFER_FAULT))
  {
    if (DAP_Data.swd_conf.data_phase != 0U)
    {
      SWD_GPIO_DrainBits(33U + turn);
    }
    else if (turn != 0U)
    {
      SWD_GPIO_DrainBits(turn);
    }
  }
  else
  {
    SWD_GPIO_DrainBits(turn + 33U);
  }

  SWD_SPI_RestoreSpiPins();
  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);

  return (uint8_t)ack;
}

static HAL_StatusTypeDef SWD_SPI_WriteBits(const uint8_t *src, uint32_t bit_count, uint8_t pad_bit)
{
  HAL_StatusTypeDef ret;
  uint32_t bit_pos = 0U;

  SWD_SPI_EnsureReady();

  while ((bit_count - bit_pos) >= 4U)
  {
    uint8_t chunk = SWD_SPI_NextChunk(bit_count - bit_pos);
    uint16_t frame = 0U;
    uint32_t byte_pos = bit_pos >> 3;
    uint32_t i;
    uint8_t byte_aligned = (uint8_t)((bit_pos & 7U) == 0U);

    if (src == NULL)
    {
      if (pad_bit != 0U)
      {
        frame = SWD_SPI_FrameMask(chunk);
      }
    }
    else if (byte_aligned != 0U)
    {
      frame = (uint16_t)src[byte_pos];
      if (chunk > 8U)
      {
        frame |= (uint16_t)((uint16_t)src[byte_pos + 1U] << 8);
      }
      frame &= SWD_SPI_FrameMask(chunk);
    }
    else
    {
      for (i = 0U; i < (uint32_t)chunk; i++)
      {
        uint8_t bit = (uint8_t)((src[(bit_pos + i) >> 3] >> ((bit_pos + i) & 7U)) & 1U);

        if (bit != 0U)
        {
          frame |= (uint16_t)(1U << i);
        }
      }
    }

    ret = SWD_SPI_TxFrame(frame, chunk);
    if (ret != HAL_OK)
    {
      return ret;
    }

    bit_pos += chunk;
  }

  if (bit_pos < bit_count)
  {
    uint32_t tail = bit_count - bit_pos;

    if (src != NULL)
    {
      uint8_t tail_bits = 0U;
      uint32_t i;

      for (i = 0U; i < tail; i++)
      {
        uint8_t bit = (uint8_t)((src[(bit_pos + i) >> 3] >> ((bit_pos + i) & 7U)) & 1U);
        if (bit != 0U)
        {
          tail_bits |= (uint8_t)(1U << i);
        }
      }

      ret = SWD_SPI_WriteBitsShort(&tail_bits, tail, pad_bit);
    }
    else
    {
      ret = SWD_SPI_WriteBitsShort(NULL, tail, pad_bit);
    }

    if (ret != HAL_OK)
    {
      return ret;
    }
  }

  return HAL_OK;
}

static HAL_StatusTypeDef SWD_SPI_ReadBits(uint8_t *dst, uint32_t bit_count)
{
  HAL_StatusTypeDef ret;
  uint32_t bit_pos = 0U;

  if ((dst == NULL) || (bit_count == 0U))
  {
    return HAL_OK;
  }

  memset(dst, 0, (size_t)((bit_count + 7U) >> 3));
  SWD_SPI_EnsureReady();

  while ((bit_count - bit_pos) >= 4U)
  {
    uint8_t chunk = SWD_SPI_NextChunk(bit_count - bit_pos);
    uint16_t frame = 0U;
    uint32_t byte_pos = bit_pos >> 3;
    uint32_t i;
    uint8_t byte_aligned = (uint8_t)((bit_pos & 7U) == 0U);

    ret = SWD_SPI_RxFrame(&frame, chunk);
    if (ret != HAL_OK)
    {
      return ret;
    }

    if (byte_aligned != 0U)
    {
      dst[byte_pos] = (uint8_t)(frame & 0xFFU);
      if (chunk > 8U)
      {
        uint32_t high_bits = chunk - 8U;
        uint32_t high_mask = (high_bits >= 8U) ? 0xFFU : ((1UL << high_bits) - 1UL);
        dst[byte_pos + 1U] = (uint8_t)((frame >> 8) & high_mask);
      }
      else
      {
        dst[byte_pos] &= (uint8_t)SWD_SPI_FrameMask(chunk);
      }
    }
    else
    {
      for (i = 0U; i < (uint32_t)chunk; i++)
      {
        if (((frame >> i) & 1U) != 0U)
        {
          dst[(bit_pos + i) >> 3] |= (uint8_t)(1U << ((bit_pos + i) & 7U));
        }
      }
    }

    bit_pos += chunk;
  }

  if (bit_pos < bit_count)
  {
    uint32_t tail = bit_count - bit_pos;
    uint8_t tail_bits = 0U;
    uint32_t i;

    ret = SWD_SPI_ReadBitsShort(&tail_bits, tail);
    if (ret != HAL_OK)
    {
      return ret;
    }

    for (i = 0U; i < tail; i++)
    {
      if (((tail_bits >> i) & 1U) != 0U)
      {
        dst[(bit_pos + i) >> 3] |= (uint8_t)(1U << ((bit_pos + i) & 7U));
      }
    }
  }

  return HAL_OK;
}
void SWD_SPI_SetClock(uint32_t clock_hz)
{
  uint32_t protocol_target_hz;
  uint32_t protocol_prescaler;
  uint32_t fast_prescaler;

  if (clock_hz == 0U)
  {
    return;
  }

  s_swd_requested_clock_hz = clock_hz;
  protocol_target_hz = clock_hz;
#if defined(SWD_SPI_PROTOCOL_BOOST_CLOCK)
  if ((s_swd_profile_cfg->protocol_boost_clock != 0U) &&
      (protocol_target_hz < s_swd_profile_cfg->protocol_boost_clock))
  {
    protocol_target_hz = s_swd_profile_cfg->protocol_boost_clock;
  }
#endif

  protocol_prescaler = SWD_SPI_SelectPrescaler(protocol_target_hz);

  if (s_swd_profile_cfg->max_clock != 0U)
  {
    fast_prescaler = SWD_SPI_SelectPrescaler(s_swd_profile_cfg->max_clock);
  }
  else
  {
    fast_prescaler = protocol_prescaler;
  }

  if ((protocol_prescaler == s_swd_spi_protocol_prescaler) &&
      (fast_prescaler == s_swd_spi_fast_prescaler))
  {
    return;
  }

  s_swd_spi_protocol_prescaler = protocol_prescaler;
  s_swd_spi_fast_prescaler = fast_prescaler;

  if (s_swd_spi_ready != 0U)
  {
    SWD_SPI_SelectProtocolSpeed();
  }
}

// Generate SWJ Sequence
#if ((DAP_SWD != 0) || (DAP_JTAG != 0))
void SWJ_Sequence(uint32_t count, const uint8_t *data)
{
  (void)SWD_SPI_WriteBitsShort(data, count, 1U);
}
#endif

// Generate SWD Sequence
#if (DAP_SWD != 0)
void SWD_Sequence(uint32_t info, const uint8_t *swdo, uint8_t *swdi)
{
  uint32_t count;

  count = info & SWD_SEQUENCE_CLK;
  if (count == 0U)
  {
    count = 64U;
  }

  if ((info & SWD_SEQUENCE_DIN) != 0U)
  {
    (void)SWD_SPI_ReadBitsShort(swdi, count);
  }
  else
  {
    (void)SWD_SPI_WriteBitsShort(swdo, count, 1U);
  }
}
#endif

#if (DAP_SWD != 0)
uint8_t SWD_Transfer(uint32_t request, uint32_t *data)
{
  uint8_t request_packet;
  uint32_t value = 0U;
  uint8_t is_read = (request & DAP_TRANSFER_RnW) != 0U;

  request_packet = SWD_SPI_BuildRequestPacket(request);

  if (is_read == 0U)
  {
    value = (data != NULL) ? *data : 0U;
    return SWD_SPI_WriteTransferSelected(request_packet, request, value);
  }

#if defined(SWD_SPI_READ_PROTOCOL_ACCEL) && (SWD_SPI_READ_PROTOCOL_ACCEL != 0U)
  if (s_swd_profile_cfg->read_protocol_accel != 0U)
  {
    return SWD_SPI_ReadTransferProtocol(request_packet, request, data);
  }

  return SWD_GPIO_ReadTransferMixed(request_packet, request, data);
#else
  return SWD_GPIO_ReadTransferMixed(request_packet, request, data);
#endif
}
#endif /* (DAP_SWD != 0) */

#if (DAP_SWD != 0)
uint8_t SWD_TransferReadRetryFast(uint32_t request, uint32_t *data, uint32_t retry_count)
{
  uint8_t request_packet;

  if ((request & DAP_TRANSFER_RnW) == 0U)
  {
    return SWD_Transfer(request, data);
  }

  request_packet = SWD_SPI_BuildRequestPacket(request);
  return SWD_SPI_ReadTransferPreparedRetry(request_packet, request, data, retry_count);
}
#endif /* (DAP_SWD != 0) */

#if (DAP_SWD != 0)
uint8_t SWD_TransferReadMatchRetryFast(uint32_t request, uint32_t *data, uint32_t match_value, uint32_t match_mask, uint32_t match_retry, uint32_t retry_count)
{
  uint8_t request_packet;
  uint8_t response;
  uint8_t is_ap_read;
  uint32_t value = 0U;

  if ((request & DAP_TRANSFER_RnW) == 0U)
  {
    return SWD_Transfer(request, data);
  }

  request_packet = SWD_SPI_BuildRequestPacket(request);
  is_ap_read = ((request & DAP_TRANSFER_APnDP) != 0U) ? 1U : 0U;

#if defined(SWD_SPI_READ_TURN1_FAST) && (SWD_SPI_READ_TURN1_FAST != 0U) && defined(SWD_SPI_READ_DATA_ACCEL) && (SWD_SPI_READ_DATA_ACCEL != 0U)
  if ((s_swd_profile_cfg->read_turn1_fast != 0U) &&
      (s_swd_profile_cfg->read_data_accel != 0U) &&
      (DAP_Data.swd_conf.turnaround == 1U) &&
      (DAP_Data.swd_conf.data_phase != 0U) &&
      (DAP_Data.transfer.idle_cycles == 0U) &&
      ((request & DAP_TRANSFER_TIMESTAMP) == 0U))
  {
    if (is_ap_read != 0U)
    {
      response = SWD_SPI_ReadTransferTurn1FastNoIdleRetry(request_packet, NULL, retry_count);
      if (response != DAP_TRANSFER_OK)
      {
        return response;
      }
    }

    do
    {
      response = SWD_SPI_ReadTransferTurn1FastNoIdleRetry(request_packet, &value, retry_count);
      if (response != DAP_TRANSFER_OK)
      {
        return response;
      }
    } while (((value & match_mask) != match_value) && match_retry-- && !DAP_TransferAbort);
  }
  else
#endif
  {
    if (is_ap_read != 0U)
    {
      response = SWD_SPI_ReadTransferPreparedRetry(request_packet, request, NULL, retry_count);
      if (response != DAP_TRANSFER_OK)
      {
        return response;
      }
    }

    do
    {
      response = SWD_SPI_ReadTransferPreparedRetry(request_packet, request, &value, retry_count);
      if (response != DAP_TRANSFER_OK)
      {
        return response;
      }
    } while (((value & match_mask) != match_value) && match_retry-- && !DAP_TransferAbort);
  }

  if (data != NULL)
  {
    *data = value;
  }

  if ((value & match_mask) != match_value)
  {
    response |= DAP_TRANSFER_MISMATCH;
  }

  return response;
}
#endif /* (DAP_SWD != 0) */

#if (DAP_SWD != 0)
uint8_t SWD_TransferBlockWriteFast(uint32_t request, const uint8_t *write_data, uint32_t request_count, uint32_t *completed_count)
{
  uint8_t request_packet;
  uint8_t response = DAP_TRANSFER_OK;
  uint32_t value;
  uint32_t count = 0U;
  uint32_t retry;

  if ((write_data == NULL) || (completed_count == NULL))
  {
    return DAP_TRANSFER_ERROR;
  }

  request_packet = SWD_SPI_BuildRequestPacket(request);

  while (request_count-- != 0U)
  {
    value = (uint32_t)(write_data[0] <<  0) |
            (uint32_t)(write_data[1] <<  8) |
            (uint32_t)(write_data[2] << 16) |
            (uint32_t)(write_data[3] << 24);

    retry = DAP_Data.transfer.retry_count;
    do
    {
      response = SWD_SPI_WriteTransferSelected(request_packet, request, value);
    } while ((response == DAP_TRANSFER_WAIT) && retry-- && !DAP_TransferAbort);

    if (response != DAP_TRANSFER_OK)
    {
      break;
    }

    write_data += 4;
    count++;
  }

  *completed_count = count;
  return response;
}

uint8_t SWD_TransferBlockReadFast(uint32_t request, uint8_t *read_data, uint32_t request_count, uint32_t *completed_count)
{
  uint8_t request_packet;
  uint8_t rdbuff_packet = 0U;
  uint8_t response = DAP_TRANSFER_OK;
  uint8_t is_ap_read;
  uint32_t count = 0U;
  uint32_t retry;
  uint32_t data = 0U;
  uint32_t current_request;
  uint8_t current_packet;

  if ((read_data == NULL) || (completed_count == NULL))
  {
    return DAP_TRANSFER_ERROR;
  }

  *completed_count = 0U;
  if (request_count == 0U)
  {
    return DAP_TRANSFER_OK;
  }

  request_packet = SWD_SPI_BuildRequestPacket(request);
  is_ap_read = (((request & DAP_TRANSFER_APnDP) != 0U) && ((request & DAP_TRANSFER_RnW) != 0U)) ? 1U : 0U;

  if (is_ap_read != 0U)
  {
    rdbuff_packet = SWD_SPI_BuildRequestPacket(DP_RDBUFF | DAP_TRANSFER_RnW);
    retry = DAP_Data.transfer.retry_count;
    response = SWD_SPI_ReadTransferPreparedRetry(request_packet, request, NULL, retry);

    if (response != DAP_TRANSFER_OK)
    {
      return response;
    }
  }

  while (request_count-- != 0U)
  {
    current_request = request;
    current_packet = request_packet;

    if ((is_ap_read != 0U) && (request_count == 0U))
    {
      current_request = DP_RDBUFF | DAP_TRANSFER_RnW;
      current_packet = rdbuff_packet;
    }

    retry = DAP_Data.transfer.retry_count;
    response = SWD_SPI_ReadTransferPreparedRetry(current_packet, current_request, &data, retry);

    if (response != DAP_TRANSFER_OK)
    {
      break;
    }

    read_data[0] = (uint8_t)(data >> 0);
    read_data[1] = (uint8_t)(data >> 8);
    read_data[2] = (uint8_t)(data >> 16);
    read_data[3] = (uint8_t)(data >> 24);
    read_data += 4;
    count++;
  }

  *completed_count = count;
  return response;
}
#endif /* (DAP_SWD != 0) */
