#ifndef __BSP_USER_PORT_H
#define __BSP_USER_PORT_H
#include "main.h"


/*********************UART6 TX AND I2C CLK  level shifting************************/
#define USER_LEVEL_SHIFTING_ONE_ON HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_SET)

/*********************UART6 RX AND UART1 RX  level shifting************************/
#define USER_LEVEL_SHIFTING_TWO_ON HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_RESET)

/*********************SWD CLK AND UART1 TX  level shifting************************/
#define USER_LEVEL_SHIFTING_THREE_ON HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_SET)

/*********************I2C SDA  level shifting************************/
#define USER_LEVEL_SHIFTING_FOUR_ON HAL_GPIO_WritePin(GPIOD, GPIO_PIN_0, GPIO_PIN_SET)

/*********************SWD DIO  level shifting************************/
#define USER_LEVEL_SHIFTING_DIO_TX HAL_GPIO_WritePin(DIO_OUT_DIR_GPIO_Port, DIO_OUT_DIR_Pin, GPIO_PIN_SET)
#define USER_LEVEL_SHIFTING_DIO_RX HAL_GPIO_WritePin(DIO_OUT_DIR_GPIO_Port, DIO_OUT_DIR_Pin, GPIO_PIN_RESET)

/*********************PI7 PWM  level shifting************************/
#define USER_LEVEL_PI7_OUT HAL_GPIO_WritePin(IO3_DIR_GPIO_Port, IO3_DIR_Pin, GPIO_PIN_SET)

/*********************PC5 ADC  level shifting************************/
#define USER_LEVEL_PC5_IN HAL_GPIO_WritePin(IO2_DIR_GPIO_Port, IO2_DIR_Pin, GPIO_PIN_RESET)

/*********************PC4 ADC  level shifting************************/
#define USER_LEVEL_PC4_IN HAL_GPIO_WritePin(IO1_DIR_GPIO_Port, IO1_DIR_Pin, GPIO_PIN_RESET)

/*********************POWER CHOOSE************************/
#define USER_POWER_5V_EN HAL_GPIO_WritePin(POWER_CHOOSE_GPIO_Port, POWER_CHOOSE_Pin, GPIO_PIN_RESET)
#define USER_POWER_3V3_EN HAL_GPIO_WritePin(POWER_CHOOSE_GPIO_Port, POWER_CHOOSE_Pin, GPIO_PIN_SET)

/*********************3.3V EN************************/
#define USER_OUT_3V3_EN HAL_GPIO_WritePin(MCU_3_3V_EN_GPIO_Port, MCU_3_3V_EN_Pin, GPIO_PIN_SET)
#define USER_OUT_3V3_DIS HAL_GPIO_WritePin(MCU_3_3V_EN_GPIO_Port, MCU_3_3V_EN_Pin, GPIO_PIN_RESET)

/*********************5V EN************************/
#define USER_OUT_5V_EN HAL_GPIO_WritePin(V5V_OUT_EN_GPIO_Port, V5V_OUT_EN_Pin, GPIO_PIN_SET)
#define USER_OUT_5V_DIS HAL_GPIO_WritePin(V5V_OUT_EN_GPIO_Port, V5V_OUT_EN_Pin, GPIO_PIN_RESET)

#endif
