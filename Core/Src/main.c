/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include "adc.h"
#include "dac.h"
#include "dma.h"
#include "fatfs.h"
#include "fdcan.h"
#include "i2c.h"
#include "rtc.h"
#include "sdmmc.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "usb_otg.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ls013b7dh03.h"
#include <string.h>
#include "User_Buzzer.h"
#include "WouoUI.h"
#include "WouoUI_user.h"
#include "stdint.h"
#include "sdmmc_sdcard.h"
#include "User_ws2812.h"
#include "disk_driver.h"
#include "Bsp_User_Port.h"
#include "usbd_core.h"
#include "usbd_cdc.h"
#include "usbd_core.h"
#include "usbd_cdc.h"
#include "dap_main.h"
#include "usbd_msc.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */


/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void PeriphCommonClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
RTC_TimeTypeDef RTC_Time ;
RTC_DateTypeDef RTC_Date;
extern TIM_HandleTypeDef htim2;
static HAL_SD_CardCIDTypeDef sd_card_cid_struct = {0};
int fputc(int ch, FILE *f)
{
    uint8_t c = (uint8_t)ch;
    (void)f;
    HAL_UART_Transmit(&huart1, &c, 1, HAL_MAX_DELAY);
    return ch;
}


/* USER CODE BEGIN PV */

osSemaphoreId sd_resource_sem; // 使用信号量作为资源锁

/* USER CODE END PV */
void lcd_main(void)
{
	lcd_init();	
}	
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* Configure the peripherals common clocks */
  PeriphCommonClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_SPI1_Init();
  MX_RTC_Init();
  MX_TIM4_Init();
  MX_SDMMC1_SD_Init();
  MX_ADC1_Init();
  MX_ADC2_Init();
  MX_DAC1_Init();
  MX_I2C3_Init();
  MX_USART1_UART_Init();
  MX_TIM1_Init();
  MX_TIM12_Init();
  MX_USART6_UART_Init();
  MX_FDCAN1_Init();
  MX_FATFS_Init();
  MX_USB_OTG_HS_PCD_Init();
  MX_TIM8_Init();
  MX_TIM2_Init();
  MX_SPI4_Init();
  /* USER CODE BEGIN 2 */
  USER_LEVEL_PI7_OUT;
	USER_LEVEL_SHIFTING_ONE_ON;
  USER_LEVEL_SHIFTING_TWO_ON;
  USER_LEVEL_SHIFTING_THREE_ON;
  USER_LEVEL_SHIFTING_FOUR_ON;
  USER_LEVEL_SHIFTING_DIO_TX;
  USER_OUT_3V3_EN;
  USER_OUT_5V_EN;
  USER_POWER_3V3_EN;
//	USER_POWER_5V_EN;
  HAL_TIM_Base_Start_IT(&htim2);
  bsp_fdcan1_init();
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_5, GPIO_PIN_SET);

  HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, 0);
  HAL_DAC_Start(&hdac1, DAC_CHANNEL_1);

	HAL_TIM_PWM_Start(&htim4,TIM_CHANNEL_3);
  HAL_TIM_PWM_Start(&htim8,TIM_CHANNEL_3);
	HAL_TIM_PWM_Start(&htim12,TIM_CHANNEL_1);
 lcd_main();
 TestUI_Init();
  WS28xx_TypeStructInit();

 
  HAL_SD_GetCardInfo(&hsd1, &g_sd_card_info_struct);
  HAL_SD_GetCardCID(&hsd1, &sd_card_cid_struct);
#if SDMMC_BENCH_ENABLE
  printf("\r\nSD bench start\r\n");
  SDMMC1_RunBench(4096, 64);
  printf("SD bench end\r\n");
#endif

  uint32_t Ret= HAL_RTCEx_BKUPRead(&hrtc,RTC_BKP_DR1);
  HAL_RTC_GetDate(&hrtc, &RTC_Date, RTC_FORMAT_BIN);
  HAL_RTC_GetTime(&hrtc,&RTC_Time, RTC_FORMAT_BIN);
	chry_dap_init(0, USB_OTG_HS_PERIPH_BASE); 

	Buzzer_Play(Music_Startup);
	osSemaphoreDef(SD_SEM);
	sd_resource_sem = osSemaphoreCreate(osSemaphore(SD_SEM), 1); // 初始值为 1
  /* USER CODE END 2 */

  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_EXTERNAL_SOURCE_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 3;
  RCC_OscInitStruct.PLL.PLLN = 72;
  RCC_OscInitStruct.PLL.PLLP = 2;
  RCC_OscInitStruct.PLL.PLLQ = 15;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_3;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Peripherals Common Clock Configuration
  * @retval None
  */
void PeriphCommonClock_Config(void)
{
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  /** Initializes the peripherals clock
  */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInitStruct.PLL2.PLL2M = 3;
  PeriphClkInitStruct.PLL2.PLL2N = 12;
  PeriphClkInitStruct.PLL2.PLL2P = 2;
  PeriphClkInitStruct.PLL2.PLL2Q = 2;
  PeriphClkInitStruct.PLL2.PLL2R = 2;
  PeriphClkInitStruct.PLL2.PLL2RGE = RCC_PLL2VCIRANGE_3;
  PeriphClkInitStruct.PLL2.PLL2VCOSEL = RCC_PLL2VCOMEDIUM;
  PeriphClkInitStruct.PLL2.PLL2FRACN = 0;
  PeriphClkInitStruct.AdcClockSelection = RCC_ADCCLKSOURCE_PLL2;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
extern EncoderKey_Driver_t encoder ;
volatile uint32_t last_interrupt_time = 0;
extern uint8_t system_display_mode;

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    uint32_t current_time = HAL_GetTick();

    // 定义静态变量，用于记录上一次“物理触发”的时间，专门用于消抖
    // static 变量只初始化一次，函数退出后数值依然保留
    static uint32_t last_key_exti_tick = 0; 
    static uint32_t last_rot_exti_tick = 0;

    // ============================================================
    // 1. 按键处理 (Key)
    // ============================================================
    if (GPIO_Pin == EC_KEY_Pin)
    {
        // 1. 硬件消抖 (20ms)
        if (current_time - last_key_exti_tick < 20) return; 
        last_key_exti_tick = current_time;

        // 2. 读取电平判断按下还是松手
        // 假设按下是低电平 (GPIO_PIN_RESET)
        if (HAL_GPIO_ReadPin(EC_KEY_GPIO_Port, EC_KEY_Pin) == GPIO_PIN_RESET) 
        { 
          system_display_mode=0;
            // ------ [按下动作] ------
            encoder.key_tick = current_time; // 记录开始时间
            encoder.is_pressed = 1;          // 【新增】标记正在按下
            encoder.lpress_handled = 0;      // 【新增】重置长按标志

            // 双击倾向判断
            if (current_time - encoder.last_release_tick < 300) {
                 encoder.dclick_flag = 1;
            } else {
                 encoder.dclick_flag = 0;
            }
        } 
        else 
        { 
            // ------ [松手动作] ------
            encoder.is_pressed = 0;          // 【新增】标记已松手
            encoder.last_release_tick = current_time;

            uint32_t duration = current_time - encoder.key_tick;

            // 关键：如果 long_press_handled 已经是 1，说明主循环里触发过长按了
            // 此时松手什么都不做
            if (encoder.lpress_handled == 0) 
            {
                // 只有没触发过长按，才检测短按
                if (duration > 50) { 
                    encoder.key_state = (encoder.dclick_flag) ? EncoderKey_DClick : EncoderKey_Click;
                    encoder.dclick_flag = 0; // 清除双击标志
                }
            }
        }
    }

    // ============================================================
    // 2. 旋转编码器处理 (Rotation)
    // ============================================================
    else if (GPIO_Pin == EC_AR_Pin)
    {
        // 【第一层防御】极速过滤 (2ms)
        // 机械旋转很难在 2ms 内产生两次有效脉冲，小于此值通常是触点火花
        if (current_time - last_rot_exti_tick < 5) {
            return;
        }
        
        // 确认是下降沿触发（读取 A 相必须为低电平）
        if (HAL_GPIO_ReadPin(EC_AR_GPIO_Port, EC_AR_Pin) == GPIO_PIN_RESET)
        {
            // 只要进了这里，就是一次有效旋转，更新时间戳
            last_rot_exti_tick = current_time;

            // 【核心逻辑】读取 B 相电平判断方向
            // 注意：左右方向反了就互换 EncoderKey_Left / Right
            if (HAL_GPIO_ReadPin(EC_BR_GPIO_Port, EC_BR_Pin) == GPIO_PIN_RESET) {
                       system_display_mode=0;
                encoder.key_state = EncoderKey_Left; 
            } else {
                       system_display_mode=0;
                encoder.key_state = EncoderKey_Right;
            }
        }
    }
}






/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM17 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */
  if (htim->Instance == TIM2)
  {
    DAC_CustomPWM_Tick();
    DAC_Wave_Tick();
  }
  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM17)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
