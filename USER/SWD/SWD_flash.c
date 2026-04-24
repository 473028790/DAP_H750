/**
 * @file    SWD_flash.c
 * @brief   通过SWD协议对MCU的FLASH编程
 */
#include "swd_host.h"
#include "SWD_flash.h"
#include "flash_blob.h"

//
// 参数说明：
// flash_start：FLASH起始地址：0X08000000
//
error_t target_flash_init(uint32_t flash_start)
{
    if(0 == swd_set_target_state_hw(eRESET_PROGRAM))
    {
        return ERROR_RESET;
    }

    // 下载编程算法到目标MCU的SRAM，并初始化
    if(0 == swd_write_memory(g_FlashAlog.table[g_FlashAlog.index].alog->algo_start, (uint8_t *)g_FlashAlog.table[g_FlashAlog.index].alog->algo_blob, g_FlashAlog.table[g_FlashAlog.index].alog->algo_size))
    {
        return ERROR_ALGO_DL;
    }

    if(0 == swd_flash_syscall_exec(&g_FlashAlog.table[g_FlashAlog.index].alog->sys_call_s, g_FlashAlog.table[g_FlashAlog.index].alog->init, flash_start, 0, 0, 0))
    {
        return ERROR_INIT;
    }

    return ERROR_SUCCESS;
}

error_t target_flash_uninit(void)
{
    swd_set_target_state_hw(eRESET_RUN);
    swd_off();
    return ERROR_SUCCESS;
}

error_t target_flash_program_page(uint32_t addr, const uint8_t *buf, uint32_t size)
{
    while(size > 0)
    {
        uint32_t write_size = size > g_FlashAlog.table[g_FlashAlog.index].alog->program_buffer_size ? g_FlashAlog.table[g_FlashAlog.index].alog->program_buffer_size : size;

        // Write page to buffer
        if(!swd_write_memory(g_FlashAlog.table[g_FlashAlog.index].alog->program_buffer, (uint8_t *)buf, write_size))
        {
            return ERROR_ALGO_DATA_SEQ;
        }

        // Run flash programming
        if(!swd_flash_syscall_exec(&g_FlashAlog.table[g_FlashAlog.index].alog->sys_call_s, g_FlashAlog.table[g_FlashAlog.index].alog->program_page, addr, g_FlashAlog.table[g_FlashAlog.index].alog->program_buffer_size, g_FlashAlog.table[g_FlashAlog.index].alog->program_buffer, 0))
        {
            return ERROR_WRITE;
        }

        addr += write_size;
        buf  += write_size;
        size -= write_size;
    }

    return ERROR_SUCCESS;
}

error_t target_flash_erase_sector(uint32_t addr)
{
    if(0 == swd_flash_syscall_exec(&g_FlashAlog.table[g_FlashAlog.index].alog->sys_call_s, g_FlashAlog.table[g_FlashAlog.index].alog->erase_sector, addr, 0, 0, 0))
    {
        return ERROR_ERASE_SECTOR;
    }
    return ERROR_SUCCESS;
}

error_t target_flash_erase_chip(void)
{
    error_t status = ERROR_SUCCESS;
    if(0 == swd_flash_syscall_exec(&g_FlashAlog.table[g_FlashAlog.index].alog->sys_call_s, g_FlashAlog.table[g_FlashAlog.index].alog->erase_chip, 0, 0, 0, 0))
    {
        return ERROR_ERASE_ALL;
    }
    return status;
}
