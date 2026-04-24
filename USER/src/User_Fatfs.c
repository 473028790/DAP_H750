#include "User_Fatfs.h"
#include <string.h> 
#include "ff.h"       // FatFs 头文件
#include "diskio.h"   // 驱动层头文件
#include <string.h>   // 用于 memset, memcmp, sizeof
#include <stdio.h>    // 如果需要 printf 调试
#include "ls013b7dh03.h" // 包含 LCD_GRAM 定义
// --- 宏定义 ---
#define FILE_OP_OK    0
#define FILE_OP_ERR   1

// --- 全局变量 ---
extern FATFS SDFatFS;      // FatFs 文件系统对象 (在 main.c 中定义)
extern char SDPath[4];     // SD 卡逻辑路径 (在 main.c 中定义)
FRESULT MyFile_Res;        // FatFs 操作结果全局变量

// 测试用的读写缓存
BYTE MyFile_ReadBuffer[1024];
BYTE MyFile_WriteBuffer[] = "STM32 FatFs Test String 123456"; 

/**
 * @brief  检查文件系统，如果挂载失败则尝试格式化
 * @return FILE_OP_OK: 成功, FILE_OP_ERR: 失败
 */
uint8_t FatFs_Check(void)
{
    BYTE work[_MAX_SS]; // 格式化工作区

    // 1. 尝试挂载
    MyFile_Res = f_mount(&SDFatFS, (const TCHAR*)SDPath, 1);

    // 2. 如果挂载成功
    if (MyFile_Res == FR_OK)
    {
        f_setlabel((const TCHAR*)"STM32_SD"); // 设置卷标（可选）
        return FILE_OP_OK;
    }
    
    // 3. 如果挂载失败（通常是没有文件系统），尝试格式化
    // 注意：如果是硬件错误(FR_NOT_READY)，格式化也会失败
    MyFile_Res = f_mkfs((const TCHAR*)SDPath, FM_FAT32, 0, work, sizeof(work));

    if (MyFile_Res == FR_OK)
    {
        // 格式化成功后，必须重新挂载
        MyFile_Res = f_mount(&SDFatFS, (const TCHAR*)SDPath, 1);
        if(MyFile_Res == FR_OK)
        {
             return FILE_OP_OK;
        }
    }

    return FILE_OP_ERR; // 最终失败
}

/**
 * @brief  获取 SD 卡容量信息 (修复了无法传出数据的问题)
 * @param  total_mb: 传出总容量 (MB)
 * @param  free_mb:  传出剩余容量 (MB)
 */
void FatFs_GetVolume(uint32_t *total_mb, uint32_t *free_mb)
{
    FATFS *fs;
    DWORD fre_clust, fre_sect, tot_sect;

    // 获取剩余簇信息
    MyFile_Res = f_getfree((const TCHAR*)SDPath, &fre_clust, &fs);

    if (MyFile_Res == FR_OK)
    {
        // 总扇区数 = (总簇数 - 2) * 每簇扇区数
        tot_sect = (fs->n_fatent - 2) * fs->csize;
        
        // 空闲扇区数 = 空闲簇数 * 每簇扇区数
        fre_sect = fre_clust * fs->csize;

        // 转换为 MB (假设每扇区 512 字节)
        // 512 Byte = 0.5 KB
        // total_sectors / 2048 = total_sectors * 512 / 1024 / 1024
        *total_mb = tot_sect / 2048;
        *free_mb = fre_sect / 2048;
    }
    else
    {
        *total_mb = 0;
        *free_mb = 0;
    }
}

// --- 1. 定义一个数组来存放读取到的图片数据 ---
// 128x128 像素，1-bit 颜色，大小为 2048 字节

uint8_t MyImageBuffer[FRAME_SIZE]; 

/**
 * @brief  读取指定帧号的图片
 * @param  filename: 文件名 (如 "0:video.bin")
 * @param  frame_num: 帧号 (从0开始。0是第1帧，1是第2帧...)
 * @return 0:成功, 其他:失败
 */
uint8_t Get_Frame_By_Index(const char* filename, uint32_t frame_num)
{
    FIL file;
    FRESULT res;
    UINT bytes_read;
    
    // 1. 打开文件
    res = f_open(&file, filename, FA_READ);
    if (res != FR_OK) return 1; // 打开失败

    // 2. 计算偏移量 (核心步骤)
    // 比如你要第 2 帧，就跳过前 2 帧的数据 (2 * 2048)
    DWORD offset = frame_num * FRAME_SIZE;
    
    // 检查是否超过文件总大小
    if (offset >= f_size(&file))
    {
        f_close(&file);
        return 2; // 帧号超出了视频总长度
    }

    // 3. 跳转指针
    res = f_lseek(&file, offset);
    if (res != FR_OK) 
    {
        f_close(&file);
        return 3; // 跳转失败
    }

    // 4. 读取数据到全局数组 MyImageBuffer
    res = f_read(&file, MyImageBuffer, FRAME_SIZE, &bytes_read);
    
    f_close(&file);

    if (res == FR_OK && bytes_read == FRAME_SIZE)
    {
        return 0; // 成功
    }
    else
    {
        return 4; // 读取失败
    }
}