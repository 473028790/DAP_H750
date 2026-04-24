#include "User_ws2812.h"

// 使用 MDK/Keil 的语法将结构体放在 DTCM 区
// SRAM1 地址起始通常为 0x30000000
WS28xx_TypeStruct WS28xx __attribute__((section(".ARM.__at_0x30000000")));

// === 核心修改 1: show 函数增加 Cache 清理 ===
void __show()
{
    HAL_TIM_PWM_Stop_DMA(&WS28xx_PWM_hTIMER, WS28xx_PWM_Chaneel);
    // 1. 计算Buffer长度 (注意这里是数据个数，不是字节数)
    uint32_t data_length = 24 * WS28xx.Pixel_size + 50; 
    
    // 2. 这里的 50 个 0 是为了复位信号 (Reset)，确保它们是 0
    // (CCR=0 表示全低电平)
    for(int i = 24 * WS28xx.Pixel_size; i < data_length; i++) {
        WS28xx.Buffer[i] = 0; 
    }

    // 3. 【最关键一步】H7 必须清理 Cache！
    // 将 CPU 写入 Buffer 的数据强制刷新到 RAM，否则 DMA 读到的是垃圾或全0
    // Buffer 是 uint16_t，所以字节长度要 * 2
    SCB_CleanDCache_by_Addr((uint32_t*)WS28xx.Buffer, data_length * 2);

    // 4. 启动 DMA
    // 注意：CubeMX 里 DMA Memory Data Width 必须选 Half Word (16-bit) !!!
    HAL_TIM_PWM_Start_DMA(&WS28xx_PWM_hTIMER, WS28xx_PWM_Chaneel, (uint32_t *)WS28xx.Buffer, data_length);
}
    
// 设置单个颜色
void __SetPixelColor_RGB(unsigned short int index, uint8_t r, uint8_t g, uint8_t b)
{
    if(index >= WS28xx.Pixel_size) return;
    
    // 计算该灯珠在数组中的起始位置
    // 此时 Buffer 是 uint16_t 类型，直接存 CCR 值
    uint16_t *p = &WS28xx.Buffer[24 * index];

    // 填充 GRB 数据 (WS2812 先发 G，再发 R，再发 B)
    for(int j = 0; j < 8; j++) p[j]      = (g & (0x80 >> j)) ? BIT_1 : BIT_0;
    for(int j = 0; j < 8; j++) p[j + 8]  = (r & (0x80 >> j)) ? BIT_1 : BIT_0;
    for(int j = 0; j < 8; j++) p[j + 16] = (b & (0x80 >> j)) ? BIT_1 : BIT_0;
}

// 设置所有颜色
void __SetALLColor_RGB(uint8_t r, uint8_t g, uint8_t b)
{
    for(int i = 0; i < WS28xx.Pixel_size; i++) {
        __SetPixelColor_RGB(i, r, g, b);
    }
}

// 初始化
void WS28xx_TypeStructInit()
{
    WS28xx.Pixel_size = PIXEL_SIZE;
    WS28xx.SetPixelColor_RGB = __SetPixelColor_RGB;
    WS28xx.SetALLColor_RGB = __SetALLColor_RGB;
    WS28xx.show = __show;
    
    // 上电默认全黑，防止随机乱闪
    __SetALLColor_RGB(0, 0, 0);
}