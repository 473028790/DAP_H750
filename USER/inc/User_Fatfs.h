#ifndef __USER_FATFS_H
#define __USER_FATFS_H  
#include "ff.h"      
#include "diskio.h"   
#include "stdint.h"   
#define FRAME_SIZE 2048 
uint8_t FatFs_Check(void);
void FatFs_GetVolume(uint32_t *total_mb, uint32_t *free_mb);
uint8_t Get_Frame_By_Index(const char* filename, uint32_t frame_num);



#endif