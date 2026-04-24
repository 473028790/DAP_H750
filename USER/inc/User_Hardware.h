#ifndef __USER_HARDWARE_H
#define __USER_HARDWARE_H  

#include "main.h"

/*************************  KNOB  **********************/
#define EC_AR_Pin        GPIO_PIN_2
#define EC_AR_GPIO_Port  GPIOG

#define EC_BR_Pin        GPIO_PIN_6
#define EC_BR_GPIO_Port  GPIOG

#define EC_KEY_Pin       GPIO_PIN_3
#define EC_KEY_GPIO_Port GPIOG

/*************************  LCD  **********************/
#define LCD_DIS_Pin      GPIO_PIN_5
#define LCD_DIS_Port     GPIOH

#define LCD_CS_Pin       GPIO_PIN_4
#define LCD_CS_Port      GPIOH

/*************************  WS2812  **********************/
#define BIT_1               160           // 1码 CCR值 (约800ns高电平)
#define BIT_0               70            // 0码 CCR值 (约350ns高电平)

#define PIXEL_SIZE			    2             //灯的数量
#define WS28xx_PWM_hTIMER	  htim1         //定时器1
#define WS28xx_PWM_Chaneel  TIM_CHANNEL_4	//通道4	

#endif

