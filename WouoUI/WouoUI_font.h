#ifndef __WOUOUI_FONT_H
#define __WOUOUI_FONT_H

/*最大字体微软雅黑24 (32x41) */
#define MAX_HEIGHT_FONT 41
#define MAX_WIDTH_FONT 32
#define OFFSET_BITMAP

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include <stdint.h>

// !"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\]^_`abcdefghijklmnopqrstuvwxyz{|}~
// ASCII
typedef struct _tFont {
    const uint8_t *table;
    uint16_t WidthHeight;
    uint16_t Width;
    uint16_t Height;
} sFONT;

// GB2312
typedef struct // 汉字字模数据结构
{
    unsigned char index[2];                                  // 汉字内码索引
    const char matrix[MAX_HEIGHT_FONT * MAX_WIDTH_FONT / 8]; // 点阵码数据
} CH_CN;
// 定义中文字符的数据结构
typedef struct {
    uint8_t index[3]; // 存储汉字 UTF-8 编码
    uint8_t data[24]; // 修改为 32，适配 16x16 像素点阵
} CN_FONT_12; // 建议改名为 16 更有辨识度

// 声明外部数组，告诉编译器这个数组在别处定义
extern const CN_FONT_12 F12x12_CN[];


typedef struct
{
    const CH_CN *table;
    uint16_t size;
    uint16_t ASCII_Width;
    uint16_t Width;
    uint16_t Height;
} cFONT;

// extern sFONT Font_5_8;
extern sFONT Font_6_8;
extern sFONT Font_6_12;
extern sFONT Font_7_12;
extern sFONT Font_8_16;
// extern sFONT Font_14_20;
extern sFONT Font_12_24;

extern sFONT Font_CN_12;

extern cFONT Font12CN;
extern cFONT Font24CN;

#ifdef __cplusplus
}
#endif

#endif
