/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2020 STMicroelectronics.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by ST under Ultimate Liberty license
  * SLA0044, the "License"; You may not use this file except in compliance with
  * the License. You may obtain a copy of the License at:
  *                             www.st.com/SLA0044
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include "app_touchgfx.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "Components/ili9341/ili9341.h"
#include "gui/common/AppConfig.h"
#include "queue.h"
#include <stdio.h>
#include <stdarg.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef struct
{
  int32_t minAmbient;
  int32_t maxAmbient;
  uint32_t sampleCount;
} SensorStats;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define REFRESH_COUNT           ((uint32_t)1386)   /* SDRAM refresh counter */
#define SDRAM_TIMEOUT           ((uint32_t)0xFFFF)
#define APP_TURN_AUTO_CANCEL_MS     5000U

#define APP_HEALTH_SENSOR_BIT       (1UL << 0)
#define APP_HEALTH_CONTROL_BIT      (1UL << 1)
#define APP_HEALTH_WARNING_BIT      (1UL << 2)
#define APP_HEALTH_REQUIRED_FLAGS   \
      (APP_HEALTH_SENSOR_BIT  |     \
       APP_HEALTH_CONTROL_BIT |     \
       APP_HEALTH_WARNING_BIT)
#define APP_HEALTH_WAIT_MS          1000U
/* 고장 주입 시험용. 여기에 넣은 비트(예: APP_HEALTH_SENSOR_BIT)의 태스크 신호를 보내지 않는다. 0U면 정상 동작 */
#define APP_HEALTH_TEST_DROP_MASK   0U

/**
  * @brief  FMC SDRAM Mode definition register defines
  */
#define SDRAM_MODEREG_BURST_LENGTH_1             ((uint16_t)0x0000)
#define SDRAM_MODEREG_BURST_LENGTH_2             ((uint16_t)0x0001)
#define SDRAM_MODEREG_BURST_LENGTH_4             ((uint16_t)0x0002)
#define SDRAM_MODEREG_BURST_LENGTH_8             ((uint16_t)0x0004)
#define SDRAM_MODEREG_BURST_TYPE_SEQUENTIAL      ((uint16_t)0x0000)
#define SDRAM_MODEREG_BURST_TYPE_INTERLEAVED     ((uint16_t)0x0008)
#define SDRAM_MODEREG_CAS_LATENCY_2              ((uint16_t)0x0020)
#define SDRAM_MODEREG_CAS_LATENCY_3              ((uint16_t)0x0030)
#define SDRAM_MODEREG_OPERATING_MODE_STANDARD    ((uint16_t)0x0000)
#define SDRAM_MODEREG_WRITEBURST_MODE_PROGRAMMED ((uint16_t)0x0000)
#define SDRAM_MODEREG_WRITEBURST_MODE_SINGLE     ((uint16_t)0x0200)

#define I2C3_TIMEOUT_MAX                    0x3000 /*<! The value of the maximal timeout for I2C waiting loops */
#define SPI5_TIMEOUT_MAX                    0x1000
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

CRC_HandleTypeDef hcrc;

DMA2D_HandleTypeDef hdma2d;

I2C_HandleTypeDef hi2c3;

IWDG_HandleTypeDef hiwdg;

LTDC_HandleTypeDef hltdc;

SPI_HandleTypeDef hspi5;

UART_HandleTypeDef huart1;

SDRAM_HandleTypeDef hsdram1;

/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for GUI_Task */
osThreadId_t GUI_TaskHandle;
const osThreadAttr_t GUI_Task_attributes = {
  .name = "GUI_Task",
  .stack_size = 8192 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for sensorTask */
osThreadId_t sensorTaskHandle;
const osThreadAttr_t sensorTask_attributes = {
  .name = "sensorTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for controlTask */
osThreadId_t controlTaskHandle;
const osThreadAttr_t controlTask_attributes = {
  .name = "controlTask",
  .stack_size = 384 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for loggerTask */
osThreadId_t loggerTaskHandle;
const osThreadAttr_t loggerTask_attributes = {
  .name = "loggerTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for warningTask */
osThreadId_t warningTaskHandle;
const osThreadAttr_t warningTask_attributes = {
  .name = "warningTask",
  .stack_size = 384 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for healthTask */
osThreadId_t healthTaskHandle;
const osThreadAttr_t healthTask_attributes = {
  .name = "healthTask",
  .stack_size = 384 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for sensorQueue */
osMessageQueueId_t sensorQueueHandle;
const osMessageQueueAttr_t sensorQueue_attributes = {
  .name = "sensorQueue"
};
/* Definitions for commandQueue */
osMessageQueueId_t commandQueueHandle;
const osMessageQueueAttr_t commandQueue_attributes = {
  .name = "commandQueue"
};
/* Definitions for stateQueue */
osMessageQueueId_t stateQueueHandle;
const osMessageQueueAttr_t stateQueue_attributes = {
  .name = "stateQueue"
};
/* Definitions for logQueue */
osMessageQueueId_t logQueueHandle;
const osMessageQueueAttr_t logQueue_attributes = {
  .name = "logQueue"
};
/* Definitions for warningQueue */
osMessageQueueId_t warningQueueHandle;
const osMessageQueueAttr_t warningQueue_attributes = {
  .name = "warningQueue"
};
/* Definitions for turnCancelTimer */
osTimerId_t turnCancelTimerHandle;
const osTimerAttr_t turnCancelTimer_attributes = {
  .name = "turnCancelTimer"
};
/* Definitions for statsMutex */
osMutexId_t statsMutexHandle;
const osMutexAttr_t statsMutex_attributes = {
  .name = "statsMutex"
};
/* Definitions for adcSem */
osSemaphoreId_t adcSemHandle;
const osSemaphoreAttr_t adcSem_attributes = {
  .name = "adcSem"
};
/* Definitions for healthEvent */
osEventFlagsId_t healthEventHandle;
const osEventFlagsAttr_t healthEvent_attributes = {
  .name = "healthEvent"
};
/* USER CODE BEGIN PV */
volatile uint16_t adcBuf[2];

static SensorStats sensorStats;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_CRC_Init(void);
static void MX_I2C3_Init(void);
static void MX_SPI5_Init(void);
static void MX_FMC_Init(void);
static void MX_LTDC_Init(void);
static void MX_DMA2D_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_ADC1_Init(void);
static void MX_IWDG_Init(void);
void StartDefaultTask(void *argument);
extern void TouchGFX_Task(void *argument);
extern void StartSensorTask(void *argument);
extern void StartControlTask(void *argument);
extern void StartLoggerTask(void *argument);
void StartWarningTask(void *argument);
void StartHealthTask(void *argument);
void TurnCancelTimerCallback(void *argument);

/* USER CODE BEGIN PFP */
static void appLog(const char* fmt, ...);
static void PutLatest(osMessageQueueId_t queue, const void* item);
static void ReportHealth(uint32_t bit);
static void ToggleTurnSignal(AppState* state, uint8_t direction, uint32_t* lastBlinkTick,
                             uint32_t* turnStartTick, uint32_t cancelTicks);
static void LogResetCause(void);
static void LogStackSpace(void);

static void BSP_SDRAM_Initialization_Sequence(SDRAM_HandleTypeDef *hsdram, FMC_SDRAM_CommandTypeDef *Command);



static uint8_t            I2C3_ReadData(uint8_t Addr, uint8_t Reg);
static void               I2C3_WriteData(uint8_t Addr, uint8_t Reg, uint8_t Value);
static uint8_t            I2C3_ReadBuffer(uint8_t Addr, uint8_t Reg, uint8_t *pBuffer, uint16_t Length);

/* SPIx bus function */
static void               SPI5_Write(uint16_t Value);
static uint32_t           SPI5_Read(uint8_t ReadSize);
static void               SPI5_Error(void);

/* Link function for LCD peripheral */
void                      LCD_IO_Init(void);
void                      LCD_IO_WriteData(uint16_t RegValue);
void                      LCD_IO_WriteReg(uint8_t Reg);
uint32_t                  LCD_IO_ReadData(uint16_t RegValue, uint8_t ReadSize);
void                      LCD_Delay(uint32_t delay);

/* IOExpander IO functions */
void                      IOE_Init(void);
void                      IOE_ITConfig(void);
void                      IOE_Delay(uint32_t Delay);
void                      IOE_Write(uint8_t Addr, uint8_t Reg, uint8_t Value);
uint8_t                   IOE_Read(uint8_t Addr, uint8_t Reg);
uint16_t                  IOE_ReadMultiple(uint8_t Addr, uint8_t Reg, uint8_t *pBuffer, uint16_t Length);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static LCD_DrvTypeDef* LcdDrv;

uint32_t I2c3Timeout = I2C3_TIMEOUT_MAX; /*<! Value of Timeout when I2C communication fails */
uint32_t Spi5Timeout = SPI5_TIMEOUT_MAX; /*<! Value of Timeout when SPI communication fails */

int __io_putchar(int ch)
{
 if ( ch == '\n' )
 HAL_UART_Transmit(&huart1, (uint8_t*)&"\r", 1, HAL_MAX_DELAY);
 HAL_UART_Transmit(&huart1, (uint8_t*)&ch, 1, HAL_MAX_DELAY);
 return ch;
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
  /* 디버거 중단점에서 멈춘 동안에는 IWDG 카운터도 멈춘다. 디버거 없이 실행할 때는 영향이 없다. */
  __HAL_DBGMCU_FREEZE_IWDG();
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_CRC_Init();
  MX_I2C3_Init();
  MX_SPI5_Init();
  MX_FMC_Init();
  MX_LTDC_Init();
  MX_DMA2D_Init();
  MX_USART1_UART_Init();
  MX_ADC1_Init();
  MX_IWDG_Init();
  MX_TouchGFX_Init();
  /* Call PreOsInit function */
  MX_TouchGFX_PreOSInit();
  /* USER CODE BEGIN 2 */

  printf("HELLO, STM32!\n");
  LogResetCause();

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();
  /* Create the mutex(es) */
  /* creation of statsMutex */
  statsMutexHandle = osMutexNew(&statsMutex_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  if (statsMutexHandle == NULL) { Error_Handler(); }
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* creation of adcSem */
  adcSemHandle = osSemaphoreNew(1, 0, &adcSem_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  if (adcSemHandle == NULL) { Error_Handler(); }
  /* USER CODE END RTOS_SEMAPHORES */

  /* Create the timer(s) */
  /* creation of turnCancelTimer */
  turnCancelTimerHandle = osTimerNew(TurnCancelTimerCallback, osTimerOnce, NULL, &turnCancelTimer_attributes);

  /* USER CODE BEGIN RTOS_TIMERS */
  if(turnCancelTimerHandle == NULL) { Error_Handler(); }
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of sensorQueue */
  sensorQueueHandle = osMessageQueueNew (1, sizeof(SensorData), &sensorQueue_attributes);

  /* creation of commandQueue */
  commandQueueHandle = osMessageQueueNew (16, sizeof(AppCommand), &commandQueue_attributes);

  /* creation of stateQueue */
  stateQueueHandle = osMessageQueueNew (1, sizeof(AppState), &stateQueue_attributes);

  /* creation of logQueue */
  logQueueHandle = osMessageQueueNew (16, sizeof(LogMsg), &logQueue_attributes);

  /* creation of warningQueue */
  warningQueueHandle = osMessageQueueNew (1, sizeof(AppState), &warningQueue_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */

  if (sensorQueueHandle == NULL || commandQueueHandle == NULL ||
      stateQueueHandle == NULL || logQueueHandle == NULL || warningQueueHandle == NULL)
  {
    Error_Handler();
  }
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* creation of GUI_Task */
  GUI_TaskHandle = osThreadNew(TouchGFX_Task, NULL, &GUI_Task_attributes);

  /* creation of sensorTask */
  sensorTaskHandle = osThreadNew(StartSensorTask, NULL, &sensorTask_attributes);

  /* creation of controlTask */
  controlTaskHandle = osThreadNew(StartControlTask, NULL, &controlTask_attributes);

  /* creation of loggerTask */
  loggerTaskHandle = osThreadNew(StartLoggerTask, NULL, &loggerTask_attributes);

  /* creation of warningTask */
  warningTaskHandle = osThreadNew(StartWarningTask, NULL, &warningTask_attributes);

  /* creation of healthTask */
  healthTaskHandle = osThreadNew(StartHealthTask, NULL, &healthTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */

  if (defaultTaskHandle == NULL || GUI_TaskHandle == NULL ||
      sensorTaskHandle == NULL || controlTaskHandle == NULL ||
      loggerTaskHandle == NULL || warningTaskHandle == NULL ||
      healthTaskHandle == NULL)
  {
    Error_Handler();
  }
  /* USER CODE END RTOS_THREADS */

  /* creation of healthEvent */
  healthEventHandle = osEventFlagsNew(&healthEvent_attributes);

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  if (healthEventHandle == NULL) {
    Error_Handler();
  }
  /* USER CODE END RTOS_EVENTS */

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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = ENABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 2;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_5;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_480CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_14;
  sConfig.Rank = 2;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief CRC Initialization Function
  * @param None
  * @retval None
  */
static void MX_CRC_Init(void)
{

  /* USER CODE BEGIN CRC_Init 0 */

  /* USER CODE END CRC_Init 0 */

  /* USER CODE BEGIN CRC_Init 1 */

  /* USER CODE END CRC_Init 1 */
  hcrc.Instance = CRC;
  if (HAL_CRC_Init(&hcrc) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN CRC_Init 2 */

  /* USER CODE END CRC_Init 2 */

}

/**
  * @brief DMA2D Initialization Function
  * @param None
  * @retval None
  */
static void MX_DMA2D_Init(void)
{

  /* USER CODE BEGIN DMA2D_Init 0 */

  /* USER CODE END DMA2D_Init 0 */

  /* USER CODE BEGIN DMA2D_Init 1 */

  /* USER CODE END DMA2D_Init 1 */
  hdma2d.Instance = DMA2D;
  hdma2d.Init.Mode = DMA2D_M2M;
  hdma2d.Init.ColorMode = DMA2D_OUTPUT_RGB565;
  hdma2d.Init.OutputOffset = 0;
  hdma2d.LayerCfg[1].InputOffset = 0;
  hdma2d.LayerCfg[1].InputColorMode = DMA2D_INPUT_RGB565;
  hdma2d.LayerCfg[1].AlphaMode = DMA2D_NO_MODIF_ALPHA;
  hdma2d.LayerCfg[1].InputAlpha = 0;
  if (HAL_DMA2D_Init(&hdma2d) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_DMA2D_ConfigLayer(&hdma2d, 1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DMA2D_Init 2 */

  /* USER CODE END DMA2D_Init 2 */

}

/**
  * @brief I2C3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C3_Init(void)
{

  /* USER CODE BEGIN I2C3_Init 0 */

  /* USER CODE END I2C3_Init 0 */

  /* USER CODE BEGIN I2C3_Init 1 */

  /* USER CODE END I2C3_Init 1 */
  hi2c3.Instance = I2C3;
  hi2c3.Init.ClockSpeed = 100000;
  hi2c3.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c3.Init.OwnAddress1 = 0;
  hi2c3.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c3.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c3.Init.OwnAddress2 = 0;
  hi2c3.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c3.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c3) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c3, I2C_ANALOGFILTER_DISABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c3, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C3_Init 2 */

  /* USER CODE END I2C3_Init 2 */

}

/**
  * @brief IWDG Initialization Function
  * @param None
  * @retval None
  */
static void MX_IWDG_Init(void)
{

  /* USER CODE BEGIN IWDG_Init 0 */

  /* USER CODE END IWDG_Init 0 */

  /* USER CODE BEGIN IWDG_Init 1 */

  /* USER CODE END IWDG_Init 1 */
  hiwdg.Instance = IWDG;
  hiwdg.Init.Prescaler = IWDG_PRESCALER_64;
  hiwdg.Init.Reload = 2499;
  if (HAL_IWDG_Init(&hiwdg) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN IWDG_Init 2 */

  /* USER CODE END IWDG_Init 2 */

}

/**
  * @brief LTDC Initialization Function
  * @param None
  * @retval None
  */
static void MX_LTDC_Init(void)
{

  /* USER CODE BEGIN LTDC_Init 0 */

  /* USER CODE END LTDC_Init 0 */

  LTDC_LayerCfgTypeDef pLayerCfg = {0};

  /* USER CODE BEGIN LTDC_Init 1 */

  /* USER CODE END LTDC_Init 1 */
  hltdc.Instance = LTDC;
  hltdc.Init.HSPolarity = LTDC_HSPOLARITY_AL;
  hltdc.Init.VSPolarity = LTDC_VSPOLARITY_AL;
  hltdc.Init.DEPolarity = LTDC_DEPOLARITY_AL;
  hltdc.Init.PCPolarity = LTDC_PCPOLARITY_IPC;
  hltdc.Init.HorizontalSync = 9;
  hltdc.Init.VerticalSync = 1;
  hltdc.Init.AccumulatedHBP = 29;
  hltdc.Init.AccumulatedVBP = 3;
  hltdc.Init.AccumulatedActiveW = 269;
  hltdc.Init.AccumulatedActiveH = 323;
  hltdc.Init.TotalWidth = 279;
  hltdc.Init.TotalHeigh = 327;
  hltdc.Init.Backcolor.Blue = 0;
  hltdc.Init.Backcolor.Green = 0;
  hltdc.Init.Backcolor.Red = 0;
  if (HAL_LTDC_Init(&hltdc) != HAL_OK)
  {
    Error_Handler();
  }
  pLayerCfg.WindowX0 = 0;
  pLayerCfg.WindowX1 = 240;
  pLayerCfg.WindowY0 = 0;
  pLayerCfg.WindowY1 = 320;
  pLayerCfg.PixelFormat = LTDC_PIXEL_FORMAT_RGB565;
  pLayerCfg.Alpha = 255;
  pLayerCfg.Alpha0 = 0;
  pLayerCfg.BlendingFactor1 = LTDC_BLENDING_FACTOR1_CA;
  pLayerCfg.BlendingFactor2 = LTDC_BLENDING_FACTOR2_CA;
  pLayerCfg.FBStartAdress = 0;
  pLayerCfg.ImageWidth = 240;
  pLayerCfg.ImageHeight = 320;
  pLayerCfg.Backcolor.Blue = 0;
  pLayerCfg.Backcolor.Green = 0;
  pLayerCfg.Backcolor.Red = 0;
  if (HAL_LTDC_ConfigLayer(&hltdc, &pLayerCfg, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN LTDC_Init 2 */
    /*Select the device */
  LcdDrv = &ili9341_drv;
  /* LCD Init */
  LcdDrv->Init();

  LcdDrv->DisplayOff();
  /* USER CODE END LTDC_Init 2 */

}

/**
  * @brief SPI5 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI5_Init(void)
{

  /* USER CODE BEGIN SPI5_Init 0 */

  /* USER CODE END SPI5_Init 0 */

  /* USER CODE BEGIN SPI5_Init 1 */

  /* USER CODE END SPI5_Init 1 */
  /* SPI5 parameter configuration*/
  hspi5.Instance = SPI5;
  hspi5.Init.Mode = SPI_MODE_MASTER;
  hspi5.Init.Direction = SPI_DIRECTION_2LINES;
  hspi5.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi5.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi5.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi5.Init.NSS = SPI_NSS_SOFT;
  hspi5.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi5.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi5.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi5.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi5.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi5) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI5_Init 2 */



  /* USER CODE END SPI5_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

}

/* FMC initialization function */
static void MX_FMC_Init(void)
{

  /* USER CODE BEGIN FMC_Init 0 */

  /* USER CODE END FMC_Init 0 */

  FMC_SDRAM_TimingTypeDef SdramTiming = {0};

  /* USER CODE BEGIN FMC_Init 1 */

  /* USER CODE END FMC_Init 1 */

  /** Perform the SDRAM1 memory initialization sequence
  */
  hsdram1.Instance = FMC_SDRAM_DEVICE;
  /* hsdram1.Init */
  hsdram1.Init.SDBank = FMC_SDRAM_BANK2;
  hsdram1.Init.ColumnBitsNumber = FMC_SDRAM_COLUMN_BITS_NUM_8;
  hsdram1.Init.RowBitsNumber = FMC_SDRAM_ROW_BITS_NUM_12;
  hsdram1.Init.MemoryDataWidth = FMC_SDRAM_MEM_BUS_WIDTH_16;
  hsdram1.Init.InternalBankNumber = FMC_SDRAM_INTERN_BANKS_NUM_4;
  hsdram1.Init.CASLatency = FMC_SDRAM_CAS_LATENCY_3;
  hsdram1.Init.WriteProtection = FMC_SDRAM_WRITE_PROTECTION_DISABLE;
  hsdram1.Init.SDClockPeriod = FMC_SDRAM_CLOCK_PERIOD_2;
  hsdram1.Init.ReadBurst = FMC_SDRAM_RBURST_DISABLE;
  hsdram1.Init.ReadPipeDelay = FMC_SDRAM_RPIPE_DELAY_1;
  /* SdramTiming */
  SdramTiming.LoadToActiveDelay = 2;
  SdramTiming.ExitSelfRefreshDelay = 7;
  SdramTiming.SelfRefreshTime = 4;
  SdramTiming.RowCycleDelay = 7;
  SdramTiming.WriteRecoveryTime = 3;
  SdramTiming.RPDelay = 2;
  SdramTiming.RCDDelay = 2;

  if (HAL_SDRAM_Init(&hsdram1, &SdramTiming) != HAL_OK)
  {
    Error_Handler( );
  }

  /* USER CODE BEGIN FMC_Init 2 */

  FMC_SDRAM_CommandTypeDef command;

  /* Program the SDRAM external device */
  BSP_SDRAM_Initialization_Sequence(&hsdram1, &command);
  /* USER CODE END FMC_Init 2 */
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, VSYNC_FREQ_Pin|RENDER_TIME_Pin|FRAME_RATE_Pin|MCU_ACTIVE_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12|GPIO_PIN_13, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOG, HeadLight_Pin|TurnLeft_Pin|TurnRight_Pin|LD3_Pin
                          |LD4_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : VSYNC_FREQ_Pin RENDER_TIME_Pin FRAME_RATE_Pin MCU_ACTIVE_Pin */
  GPIO_InitStruct.Pin = VSYNC_FREQ_Pin|RENDER_TIME_Pin|FRAME_RATE_Pin|MCU_ACTIVE_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : PC2 */
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PD12 PD13 */
  GPIO_InitStruct.Pin = GPIO_PIN_12|GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pins : HeadLight_Pin TurnLeft_Pin TurnRight_Pin LD3_Pin
                           LD4_Pin */
  GPIO_InitStruct.Pin = HeadLight_Pin|TurnLeft_Pin|TurnRight_Pin|LD3_Pin
                          |LD4_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc)
{
  if (hadc->Instance == ADC1 && adcSemHandle != NULL)
  {
    osSemaphoreRelease(adcSemHandle);
  }
}

/* 길이 1 큐에 최신값을 덮어쓴다. 수신 측은 항상 가장 최근 값만 받는다. */
static void PutLatest(osMessageQueueId_t queue, const void* item)
{
  (void)xQueueOverwrite((QueueHandle_t)queue, item);
}

/* HealthTask에 이 태스크가 정상 동작했음을 알린다. 고장 주입 마스크에 든 비트는 보내지 않는다. */
static void ReportHealth(uint32_t bit)
{
  if ((APP_HEALTH_TEST_DROP_MASK & bit) == 0U)
  {
    osEventFlagsSet(healthEventHandle, bit);
  }
}

uint8_t App_PostCommand(AppCommand command)
{
  if (commandQueueHandle == NULL)
  {
    return 0U;
  }

  return osMessageQueuePut(commandQueueHandle, &command, 0U, 0U) == osOK;
}

uint8_t App_ReadState(AppState* state)
{
  if (state == NULL || stateQueueHandle == NULL)
  {
    return 0U;
  }

  return osMessageQueueGet(stateQueueHandle, state, NULL, 0U) == osOK;
}

void App_ReportDroppedCommand(AppCommand command)
{
  appLog("GUI command dropped: %u\n", (unsigned)command);
}

static void appLog(const char* fmt, ...)
{
  LogMsg m;
  va_list ap;

  if (logQueueHandle == NULL)
  {
    return;
  }

  va_start(ap, fmt);
  vsnprintf(m.text, sizeof(m.text), fmt, ap);
  va_end(ap);

  osMessageQueuePut(logQueueHandle, &m, 0, 0);
}

/* 직전 리셋 원인을 출력하고 플래그를 지운다. 전원 투입 시에는 POR/BOR/PIN이 함께 켜지므로 앞 순서가 우선한다. */
static void LogResetCause(void)
{
  const char* cause = "unknown";

  if (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST) != RESET)
  {
    cause = "IWDG";
  }
  else if (__HAL_RCC_GET_FLAG(RCC_FLAG_WWDGRST) != RESET)
  {
    cause = "WWDG";
  }
  else if (__HAL_RCC_GET_FLAG(RCC_FLAG_SFTRST) != RESET)
  {
    cause = "software";
  }
  else if (__HAL_RCC_GET_FLAG(RCC_FLAG_LPWRRST) != RESET)
  {
    cause = "low-power";
  }
  else if (__HAL_RCC_GET_FLAG(RCC_FLAG_PORRST) != RESET)
  {
    cause = "power-on";
  }
  else if (__HAL_RCC_GET_FLAG(RCC_FLAG_BORRST) != RESET)
  {
    cause = "brown-out";
  }
  else if (__HAL_RCC_GET_FLAG(RCC_FLAG_PINRST) != RESET)
  {
    cause = "NRST pin";
  }

  printf("[boot] reset cause = %s\n", cause);
  __HAL_RCC_CLEAR_RESET_FLAGS();
}

/* 태스크별 스택 최저 여유량(byte)을 출력한다. 0에 가까우면 스택을 늘려야 한다. */
static void LogStackSpace(void)
{
  printf("[stack] free bytes gui=%lu sensor=%lu control=%lu warning=%lu\n",
         (unsigned long)osThreadGetStackSpace(GUI_TaskHandle),
         (unsigned long)osThreadGetStackSpace(sensorTaskHandle),
         (unsigned long)osThreadGetStackSpace(controlTaskHandle),
         (unsigned long)osThreadGetStackSpace(warningTaskHandle));
  printf("[stack] free bytes health=%lu logger=%lu default=%lu\n",
         (unsigned long)osThreadGetStackSpace(healthTaskHandle),
         (unsigned long)osThreadGetStackSpace(loggerTaskHandle),
         (unsigned long)osThreadGetStackSpace(defaultTaskHandle));
}

void StartSensorTask(void *argument)
{
  const int SMOOTH_SHIFT = 3;
  const uint32_t sensorPeriodTicks =
      (APP_SENSOR_PERIOD_MS * osKernelGetTickFreq() + 999U) / 1000U;

  int32_t ambient = 3700;
  int32_t pot = 1500;
  uint8_t failureReported = 0;
  uint32_t nextSampleTick = osKernelGetTickCount();

  UNUSED(argument);

  for (;;)
  {
    osSemaphoreAcquire(adcSemHandle, 0U);

    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adcBuf, 2) == HAL_OK)
    {
      if (osSemaphoreAcquire(adcSemHandle, 100) == osOK)
      {
        ambient += ((int32_t)adcBuf[0] - ambient) >> SMOOTH_SHIFT;
        pot     += ((int32_t)adcBuf[1] - pot)     >> SMOOTH_SHIFT;

        SensorData d;
        d.ambientRaw = ambient;
        d.potRaw     = pot;
        d.speedKmh   = (pot * APP_MAX_SPEED_KMH) / APP_ADC_MAX_VALUE;
        d.rpmPercent = (pot * 100) / APP_ADC_MAX_VALUE;

        PutLatest(sensorQueueHandle, &d);
        ReportHealth(APP_HEALTH_SENSOR_BIT);
        if (osMutexAcquire(statsMutexHandle, 10) == osOK)
        {
          if (sensorStats.sampleCount == 0)
          {
            sensorStats.minAmbient = ambient;
            sensorStats.maxAmbient = ambient;
          }
          else if (ambient < sensorStats.minAmbient)
          {
            sensorStats.minAmbient = ambient;
          }
          else if (ambient > sensorStats.maxAmbient)
          {
            sensorStats.maxAmbient = ambient;
          }
          sensorStats.sampleCount++;
          osMutexRelease(statsMutexHandle);
        }
        failureReported = 0;
      }
      else if (!failureReported)
      {
        failureReported = 1;
        appLog("ADC timeout\n");
      }

      HAL_ADC_Stop_DMA(&hadc1);
    }
    else if (!failureReported)
    {
      failureReported = 1;
      appLog("ADC start failed\n");
    }

    nextSampleTick += sensorPeriodTicks;

    uint32_t now = osKernelGetTickCount();
    if ((int32_t)(nextSampleTick - now) > 0)
    {
      osDelayUntil(nextSampleTick);
    }
    else
    {
      nextSampleTick = now;
    }
  }
}

/* 좌/우 방향지시등을 켜거나 끈다. 켜면 자동 해제 타이머를 다시 시작하고, 시작에 성공한 시각을 기억한다.
   시작에 실패하면 앞서 돌던 타이머가 그대로 남으므로 시각도 그 타이머 기준으로 둔다. */
static void ToggleTurnSignal(AppState* state, uint8_t direction, uint32_t* lastBlinkTick,
                             uint32_t* turnStartTick, uint32_t cancelTicks)
{
  state->turnSignal = (state->turnSignal == direction) ? APP_TURN_NONE : direction;
  state->blinkOn = 1U;
  *lastBlinkTick = osKernelGetTickCount();

  if (state->turnSignal == APP_TURN_NONE)
  {
    (void)osTimerStop(turnCancelTimerHandle);
    return;
  }

  const uint32_t startTick = osKernelGetTickCount();
  if (osTimerStart(turnCancelTimerHandle, cancelTicks) != osOK)
  {
    appLog("Turn timer start failed\n");
    return;
  }
  *turnStartTick = startTick;
}

void StartControlTask(void *argument)
{
  AppState state = {
    .ambientRaw = 3700,
    .potRaw = 1500,
    .speedKmh = 65,
    .rpmPercent = 36,
    .headlightMode = APP_HEADLIGHT_AUTO,
    .headlightOn = 0,
    .turnSignal = APP_TURN_NONE,
    .blinkOn = 1,
    .overspeedWarning = 0U,
  };
  uint8_t autoLightOn = 0U;
  uint8_t lastHeadlight = 0xFFU;
  uint8_t lastLeft = 0xFFU;
  uint8_t lastRight = 0xFFU;
  uint32_t lastBlinkTick = osKernelGetTickCount();
  uint32_t turnStartTick = lastBlinkTick;
  const uint32_t turnCancelTicks = (APP_TURN_AUTO_CANCEL_MS * osKernelGetTickFreq() + 999U) / 1000U;
  const uint32_t blinkPeriodTicks = (APP_BLINK_PERIOD_MS * osKernelGetTickFreq() + 999U) / 1000U;

  UNUSED(argument);

  for (;;)
  {
    AppCommand command;
    SensorData sensor;

    while (osMessageQueueGet(commandQueueHandle, &command, NULL, 0U) == osOK)
    {
      if (command == APP_CMD_HEADLIGHT_CYCLE)
      {
        state.headlightMode = (state.headlightMode + 1U) % 3U;
      }
      else if ((command == APP_CMD_TURN_LEFT || command == APP_CMD_TURN_RIGHT) &&
               state.turnSignal == APP_TURN_HAZARD)
      {
        continue;
      }
      else if (command == APP_CMD_TURN_LEFT)
      {
        ToggleTurnSignal(&state, APP_TURN_LEFT, &lastBlinkTick, &turnStartTick, turnCancelTicks);
      }
      else if (command == APP_CMD_TURN_RIGHT)
      {
        ToggleTurnSignal(&state, APP_TURN_RIGHT, &lastBlinkTick, &turnStartTick, turnCancelTicks);
      }
      else if (command == APP_CMD_HAZARD_TOGGLE)
      {
        state.turnSignal = (state.turnSignal == APP_TURN_HAZARD)
                         ? APP_TURN_NONE : APP_TURN_HAZARD;
        state.blinkOn = 1U;
        lastBlinkTick = osKernelGetTickCount();

        (void)osTimerStop(turnCancelTimerHandle);
      }
      else if (command == APP_CMD_TURN_CANCEL)
      {
        /* 타이머는 마지막으로 시작한 시각 + 5초 이후에만 만료되므로, 그보다 이른 취소는 이전 타이머가 남긴 명령이다.
           (osTimerIsRunning은 타이머 태스크가 시작 명령을 처리하기 전이면 0을 돌려주어 판단에 쓸 수 없다.) */
        if (state.turnSignal == APP_TURN_LEFT ||
            state.turnSignal == APP_TURN_RIGHT)
        {
          if ((osKernelGetTickCount() - turnStartTick) >= turnCancelTicks)
          {
            state.turnSignal = APP_TURN_NONE;
            state.blinkOn = 1U;
          }
          else
          {
            appLog("Stale turn cancel ignored\n");
          }
        }
      }
    }

    if (osMessageQueueGet(sensorQueueHandle, &sensor, NULL, 20U) == osOK)
    {
      state.ambientRaw = sensor.ambientRaw;
      state.potRaw = sensor.potRaw;
      state.speedKmh = sensor.speedKmh;
      state.rpmPercent = sensor.rpmPercent;

      if (!autoLightOn && state.ambientRaw < APP_LIGHT_ON_THRESHOLD)
      {
        autoLightOn = 1U;
      }
      else if (autoLightOn && state.ambientRaw > APP_LIGHT_OFF_THRESHOLD)
      {
        autoLightOn = 0U;
      }
    }

    if (state.turnSignal == APP_TURN_NONE)
    {
      state.blinkOn = 1U;
      lastBlinkTick = osKernelGetTickCount();
    }
    else
    {
      uint32_t now = osKernelGetTickCount();
      uint32_t elapsed = now - lastBlinkTick;

      if (elapsed >= blinkPeriodTicks)
      {
        uint32_t periods = elapsed / blinkPeriodTicks;
        lastBlinkTick += periods * blinkPeriodTicks;
        if ((periods & 1U) != 0U)
        {
          state.blinkOn = !state.blinkOn;
        }
      }
    }

    if (state.headlightMode == APP_HEADLIGHT_AUTO)
    {
      state.headlightOn = autoLightOn;
    }
    else
    {
      state.headlightOn = (state.headlightMode == APP_HEADLIGHT_ON);
    }

    uint8_t leftOn = (state.turnSignal == APP_TURN_LEFT || state.turnSignal == APP_TURN_HAZARD) && state.blinkOn;
    uint8_t rightOn = (state.turnSignal == APP_TURN_RIGHT || state.turnSignal == APP_TURN_HAZARD) && state.blinkOn;

    if (state.headlightOn != lastHeadlight || leftOn != lastLeft || rightOn != lastRight)
    {
      HAL_GPIO_WritePin(HeadLight_GPIO_Port, HeadLight_Pin,
                        state.headlightOn ? GPIO_PIN_SET : GPIO_PIN_RESET);
      HAL_GPIO_WritePin(TurnLeft_GPIO_Port, TurnLeft_Pin,
                        leftOn ? GPIO_PIN_SET : GPIO_PIN_RESET);
      HAL_GPIO_WritePin(TurnRight_GPIO_Port, TurnRight_Pin,
                        rightOn ? GPIO_PIN_SET : GPIO_PIN_RESET);

      lastHeadlight = state.headlightOn;
      lastLeft = leftOn;
      lastRight = rightOn;
    }

    PutLatest(warningQueueHandle, &state);
    ReportHealth(APP_HEALTH_CONTROL_BIT);
  }
}

void StartLoggerTask(void *argument)
{
  LogMsg m;
  uint32_t nextStats = 5000;

  UNUSED(argument);

  for (;;)
  {
    if (osMessageQueueGet(logQueueHandle, &m, NULL, 100) == osOK)
    {
      printf("%s", m.text);
    }

    if ((int32_t)(osKernelGetTickCount() - nextStats) >= 0)
    {
      SensorStats s;

      nextStats += 5000;

      if (osMutexAcquire(statsMutexHandle, 10) == osOK)
      {
        s = sensorStats;
        osMutexRelease(statsMutexHandle);

        printf("[stats] ambient min=%ld max=%ld samples=%lu\n",
               (long)s.minAmbient, (long)s.maxAmbient,
               (unsigned long)s.sampleCount);
      }

      LogStackSpace();
    }
  }
}

void vApplicationMallocFailedHook(void)
{
  Error_Handler();
}

void vApplicationStackOverflowHook(TaskHandle_t task, char* taskName)
{
  UNUSED(task);
  UNUSED(taskName);
  Error_Handler();
}

/**
  * @brief  Perform the SDRAM external memory initialization sequence
  * @param  hsdram: SDRAM handle
  * @param  Command: Pointer to SDRAM command structure
  * @retval None
  */
static void BSP_SDRAM_Initialization_Sequence(SDRAM_HandleTypeDef *hsdram, FMC_SDRAM_CommandTypeDef *Command)
{
 __IO uint32_t tmpmrd =0;

  /* Step 1:  Configure a clock configuration enable command */
  Command->CommandMode             = FMC_SDRAM_CMD_CLK_ENABLE;
  Command->CommandTarget           = FMC_SDRAM_CMD_TARGET_BANK2;
  Command->AutoRefreshNumber       = 1;
  Command->ModeRegisterDefinition  = 0;

  /* Send the command */
  HAL_SDRAM_SendCommand(hsdram, Command, SDRAM_TIMEOUT);

  /* Step 2: Insert 100 us minimum delay */
  /* Inserted delay is equal to 1 ms due to systick time base unit (ms) */
  HAL_Delay(1);

  /* Step 3: Configure a PALL (precharge all) command */
  Command->CommandMode             = FMC_SDRAM_CMD_PALL;
  Command->CommandTarget           = FMC_SDRAM_CMD_TARGET_BANK2;
  Command->AutoRefreshNumber       = 1;
  Command->ModeRegisterDefinition  = 0;

  /* Send the command */
  HAL_SDRAM_SendCommand(hsdram, Command, SDRAM_TIMEOUT);

  /* Step 4: Configure an Auto Refresh command */
  Command->CommandMode             = FMC_SDRAM_CMD_AUTOREFRESH_MODE;
  Command->CommandTarget           = FMC_SDRAM_CMD_TARGET_BANK2;
  Command->AutoRefreshNumber       = 4;
  Command->ModeRegisterDefinition  = 0;

  /* Send the command */
  HAL_SDRAM_SendCommand(hsdram, Command, SDRAM_TIMEOUT);

  /* Step 5: Program the external memory mode register */
  tmpmrd = (uint32_t)SDRAM_MODEREG_BURST_LENGTH_1          |
                     SDRAM_MODEREG_BURST_TYPE_SEQUENTIAL   |
                     SDRAM_MODEREG_CAS_LATENCY_3           |
                     SDRAM_MODEREG_OPERATING_MODE_STANDARD |
                     SDRAM_MODEREG_WRITEBURST_MODE_SINGLE;

  Command->CommandMode             = FMC_SDRAM_CMD_LOAD_MODE;
  Command->CommandTarget           = FMC_SDRAM_CMD_TARGET_BANK2;
  Command->AutoRefreshNumber       = 1;
  Command->ModeRegisterDefinition  = tmpmrd;

  /* Send the command */
  HAL_SDRAM_SendCommand(hsdram, Command, SDRAM_TIMEOUT);

  /* Step 6: Set the refresh rate counter */
  /* Set the device refresh rate */
  HAL_SDRAM_ProgramRefreshRate(hsdram, REFRESH_COUNT);
}

/**
  * @brief  IOE Low Level Initialization.
  */
void IOE_Init(void)
{
  //Dummy function called when initializing to stmpe811 to setup the i2c.
  //This is done with cubmx and is therfore not done here.
}

/**
  * @brief  IOE Low Level Interrupt configuration.
  */
void IOE_ITConfig(void)
{
  //Dummy function called when initializing to stmpe811 to setup interupt for the i2c.
  //The interupt is not used in our case, therefore nothing is done here.
}

/**
  * @brief  IOE Writes single data operation.
  * @param  Addr: I2C Address
  * @param  Reg: Reg Address
  * @param  Value: Data to be written
  */
void IOE_Write(uint8_t Addr, uint8_t Reg, uint8_t Value)
{
  I2C3_WriteData(Addr, Reg, Value);
}

/**
  * @brief  IOE Reads single data.
  * @param  Addr: I2C Address
  * @param  Reg: Reg Address
  * @retval The read data
  */
uint8_t IOE_Read(uint8_t Addr, uint8_t Reg)
{
  return I2C3_ReadData(Addr, Reg);
}

/**
  * @brief  IOE Reads multiple data.
  * @param  Addr: I2C Address
  * @param  Reg: Reg Address
  * @param  pBuffer: pointer to data buffer
  * @param  Length: length of the data
  * @retval 0 if no problems to read multiple data
  */
uint16_t IOE_ReadMultiple(uint8_t Addr, uint8_t Reg, uint8_t *pBuffer, uint16_t Length)
{
 return I2C3_ReadBuffer(Addr, Reg, pBuffer, Length);
}

/**
  * @brief  IOE Delay.
  * @param  Delay in ms
  */
void IOE_Delay(uint32_t Delay)
{
  HAL_Delay(Delay);
}

/**
  * @brief  Writes a value in a register of the device through BUS.
  * @param  Addr: Device address on BUS Bus.
  * @param  Reg: The target register address to write
  * @param  Value: The target register value to be written
  */
static void I2C3_WriteData(uint8_t Addr, uint8_t Reg, uint8_t Value)
{
  HAL_StatusTypeDef status = HAL_OK;

  status = HAL_I2C_Mem_Write(&hi2c3, Addr, (uint16_t)Reg, I2C_MEMADD_SIZE_8BIT, &Value, 1, I2c3Timeout);

  /* Check the communication status */
  if(status != HAL_OK)
  {
    /* Re-Initialize the BUS */
    //I2Cx_Error();
  }
}

/**
  * @brief  Reads a register of the device through BUS.
  * @param  Addr: Device address on BUS Bus.
  * @param  Reg: The target register address to write
  * @retval Data read at register address
  */
static uint8_t I2C3_ReadData(uint8_t Addr, uint8_t Reg)
{
  HAL_StatusTypeDef status = HAL_OK;
  uint8_t value = 0;

  status = HAL_I2C_Mem_Read(&hi2c3, Addr, Reg, I2C_MEMADD_SIZE_8BIT, &value, 1, I2c3Timeout);

  /* Check the communication status */
  if(status != HAL_OK)
  {
    /* Re-Initialize the BUS */
    //I2Cx_Error();

  }
  return value;
}

/**
  * @brief  Reads multiple data on the BUS.
  * @param  Addr: I2C Address
  * @param  Reg: Reg Address
  * @param  pBuffer: pointer to read data buffer
  * @param  Length: length of the data
  * @retval 0 if no problems to read multiple data
  */
static uint8_t I2C3_ReadBuffer(uint8_t Addr, uint8_t Reg, uint8_t *pBuffer, uint16_t Length)
{
  HAL_StatusTypeDef status = HAL_OK;

  status = HAL_I2C_Mem_Read(&hi2c3, Addr, (uint16_t)Reg, I2C_MEMADD_SIZE_8BIT, pBuffer, Length, I2c3Timeout);

  /* Check the communication status */
  if(status == HAL_OK)
  {
    return 0;
  }
  else
  {
    /* Re-Initialize the BUS */
    //I2Cx_Error();

    return 1;
  }
}

/**
  * @brief  Reads 4 bytes from device.
  * @param  ReadSize: Number of bytes to read (max 4 bytes)
  * @retval Value read on the SPI
  */
static uint32_t SPI5_Read(uint8_t ReadSize)
{
  HAL_StatusTypeDef status = HAL_OK;
  uint32_t readvalue;

  status = HAL_SPI_Receive(&hspi5, (uint8_t*) &readvalue, ReadSize, Spi5Timeout);

  /* Check the communication status */
  if(status != HAL_OK)
  {
    /* Re-Initialize the BUS */
    SPI5_Error();
  }

  return readvalue;
}

/**
  * @brief  Writes a byte to device.
  * @param  Value: value to be written
  */
static void SPI5_Write(uint16_t Value)
{
  HAL_StatusTypeDef status = HAL_OK;

  status = HAL_SPI_Transmit(&hspi5, (uint8_t*) &Value, 1, Spi5Timeout);

  /* Check the communication status */
  if(status != HAL_OK)
  {
    /* Re-Initialize the BUS */
    SPI5_Error();
  }
}

/**
  * @brief  SPI5 error treatment function.
  */
static void SPI5_Error(void)
{
  /* De-initialize the SPI communication BUS */
  //HAL_SPI_DeInit(&SpiHandle);

  /* Re- Initialize the SPI communication BUS */
  //SPIx_Init();
}

void LCD_IO_Init(void)
{
  /* Set or Reset the control line */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_SET);
}

/**
  * @brief  Writes register value.
  */
void LCD_IO_WriteData(uint16_t RegValue)
{
  /* Set WRX to send data */
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_SET);

  /* Reset LCD control line(/CS) and Send data */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_RESET);
  SPI5_Write(RegValue);

  /* Deselect: Chip Select high */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_SET);
}

/**
  * @brief  Writes register address.
  */
void LCD_IO_WriteReg(uint8_t Reg)
{
  /* Reset WRX to send command */
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_RESET);

  /* Reset LCD control line(/CS) and Send command */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_RESET);
  SPI5_Write(Reg);

  /* Deselect: Chip Select high */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_SET);
}

/**
  * @brief  Reads register value.
  * @param  RegValue Address of the register to read
  * @param  ReadSize Number of bytes to read
  * @retval Content of the register value
  */
uint32_t LCD_IO_ReadData(uint16_t RegValue, uint8_t ReadSize)
{
  uint32_t readvalue = 0;

  /* Select: Chip Select low */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_RESET);

  /* Reset WRX to send command */
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_RESET);

  SPI5_Write(RegValue);

  readvalue = SPI5_Read(ReadSize);

  /* Set WRX to send data */
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_SET);

  /* Deselect: Chip Select high */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_2, GPIO_PIN_SET);

  return readvalue;
}

/**
  * @brief  Wait for loop in ms.
  * @param  Delay in ms.
  */
void LCD_Delay(uint32_t Delay)
{
  HAL_Delay(Delay);
}

/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN 5 */
  for(;;)
  {
    HAL_GPIO_TogglePin(LD4_GPIO_Port, LD4_Pin);
    osDelay(500);
  }
  /* USER CODE END 5 */
}

/* USER CODE BEGIN Header_StartWarningTask */
/**
* @brief Function implementing the warningTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartWarningTask */
void StartWarningTask(void *argument)
{
  /* USER CODE BEGIN StartWarningTask */
  AppState state;
  uint8_t warningActive = 0U;
  uint8_t previousWarning = 0U;

  UNUSED(argument);
  /* Infinite loop */
  for(;;)
  {
    if (osMessageQueueGet(warningQueueHandle, &state, NULL, osWaitForever) == osOK)
    {
      if (!warningActive && state.speedKmh >= APP_OVERSPEED_ON)
      {
        warningActive = 1U;
      }
      else if (warningActive && state.speedKmh <= APP_OVERSPEED_OFF)
      {
        warningActive = 0U;
      }

      state.overspeedWarning = warningActive;

      if (warningActive != previousWarning)
      {
        if (warningActive)
        {
          appLog("Overspeed Warning ON: %d km/h\n", (int)state.speedKmh);
        }
        else
        {
          appLog("Overspeed Warning OFF: %d km/h\n", (int)state.speedKmh);
        }
        previousWarning = warningActive;
      }
      PutLatest(stateQueueHandle, &state);
      ReportHealth(APP_HEALTH_WARNING_BIT);
    }
  }
  /* USER CODE END StartWarningTask */
}

/* USER CODE BEGIN Header_StartHealthTask */
/**
* @brief Function implementing the healthTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartHealthTask */
void StartHealthTask(void *argument)
{
  /* USER CODE BEGIN StartHealthTask */
  const uint32_t waitTicks = (APP_HEALTH_WAIT_MS * osKernelGetTickFreq() + 999U) / 1000U;
  UNUSED(argument);

  for(;;)
  {
    uint32_t flags = osEventFlagsWait(healthEventHandle, APP_HEALTH_REQUIRED_FLAGS, osFlagsWaitAll, waitTicks);

    if ((flags & osFlagsError) == 0U && (flags & APP_HEALTH_REQUIRED_FLAGS) == APP_HEALTH_REQUIRED_FLAGS)
    {
      if (HAL_IWDG_Refresh(&hiwdg) != HAL_OK)
      {
        Error_Handler();
      }
    }
    else
    {
      uint32_t seen = osEventFlagsGet(healthEventHandle);

      if ((seen & osFlagsError) != 0U)
      {
        seen = 0U;
      }

      uint32_t missing = APP_HEALTH_REQUIRED_FLAGS & ~seen;

      osEventFlagsClear(healthEventHandle, APP_HEALTH_REQUIRED_FLAGS);
      appLog("[health] missing flags = 0x%02lx\n", (unsigned long)missing);
    }
  }
  /* USER CODE END StartHealthTask */
}

/* TurnCancelTimerCallback function */
void TurnCancelTimerCallback(void *argument)
{
  /* USER CODE BEGIN TurnCancelTimerCallback */
  UNUSED(argument);
  (void)App_PostCommand(APP_CMD_TURN_CANCEL);
  /* USER CODE END TurnCancelTimerCallback */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM6 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM6) {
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
  __disable_irq();
  for (;;)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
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
     tex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
