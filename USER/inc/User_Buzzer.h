#ifndef __USER_BUZZER_H
#define __USER_BUZZER_H  

#include "main.h"
#include "User_Hardware.h"
#include "tim.h"			

// ================= 2. 结构体定义 (通用标准) =================
typedef struct {
    uint16_t freq;      // 频率 (Hz)，0代表静音
    uint16_t duration;  // 时长 (ms)，0代表结束
} Tone_t;

// 【方案1：Jarvis 风格 - 数据流启动音】
static const Tone_t Music_Startup[] = {
{1319, 70}, // E6 (第一滴水)
    {0,    25}, // 停顿，让声音断开
    {1568, 70}, // G6 (第二滴水)
    {0,    25}, // 停顿
    {2093, 100}, // C7 (第三滴水)
    {0,    25}, // 停顿
    {2637, 100},// E7 (极高音回响) - 如果蜂鸣器破音，请改为 1319
    {0, 0}
};

// 【声音B】滚轮刻度声 (极短的机械“嗒”声)
// 频率2.5kHz，只有5ms，非常短促，模仿机械编码器的手感
static const Tone_t Music_Click[] = {
    {600, 10}, // C6
    {0, 0}
};

// 【声音C】确认/成功提示音 (柔和的双音)
static const Tone_t Music_Success[] = {
    {1046, 100}, // C6
    {1318, 150}, // E6
    {0, 0}
};

// 【声音D】错误/警告 (低沉急促)
static const Tone_t Music_Error[] = {
    {200, 100}, {0, 50}, {200, 100},
    {0, 0}
};

void Buzzer_Process(void);
void Buzzer_Play(const Tone_t *song_array);
#endif



