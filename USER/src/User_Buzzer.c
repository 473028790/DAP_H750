#include "main.h"
#include "User_Buzzer.h" // <--- 必须添加这行！这样 .c 才知道 Tone_t 是什么
// ================= 1. 硬件配置 (必改) =================
extern TIM_HandleTypeDef htim12; 
#define BUZZER_TIM          &htim12
#define BUZZER_CHANNEL      TIM_CHANNEL_1
// 定时器计数时钟 (Hz)，一定要算对，否则音调不准
// 计算公式：APB总线频率 / (Prescaler + 1)
#define TIM_COUNTER_CLOCK   1000000 

// ================= 4. 播放器内部变量 =================
static const Tone_t *pCurrentSong = NULL; // 指向当前乐谱的指针
static uint32_t music_idx = 0;            // 当前播到第几个音
static uint32_t next_change_tick = 0;     // 下次切换的时间点
static uint8_t  is_playing = 0;           // 播放状态标记

// ================= 5. 对外接口函数 =================

/**
 * @brief  开始播放一段音乐 (API)
 * @param  song_array: 音乐数组的名字
 * @note   调用这个函数会立即打断当前正在播放的声音（适合UI交互）
 */
void Buzzer_Play(const Tone_t *song_array)
{
    // 1. 停止硬件 (为了安全复位)
    __HAL_TIM_SET_COMPARE(BUZZER_TIM, BUZZER_CHANNEL, 0);
    
    // 2. 加载新歌
    pCurrentSong = song_array;
    music_idx = 0;
    is_playing = 1;
    
    // 3. 立即启动 (设置时间为当前，确保Process下次运行时立马响)
    next_change_tick = HAL_GetTick(); 
    HAL_TIM_PWM_Start(BUZZER_TIM, BUZZER_CHANNEL);
}

extern bool User_Knob_Click_Flag;
extern bool User_Knob_Rotate_Flag;
/**
 * @brief  主处理函数 (放在 RTOS 循环里调用)
 * @note   非阻塞，每次执行只花几微秒
 */
void Buzzer_Process(void)
{
    if(User_Knob_Rotate_Flag ==1)
    {
        Buzzer_Play(Music_Click);
        User_Knob_Rotate_Flag=0;
    }
    // 如果没在播，直接退，不浪费CPU
    if (!is_playing || pCurrentSong == NULL) {
        return;
    }

    // 检查时间是否到了切换下一个音符的时候
    if (HAL_GetTick() >= next_change_tick) 
    {
        uint16_t freq = pCurrentSong[music_idx].freq;
        uint16_t dur  = pCurrentSong[music_idx].duration;

        // --- 情况1: 乐谱结束 ---
        if (dur == 0) {
            __HAL_TIM_SET_COMPARE(BUZZER_TIM, BUZZER_CHANNEL, 0); // 静音
            // HAL_TIM_PWM_Stop(BUZZER_TIM, BUZZER_CHANNEL); // 可选stop
            is_playing = 0; // 标记停止
            return;
        }

        // --- 情况2: 播放音符 ---
        if (freq > 0) {
            // 计算ARR：时钟 / 频率 - 1
            uint32_t arr = (TIM_COUNTER_CLOCK / freq) - 1;
            __HAL_TIM_SET_AUTORELOAD(BUZZER_TIM, arr);
            __HAL_TIM_SET_COMPARE(BUZZER_TIM, BUZZER_CHANNEL, arr / 2); // 50%音量
        } else {
            // 休止符 (频率为0)
            __HAL_TIM_SET_COMPARE(BUZZER_TIM, BUZZER_CHANNEL, 0);
        }

        // --- 更新状态 ---
        next_change_tick = HAL_GetTick() + dur; // 设定下个闹钟
        music_idx++; // 准备读下一个音
    }
}