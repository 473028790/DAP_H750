/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "main.h"
#include "WouoUI.h"
#include "WouoUI_user.h"
#include "User_ws2812.h"
#include "usart.h"
#include "User_Buzzer.h"
#include "ls013b7dh03.h"
#include <stdlib.h> // 为了 NULL
#include "usbd_core.h"
#include "usbd_cdc.h"
#include "usbd_core.h"
#include "usbd_cdc.h"
#include "dap_main.h"
#include "usbd_msc.h"

//#include "fatfs.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
#define QUEUE_LEN     2   // 队列深度保持为 2 即可实现双缓冲缓冲
QueueHandle_t VideoFrameQueue;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
osThreadId defaultTaskHandle;
osThreadId Lcd_TaskHandle;
osThreadId Dap_TaskHandle;
osThreadId User_Usb_TaskHandle;
osThreadId Util_TaskHandle;

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void const * argument);
void LCD_Task(void const * argument);
void DAP_Task(void const * argument);
void USER_USB_Task(void const * argument);
void UTIL_Task(void const * argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/* GetIdleTaskMemory prototype (linked to static allocation support) */
void vApplicationGetIdleTaskMemory( StaticTask_t **ppxIdleTaskTCBBuffer, StackType_t **ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize );

/* GetTimerTaskMemory prototype (linked to static allocation support) */
void vApplicationGetTimerTaskMemory( StaticTask_t **ppxTimerTaskTCBBuffer, StackType_t **ppxTimerTaskStackBuffer, uint32_t *pulTimerTaskStackSize );

/* USER CODE BEGIN GET_IDLE_TASK_MEMORY */
static StaticTask_t xIdleTaskTCBBuffer;
static StackType_t xIdleStack[configMINIMAL_STACK_SIZE];

void vApplicationGetIdleTaskMemory( StaticTask_t **ppxIdleTaskTCBBuffer, StackType_t **ppxIdleTaskStackBuffer, uint32_t *pulIdleTaskStackSize )
{
  *ppxIdleTaskTCBBuffer = &xIdleTaskTCBBuffer;
  *ppxIdleTaskStackBuffer = &xIdleStack[0];
  *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
  /* place for user code */
}
/* USER CODE END GET_IDLE_TASK_MEMORY */

/* USER CODE BEGIN GET_TIMER_TASK_MEMORY */
static StaticTask_t xTimerTaskTCBBuffer;
static StackType_t xTimerStack[configTIMER_TASK_STACK_DEPTH];

void vApplicationGetTimerTaskMemory( StaticTask_t **ppxTimerTaskTCBBuffer, StackType_t **ppxTimerTaskStackBuffer, uint32_t *pulTimerTaskStackSize )
{
  *ppxTimerTaskTCBBuffer = &xTimerTaskTCBBuffer;
  *ppxTimerTaskStackBuffer = &xTimerStack[0];
  *pulTimerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
  /* place for user code */
}
/* USER CODE END GET_TIMER_TASK_MEMORY */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* definition and creation of defaultTask */
  osThreadDef(defaultTask, StartDefaultTask, osPriorityBelowNormal, 0, 128);
  defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);

  /* definition and creation of Lcd_Task */
  osThreadDef(Lcd_Task, LCD_Task, osPriorityNormal, 0, 1024);
  Lcd_TaskHandle = osThreadCreate(osThread(Lcd_Task), NULL);

  /* definition and creation of Dap_Task */
  osThreadDef(Dap_Task, DAP_Task, osPriorityNormal, 0, 128);
  Dap_TaskHandle = osThreadCreate(osThread(Dap_Task), NULL);

  /* definition and creation of User_Usb_Task */
  osThreadDef(User_Usb_Task, USER_USB_Task, osPriorityNormal, 0, 512);
  User_Usb_TaskHandle = osThreadCreate(osThread(User_Usb_Task), NULL);

  /* definition and creation of Util_Task */
  osThreadDef(Util_Task, UTIL_Task, osPriorityNormal, 0, 256);
  Util_TaskHandle = osThreadCreate(osThread(Util_Task), NULL);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void const * argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(5);
  }
  /* USER CODE END StartDefaultTask */
}

/* USER CODE BEGIN Header_LCD_Task */
/**
* @brief Function implementing the Lcd_Task thread.
* @param argument: Not used
* @retval None
*/
uint8_t User_Frame_Flag=1;
uint16_t frame_index=10;
extern uint8_t MyImageBuffer[FRAME_SIZE]; 
extern char LCD_GRAM[LINE][LINE_SIZE];
extern uint8_t oled_buff[OLED_HEIGHT / 8][OLED_WIDTH];
extern void WouoUI_port_SendBuff(uint8_t buff[OLED_HEIGHT / 8][OLED_WIDTH]);
uint8_t system_display_mode=0;

/* USER CODE END Header_LCD_Task */
void LCD_Task(void const * argument)
{
  /* USER CODE BEGIN LCD_Task */
  // 2. 增加一个静态变量，记住上一次的模式
  static uint8_t last_display_mode = 0; 
  /* Infinite loop */
  for(;;)
  {
    // ==========================================
    // 模式 0：WouoUI 正常运行模式
    // ==========================================
    if(system_display_mode == 0)
    {
      // 🌟 【核心修复】：判断是否刚刚从视频流模式切回来？
      if (last_display_mode == 1)
      {
         // 强行把 WouoUI 冻结的画面搬运到 LCD_GRAM，覆盖掉视频残留的画面！
         WouoUI_port_SendBuff(oled_buff);
         
         // 状态复位
         last_display_mode = 0;
      }

      // 正常跑 UI 的逻辑
      EncoderKeyState state = EncoderKey_GetState();
      EncoderKey_Status_Solve(state);
      Encoder_Time_Check();

      OLED_UIProc(20);
      lcd_refresh();
      osDelay(5);
    }
    // ==========================================
    // 模式 1：WebUSB 视频流接管模式
    // ==========================================
    else if (system_display_mode == 1)
    {
      // 标记当前处于视频模式
      last_display_mode = 1; 

      if(User_Frame_Flag == 1)
      {
        lcd_refresh();
        User_Frame_Flag = 0;
      }
      osDelay(10);
    }
  }
  /* USER CODE END LCD_Task */
}

/* USER CODE BEGIN Header_DAP_Task */
/**
* @brief Function implementing the Dap_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_DAP_Task */
void DAP_Task(void const * argument)
{
  /* USER CODE BEGIN DAP_Task */
  WS28xx.SetPixelBreath(0, 0, 255, 0, 15, 100, 600, 600, 300, 200);
  WS28xx.SetPixelBreath(1, 0, 255, 0, 15, 100, 600, 600, 300, 200);
//  WS28xx.SetPixelStatic(1, 0, 50, 0);
  WS28xx.show();

  /* Infinite loop */
  for(;;)
  {
    WS28xx.Process();
    Buzzer_Process();
    osDelay(20);
      // 发送数据 (关键！设置完颜色必须调用show才会生效)

  }

      

  /* USER CODE END DAP_Task */
}

/* USER CODE BEGIN Header_USER_USB_Task */


/**
* @brief Function implementing the User_Usb_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_USER_USB_Task */
void USER_USB_Task(void const * argument)
{
  /* USER CODE BEGIN USER_USB_Task */
  /* Infinite loop */
  for(;;)
  {
	chry_dap_handle();            //??
	chry_dap_usb2uart_handle();
    osDelay(1);
  }
  /* USER CODE END USER_USB_Task */
}

/* USER CODE BEGIN Header_UTIL_Task */
/**
* @brief Function implementing the Util_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_UTIL_Task */
void UTIL_Task(void const * argument)
{
  /* USER CODE BEGIN UTIL_Task */
  /* Infinite loop */
  for(;;)
  {
//    FDCAN_Test_Loop();
    User_Pwm_Task();
//		HAL_UART_Transmit(&huart6, (uint8_t *)"1", 1, 0xFFFF);
//   HAL_UART_Transmit(&huart1, (uint8_t *)"1", 1, 0xFFFF);
    osDelay(5);
  }
  /* USER CODE END UTIL_Task */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */
