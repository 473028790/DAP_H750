#include "User_ws2812.h"

#define WS2812_T0H_NS       350U
#define WS2812_T1H_NS       800U
#define WS2812_BIT_NS      1250U
#define WS2812_RESET_US      80U
#define WS28XX_LEVEL_MAX   1000U

WS28xx_TypeStruct WS28xx;

static uint32_t ws2812_cycles_per_us;
static uint32_t ws2812_t0h_cycles;
static uint32_t ws2812_t1h_cycles;
static uint32_t ws2812_bit_cycles;

static void ws2812_enable_cycle_counter(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0U)
    {
        DWT->CYCCNT = 0U;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
}

static uint32_t ws2812_ns_to_cycles(uint32_t ns)
{
    uint64_t cycles;

    cycles = ((uint64_t)SystemCoreClock * ns + 999999999ULL) / 1000000000ULL;
    if (cycles == 0U)
    {
        cycles = 1U;
    }

    return (uint32_t)cycles;
}

static void ws2812_timing_init(void)
{
    SystemCoreClockUpdate();
    ws2812_enable_cycle_counter();

    ws2812_cycles_per_us = SystemCoreClock / 1000000U;
    if (ws2812_cycles_per_us == 0U)
    {
        ws2812_cycles_per_us = 1U;
    }

    ws2812_t0h_cycles = ws2812_ns_to_cycles(WS2812_T0H_NS);
    ws2812_t1h_cycles = ws2812_ns_to_cycles(WS2812_T1H_NS);
    ws2812_bit_cycles = ws2812_ns_to_cycles(WS2812_BIT_NS);
}

static void ws2812_gpio_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = WS2812_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(WS2812_GPIO_Port, &GPIO_InitStruct);

    WS2812_GPIO_Port->BSRR = ((uint32_t)WS2812_Pin << 16U);
}

static void ws2812_delay_cycles(uint32_t cycles)
{
    uint32_t start = DWT->CYCCNT;

    while ((uint32_t)(DWT->CYCCNT - start) < cycles)
    {
    }
}

static uint16_t ws2812_brightness_to_level(uint8_t brightness)
{
    uint32_t brightness_value = brightness;

    if (brightness_value <= 100U)
    {
        brightness_value = (brightness_value * 255U) / 100U;
    }

    return (uint16_t)((brightness_value * WS28XX_LEVEL_MAX) / 255U);
}

static uint8_t ws2812_scale_channel(uint8_t value, uint16_t level)
{
    return (uint8_t)(((uint32_t)value * level) / WS28XX_LEVEL_MAX);
}

static void ws2812_apply_pixel(unsigned short int index)
{
    WS28xx_EffectConfig *effect;

    if (index >= WS28xx.Pixel_size)
    {
        return;
    }

    effect = &WS28xx.Effect[index];

    if (effect->Mode == WS28XX_MODE_OFF)
    {
        WS28xx.SetPixelColor_RGB(index, 0U, 0U, 0U);
        return;
    }

    if (effect->Mode == WS28XX_MODE_STATIC)
    {
        WS28xx.SetPixelColor_RGB(index, effect->BaseR, effect->BaseG, effect->BaseB);
        return;
    }

    WS28xx.SetPixelColor_RGB(index,
                             ws2812_scale_channel(effect->BaseR, WS28xx.BreathLevel[index]),
                             ws2812_scale_channel(effect->BaseG, WS28xx.BreathLevel[index]),
                             ws2812_scale_channel(effect->BaseB, WS28xx.BreathLevel[index]));
}

static void ws2812_reset_breath(unsigned short int index)
{
    WS28xx.BreathLevel[index] = ws2812_brightness_to_level(WS28xx.Effect[index].MinBrightness);
    WS28xx.BreathStep[index] = 0U;
    WS28xx.LastUpdateTick[index] = HAL_GetTick();
}

void __show(void)
{
    uint32_t bit_count = 24U * (uint32_t)WS28xx.Pixel_size;
    uint32_t pin_reset_mask = ((uint32_t)WS2812_Pin << 16U);
    uint16_t tx_buffer[24U * PIXEL_SIZE];
    uint32_t t0_cycles;
    uint32_t t1_cycles;
    uint32_t bit_cycles;
    uint32_t primask;

    if (ws2812_bit_cycles == 0U)
    {
        ws2812_timing_init();
    }

    for (uint32_t i = 0; i < bit_count; i++)
    {
        tx_buffer[i] = WS28xx.Buffer[i];
    }

    t0_cycles = ws2812_t0h_cycles;
    t1_cycles = ws2812_t1h_cycles;
    bit_cycles = ws2812_bit_cycles;

    WS2812_GPIO_Port->BSRR = pin_reset_mask;
    ws2812_delay_cycles(ws2812_cycles_per_us * WS2812_RESET_US);
    __DSB();
    __ISB();

    primask = __get_PRIMASK();
    __disable_irq();

    for (uint32_t i = 0; i < bit_count; i++)
    {
        uint32_t start;
        uint32_t high_cycles = (tx_buffer[i] == BIT_1) ? t1_cycles : t0_cycles;

        WS2812_GPIO_Port->BSRR = WS2812_Pin;
        start = DWT->CYCCNT;
        while ((uint32_t)(DWT->CYCCNT - start) < high_cycles)
        {
        }

        WS2812_GPIO_Port->BSRR = pin_reset_mask;
        while ((uint32_t)(DWT->CYCCNT - start) < bit_cycles)
        {
        }
    }

    WS2812_GPIO_Port->BSRR = pin_reset_mask;

    if (primask == 0U)
    {
        __enable_irq();
    }

    ws2812_delay_cycles(ws2812_cycles_per_us * WS2812_RESET_US);
}

void __SetPixelColor_RGB(unsigned short int index, uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t *p;

    if (index >= WS28xx.Pixel_size)
    {
        return;
    }

    p = &WS28xx.Buffer[24U * index];

    for (int j = 0; j < 8; j++) p[j]      = (g & (0x80U >> j)) ? BIT_1 : BIT_0;
    for (int j = 0; j < 8; j++) p[j + 8]  = (r & (0x80U >> j)) ? BIT_1 : BIT_0;
    for (int j = 0; j < 8; j++) p[j + 16] = (b & (0x80U >> j)) ? BIT_1 : BIT_0;
}

void __SetALLColor_RGB(uint8_t r, uint8_t g, uint8_t b)
{
    for (unsigned short int i = 0; i < WS28xx.Pixel_size; i++)
    {
        WS28xx.SetPixelStatic(i, r, g, b);
    }
}

void __SetPixelOff(unsigned short int index)
{
    if (index >= WS28xx.Pixel_size)
    {
        return;
    }

    WS28xx.Effect[index].Mode = WS28XX_MODE_OFF;
    WS28xx.Effect[index].BaseR = 0U;
    WS28xx.Effect[index].BaseG = 0U;
    WS28xx.Effect[index].BaseB = 0U;
    WS28xx.BreathLevel[index] = 0U;
    WS28xx.BreathStep[index] = 0U;
    WS28xx.LastUpdateTick[index] = HAL_GetTick();
    WS28xx.SetPixelColor_RGB(index, 0U, 0U, 0U);
}

void __SetPixelStatic(unsigned short int index, uint8_t r, uint8_t g, uint8_t b)
{
    if (index >= WS28xx.Pixel_size)
    {
        return;
    }

    WS28xx.Effect[index].Mode = WS28XX_MODE_STATIC;
    WS28xx.Effect[index].BaseR = r;
    WS28xx.Effect[index].BaseG = g;
    WS28xx.Effect[index].BaseB = b;
    WS28xx.BreathLevel[index] = WS28XX_LEVEL_MAX;
    WS28xx.BreathStep[index] = 0U;
    WS28xx.LastUpdateTick[index] = HAL_GetTick();
    WS28xx.SetPixelColor_RGB(index, r, g, b);
}

void __SetPixelBreath(unsigned short int index,
                      uint8_t r,
                      uint8_t g,
                      uint8_t b,
                      uint8_t min_brightness,
                      uint8_t max_brightness,
                      uint16_t rise_time_ms,
                      uint16_t fall_time_ms,
                      uint16_t hold_on_ms,
                      uint16_t hold_off_ms)
{
    WS28xx_EffectConfig *effect;

    if (index >= WS28xx.Pixel_size)
    {
        return;
    }

    effect = &WS28xx.Effect[index];
    effect->Mode = WS28XX_MODE_BREATH;
    effect->BaseR = r;
    effect->BaseG = g;
    effect->BaseB = b;
    effect->MinBrightness = min_brightness;
    effect->MaxBrightness = max_brightness;
    effect->RiseTimeMs = rise_time_ms;
    effect->FallTimeMs = fall_time_ms;
    effect->HoldOnMs = hold_on_ms;
    effect->HoldOffMs = hold_off_ms;

    if (effect->MaxBrightness < effect->MinBrightness)
    {
        uint8_t temp = effect->MaxBrightness;
        effect->MaxBrightness = effect->MinBrightness;
        effect->MinBrightness = temp;
    }

    ws2812_reset_breath(index);
    ws2812_apply_pixel(index);
}

void __Process(void)
{
    uint8_t need_show = 0U;
    uint32_t now = HAL_GetTick();

    for (unsigned short int i = 0; i < WS28xx.Pixel_size; i++)
    {
        WS28xx_EffectConfig *effect = &WS28xx.Effect[i];
        uint16_t min_level;
        uint16_t max_level;
        uint16_t next_level;
        uint32_t elapsed;
        uint32_t duration;
        uint32_t span;

        if (effect->Mode != WS28XX_MODE_BREATH)
        {
            continue;
        }

        min_level = ws2812_brightness_to_level(effect->MinBrightness);
        max_level = ws2812_brightness_to_level(effect->MaxBrightness);
        elapsed = now - WS28xx.LastUpdateTick[i];

        switch (WS28xx.BreathStep[i])
        {
            case 0U:
                duration = (effect->RiseTimeMs == 0U) ? 1U : effect->RiseTimeMs;
                span = max_level - min_level;
                next_level = min_level + (uint16_t)((span * elapsed) / duration);
                if (elapsed >= duration)
                {
                    WS28xx.BreathLevel[i] = max_level;
                    WS28xx.BreathStep[i] = 1U;
                    WS28xx.LastUpdateTick[i] = now;
                }
                else
                {
                    WS28xx.BreathLevel[i] = next_level;
                }
                need_show = 1U;
                break;

            case 1U:
                WS28xx.BreathLevel[i] = max_level;
                if (elapsed >= effect->HoldOnMs)
                {
                    WS28xx.BreathStep[i] = 2U;
                    WS28xx.LastUpdateTick[i] = now;
                }
                need_show = 1U;
                break;

            case 2U:
                duration = (effect->FallTimeMs == 0U) ? 1U : effect->FallTimeMs;
                span = max_level - min_level;
                next_level = max_level - (uint16_t)((span * elapsed) / duration);
                if (elapsed >= duration)
                {
                    WS28xx.BreathLevel[i] = min_level;
                    WS28xx.BreathStep[i] = 3U;
                    WS28xx.LastUpdateTick[i] = now;
                }
                else
                {
                    WS28xx.BreathLevel[i] = next_level;
                }
                need_show = 1U;
                break;

            default:
                WS28xx.BreathLevel[i] = min_level;
                if (elapsed >= effect->HoldOffMs)
                {
                    WS28xx.BreathStep[i] = 0U;
                    WS28xx.LastUpdateTick[i] = now;
                }
                need_show = 1U;
                break;
        }

        ws2812_apply_pixel(i);
    }

    if (need_show != 0U)
    {
        __show();
    }
}

void WS28xx_TypeStructInit(void)
{
    WS28xx.Pixel_size = PIXEL_SIZE;
    WS28xx.SetPixelColor_RGB = __SetPixelColor_RGB;
    WS28xx.SetALLColor_RGB = __SetALLColor_RGB;
    WS28xx.show = __show;
    WS28xx.SetPixelOff = __SetPixelOff;
    WS28xx.SetPixelStatic = __SetPixelStatic;
    WS28xx.SetPixelBreath = __SetPixelBreath;
    WS28xx.Process = __Process;

    HAL_TIM_PWM_Stop(&WS28xx_PWM_hTIMER, WS28xx_PWM_Chaneel);
    ws2812_timing_init();
    ws2812_gpio_init();

    for (unsigned short int i = 0; i < WS28xx.Pixel_size; i++)
    {
        WS28xx.SetPixelOff(i);
    }

    __show();
}
