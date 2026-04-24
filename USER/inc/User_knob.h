#ifndef __USER_KNOB_H
#define __USER_KNOB_H  

#include "main.h"
#include "WouoUI.h"
#include "User_Hardware.h"

#define EC_AR_Pin        GPIO_PIN_2
#define EC_AR_GPIO_Port  GPIOG

#define EC_BR_Pin        GPIO_PIN_6
#define EC_BR_GPIO_Port  GPIOG

#define EC_KEY_Pin       GPIO_PIN_3
#define EC_KEY_GPIO_Port GPIOG


// EncoderKey
typedef enum {
    EncoderKey_None = 0,
    EncoderKey_Click, 
    EncoderKey_LClick,
    EncoderKey_DClick,
    EncoderKey_Left,
    EncoderKey_Right
} EncoderKeyState;
typedef struct {
    EncoderKeyState key_state;
    uint8_t ec_flag;
    uint8_t dclick_flag;
    uint32_t key_tick;
	uint32_t last_release_tick;
    uint8_t is_pressed;       // 1:按下状态, 0:松开状态 (用于主循环检测)
    uint8_t lpress_handled;   // 1:长按已触发, 0:未触发 (用于防止松手重复触发)
} EncoderKey_Driver_t;

EncoderKeyState EncoderKey_GetState(void);
void EncoderKey_Status_Solve(EncoderKeyState state);
void Encoder_Time_Check(void);

#endif

