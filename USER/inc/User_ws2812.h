#ifndef __USER_WS2812_H
#define __USER_WS2812_H

#include "main.h"
#include "User_Hardware.h"
#include "tim.h"

typedef enum
{
    WS28XX_MODE_OFF = 0,
    WS28XX_MODE_STATIC,
    WS28XX_MODE_BREATH
} WS28xx_ModeEnum;

typedef struct
{
    WS28xx_ModeEnum Mode;
    uint8_t BaseR;
    uint8_t BaseG;
    uint8_t BaseB;
    uint8_t MinBrightness;
    uint8_t MaxBrightness;
    uint16_t RiseTimeMs;
    uint16_t FallTimeMs;
    uint16_t HoldOnMs;
    uint16_t HoldOffMs;
} WS28xx_EffectConfig;

typedef struct
{
    uint16_t Buffer[24 * PIXEL_SIZE + 50];
    WS28xx_EffectConfig Effect[PIXEL_SIZE];
    uint32_t LastUpdateTick[PIXEL_SIZE];
    uint16_t BreathLevel[PIXEL_SIZE];
    uint8_t BreathStep[PIXEL_SIZE];
    unsigned short int Pixel_size;

    void (*SetPixelColor_RGB)(unsigned short int index, uint8_t r, uint8_t g, uint8_t b);
    void (*SetALLColor_RGB)(uint8_t r, uint8_t g, uint8_t b);
    void (*show)(void);
    void (*SetPixelOff)(unsigned short int index);
    void (*SetPixelStatic)(unsigned short int index, uint8_t r, uint8_t g, uint8_t b);
    void (*SetPixelBreath)(unsigned short int index,
                           uint8_t r,
                           uint8_t g,
                           uint8_t b,
                           uint8_t min_brightness,
                           uint8_t max_brightness,
                           uint16_t rise_time_ms,
                           uint16_t fall_time_ms,
                           uint16_t hold_on_ms,
                           uint16_t hold_off_ms);
    void (*Process)(void);
} WS28xx_TypeStruct;

extern WS28xx_TypeStruct WS28xx;

void WS28xx_TypeStructInit(void);

#endif
