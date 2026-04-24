#ifndef __USER_WS2812_H
#define __USER_WS2812_H  

#include "main.h"
#include "User_Hardware.h"
#include "tim.h"			


//整个WS28xx_DataTypeStruct结构体将被以PWM方式发送
typedef struct 
{
    // 改用 uint16_t 数组，保证 16 位对齐，完美适配定时器 DMA
    // 24 * PIXEL_SIZE 是数据量
    // + 50 是为了发送完数据后，持续输出 0 占空比信号作为 Reset 信号
    uint16_t Buffer[24 * PIXEL_SIZE + 50]; 
    
    unsigned short int Pixel_size;
    
    // 函数指针保持不变
    void (*SetPixelColor_RGB)(unsigned short int index, uint8_t r, uint8_t g, uint8_t b);
    void (*SetALLColor_RGB)(uint8_t r, uint8_t g, uint8_t b);
    void (*show)(void);
} WS28xx_TypeStruct;

extern WS28xx_TypeStruct WS28xx;
void WS28xx_TypeStructInit(void);
#endif



