$ErrorActionPreference = 'Stop'
$enc = [System.Text.Encoding]::GetEncoding(936)
$p = 'E:\Github\H750\USER\keil_pack\Source\SW_DP.c'
$s = [System.IO.File]::ReadAllText($p, $enc).Replace("`r`n", "`n")

$old = @'
static uint8_t SWD_SPI_ReadTransferProtocol(uint8_t request_packet, uint32_t request, uint32_t *data)
{
  HAL_StatusTypeDef ret;
  uint8_t rx_buf[5];
  uint16_t ack_frame = 0U;
  uint32_t ack = DAP_TRANSFER_ERROR;
  uint32_t turn = DAP_Data.swd_conf.turnaround;
  uint32_t value = 0U;
  uint32_t parity = 0U;

  SWD_SPI_SelectProtocolSpeed();
  ret = SWD_SPI_TxFrame(request_packet, 8U);
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }

  ret = SWD_SPI_RxFrame(&ack_frame, (uint8_t)(turn + 3U));
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }
  ack = (ack_frame >> turn) & 0x07U;

#if defined(SWD_SPI_READ_DATA_ACCEL) && (SWD_SPI_READ_DATA_ACCEL != 0U)
  memset(rx_buf, 0, sizeof(rx_buf));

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
    if (DAP_Data.swd_conf.data_phase != 0U)
    {
      SWD_SPI_SelectProtocolSpeed();
      ret = SWD_SPI_ReadBits(rx_buf, 33U + turn);
      if (ret != HAL_OK)
      {
        goto transfer_error;
      }
    }
    else if (turn != 0U)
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
#else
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
#endif

  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);

  return (uint8_t)ack;

transfer_error:
#if !defined(SWD_SPI_READ_DATA_ACCEL) || (SWD_SPI_READ_DATA_ACCEL == 0U)
  SWD_SPI_RestoreSpiPins();
#endif
  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);
  return DAP_TRANSFER_ERROR;
}
'@

$new = @'
static uint8_t SWD_SPI_ReadTransferProtocol(uint8_t request_packet, uint32_t request, uint32_t *data)
{
  HAL_StatusTypeDef ret;
  uint8_t rx_buf[6];
  uint16_t ack_frame = 0U;
  uint32_t ack = DAP_TRANSFER_ERROR;
  uint32_t turn = DAP_Data.swd_conf.turnaround;
  uint32_t value = 0U;
  uint32_t parity = 0U;

  SWD_SPI_SelectProtocolSpeed();
  ret = SWD_SPI_TxFrame(request_packet, 8U);
  if (ret != HAL_OK)
  {
    goto transfer_error;
  }

#if defined(SWD_SPI_READ_DATA_ACCEL) && (SWD_SPI_READ_DATA_ACCEL != 0U)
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
#else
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
#endif

  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);

  return (uint8_t)ack;

transfer_error:
#if !defined(SWD_SPI_READ_DATA_ACCEL) || (SWD_SPI_READ_DATA_ACCEL == 0U)
  SWD_SPI_RestoreSpiPins();
#endif
  SWD_SPI_SwdioToOutput();
  PIN_SWDIO_OUT(1U);
  return DAP_TRANSFER_ERROR;
}
'@

if (-not $s.Contains($old)) {
  throw 'target function not found'
}

$s = $s.Replace($old, $new)
[System.IO.File]::WriteAllText($p, $s.Replace("`n", "`r`n"), $enc)
