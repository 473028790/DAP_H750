#include "User_knob.h"

EncoderKey_Driver_t encoder = {EncoderKey_None, 0, 0, 0};

/**
 * @brief: Obtain rotary encoder data
 * @return {EncoderKeyState} state
 */
EncoderKeyState EncoderKey_GetState(void)
{
    EncoderKeyState state;

    if (encoder.key_state == EncoderKey_Click) {
        // 双击判定延时
        if ((int32_t)HAL_GetTick() - (int32_t)encoder.key_tick < 400 ||
            (int32_t)encoder.key_tick - (int32_t)HAL_GetTick() > 400)
            return EncoderKey_None;
    }

    state = encoder.key_state;
    encoder.key_state = EncoderKey_None;
    return state;
}
void Encoder_Time_Check(void)
{
    // 只有在“按下状态”才检测时间
    if (encoder.is_pressed == 1)
    {
        uint32_t now = HAL_GetTick();

        // 检查：时间超过1000ms 且 还没触发过长按
        if ((now - encoder.key_tick > 500) && (encoder.lpress_handled == 0))
        {
            // 1. 立即触发长按事件
            encoder.key_state = EncoderKey_LClick;
            
            // 2. 标记“已处理”，这样松手时就不会触发短按了
            encoder.lpress_handled = 1;
            
            // 3. 长按触发后，清除双击标志，防止逻辑混乱
            encoder.dclick_flag = 0;
        }
    }
}

bool User_Knob_Rotate_Flag=0;
bool User_Knob_Click_Flag=0;
/**
 * @brief: Process rotary encoder data
 * @param {EncoderKeyState} state
 * @return {void}
 */
void EncoderKey_Status_Solve(EncoderKeyState state)
{
    if (state != EncoderKey_None) {
        switch (state) {
        case EncoderKey_Click:
            OLED_MsgQueSend(msg_click);
            break;
        case EncoderKey_LClick:
            OLED_MsgQueSend(msg_return);
            break;
        case EncoderKey_DClick:
            break;
        case EncoderKey_Left:
            User_Knob_Rotate_Flag=1;
            OLED_MsgQueSend(msg_up);
            OLED_MsgQueSend(msg_sub);
            break;
        case EncoderKey_Right:
            User_Knob_Rotate_Flag=1;
            OLED_MsgQueSend(msg_down);
            OLED_MsgQueSend(msg_add);
            break;
        default:
            break;
        }
    }
}