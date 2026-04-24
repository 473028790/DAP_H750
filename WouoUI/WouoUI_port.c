#include "WouoUI_port.h"
#include "ls013b7dh03.h"
extern void simulateSendBuff(uint8_t buff[OLED_HEIGHT / 8][OLED_WIDTH]);
extern char LCD_GRAM[LINE][LINE_SIZE];

void WouoUI_port_Init(void) {}

void WouoUI_port_SendBuff(uint8_t buff[OLED_HEIGHT / 8][OLED_WIDTH]) {
    simulateSendBuff(buff);
}

// void simulateSendBuff(uint8_t buff[OLED_HEIGHT / 8][OLED_WIDTH]) 
// {
//     for (uint8_t i = 0; i < OLED_HEIGHT / 8; i++) {
//         for (uint16_t j = 0; j < OLED_WIDTH; j++) {
//             uint8_t byte = buff[i][j];
//             for (uint8_t n = 0; n < 8; n++) {
//                 uint16_t x = j;
//                 uint16_t y = i * 8 + n;

//                 if (byte & (1 << n))
//                     lcd_drawpoint(x, y, true);
//                 else
//                     lcd_drawpoint(x, y, false);
//             }
//         }
//     }
// }
void simulateSendBuff(uint8_t buff[OLED_HEIGHT / 8][OLED_WIDTH]) 
{
    // 直接以字节为单位进行显存转置拷贝
    // 将 16384 次打点缩减为 2048 次数组直接赋值
    for (uint8_t i = 0; i < (OLED_HEIGHT / 8); i++) 
    {
        for (uint16_t j = 0; j < OLED_WIDTH; j++) 
        {
            // i 对应 Y/8，j 对应 X
            // 完美契合 lcd_drawpoint 中的 pos = 15 - y/8 算法
            LCD_GRAM[j][15 - i] = buff[i][j];
        }
    }
}
