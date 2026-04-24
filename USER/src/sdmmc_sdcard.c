#include "sdmmc_sdcard.h"

HAL_SD_CardInfoTypeDef g_sd_card_info_struct = {0};

/**
 * @brief   ??SD????????????????
 * @param   buf: ??????????????
 * @param   address: ????
 * @param   count: ??????
 * @retval  ??????
 * @arg     0: ?????
 * @arg     1: ?????
 */
uint8_t sd_read_disk(uint8_t *buf, uint32_t address, uint32_t count)
{
    uint32_t timeout = SD_TIMEOUT;
    
    if (HAL_SD_ReadBlocks(&hsd1, buf, address, count, SD_TIMEOUT) != HAL_OK)
    {
        return 1;
    }
    
    while ((HAL_SD_GetCardState(&hsd1) != HAL_SD_CARD_TRANSFER) && (--timeout != 0));
    
    if (timeout == 0)
    {
        return 1;
    }
    
    return 0;
}

/**
 * @brief   §ÕSD????????????????
 * @param   buf: ??????????????
 * @param   address: ????
 * @param   count: ??????
 * @retval  §Õ????
 * @arg     0: ???
 * @arg     1: ???
 */
uint8_t sd_write_disk(uint8_t *buf, uint32_t address, uint32_t count)
{
    uint32_t timeout = SD_TIMEOUT;
    
    if (HAL_SD_WriteBlocks(&hsd1, buf, address, count, SD_TIMEOUT) != HAL_OK)
    {
        return 1;
    }
    
    while ((HAL_SD_GetCardState(&hsd1) != HAL_SD_CARD_TRANSFER) && (--timeout != 0));
    
    if (timeout == 0)
    {
        return 1;
    }
    
    return 0;
}
