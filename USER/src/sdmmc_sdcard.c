#include "sdmmc_sdcard.h"

/* SD句柄 */
SD_HandleTypeDef g_sd_handle = {0};
HAL_SD_CardInfoTypeDef g_sd_card_info_struct = {0};

/**
 * @brief   初始化SD卡
 * @param   无
 * @retval  无
 */
uint8_t sd_init(void)
{
    g_sd_handle.Instance = SDMMC1;
    g_sd_handle.Init.ClockEdge = SDMMC_CLOCK_EDGE_RISING;                       /* 时钟相位 */
    g_sd_handle.Init.ClockPowerSave = SDMMC_CLOCK_POWER_SAVE_DISABLE;           /* 节能模式 */
    g_sd_handle.Init.BusWide = SDMMC_BUS_WIDE_4B;                               /* 宽总线模式 */
    g_sd_handle.Init.HardwareFlowControl = SDMMC_HARDWARE_FLOW_CONTROL_ENABLE;  /* 硬件流控 */
    g_sd_handle.Init.ClockDiv = 1;                                              /* 时钟分频系数 */
    HAL_SD_DeInit(&g_sd_handle);
    if (HAL_SD_Init(&g_sd_handle) != HAL_OK)
    {
        return 1;
    }
    
    if (HAL_SD_GetCardInfo(&g_sd_handle, &g_sd_card_info_struct) != HAL_OK)
    {
        return 1;
    }
    
    return 0;
}

/**
 * @brief   读SD卡指定数量块的数据
 * @param   buf: 数据保存的起始地址
 * @param   address: 块地址
 * @param   count: 块数量
 * @retval  读取结果
 * @arg     0: 读成功
 * @arg     1: 读失败
 */
uint8_t sd_read_disk(uint8_t *buf, uint32_t address, uint32_t count)
{
    uint32_t timeout = SD_TIMEOUT;
    
    if (HAL_SD_ReadBlocks(&g_sd_handle, buf, address, count, SD_TIMEOUT) != HAL_OK)
    {
        return 1;
    }
    
    while ((HAL_SD_GetCardState(&g_sd_handle) != HAL_SD_CARD_TRANSFER) && (--timeout != 0));
    
    if (timeout == 0)
    {
        return 1;
    }
    
    return 0;
}

/**
 * @brief   写SD卡指定数量块的数据
 * @param   buf: 数据保存的起始地址
 * @param   address: 块地址
 * @param   count: 块数量
 * @retval  写入结果
 * @arg     0: 成功
 * @arg     1: 失败
 */
uint8_t sd_write_disk(uint8_t *buf, uint32_t address, uint32_t count)
{
    uint32_t timeout = SD_TIMEOUT;
    
    if (HAL_SD_WriteBlocks(&g_sd_handle, buf, address, count, SD_TIMEOUT) != HAL_OK)
    {
        return 1;
    }
    
    while ((HAL_SD_GetCardState(&g_sd_handle) != HAL_SD_CARD_TRANSFER) && (--timeout != 0));
    
    if (timeout == 0)
    {
        return 1;
    }
    
    return 0;
}
