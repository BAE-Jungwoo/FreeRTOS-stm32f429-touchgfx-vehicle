/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
typedef struct
{
  int32_t ambientRaw;
  int32_t potRaw;
  int32_t speedKmh;
  int32_t rpmPercent;
} SensorData;

typedef struct
{
  char text[64];
} LogMsg;

typedef enum
{
    APP_HEADLIGHT_AUTO = 0,
    APP_HEADLIGHT_ON,
    APP_HEADLIGHT_OFF
} AppHeadlightMode;

typedef enum
{
    APP_TURN_NONE = 0,
    APP_TURN_LEFT,
    APP_TURN_RIGHT,
    APP_TURN_HAZARD
} AppTurnSignal;

typedef enum
{
    APP_CMD_HEADLIGHT_CYCLE = 0,
    APP_CMD_TURN_LEFT,
    APP_CMD_TURN_RIGHT,
    APP_CMD_HAZARD_TOGGLE,
    APP_CMD_TURN_CANCEL
} AppCommand;

// ControlTask가 계산하고 TouchGFX가 표시하는 차량 상태
typedef struct
{
    int32_t ambientRaw;
    int32_t potRaw;
    int32_t speedKmh;
    int32_t rpmPercent;
    uint8_t headlightMode;
    uint8_t headlightOn;
    uint8_t turnSignal;
    uint8_t blinkOn;
    uint8_t overspeedWarning;
} AppState;

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

// GUI 명령을 ControlTask에 전달
// 큐가 차면 0을 반환
uint8_t App_PostCommand(AppCommand command);

// 최신 차량 상태를 논블로킹으로 읽음
// 새 상태가 없으면 0을 반환
uint8_t App_ReadState(AppState* state);

// GUI 보류 버퍼가 가득 차 명령을 버렸을 때 로그를 남김
void App_ReportDroppedCommand(AppCommand command);

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define VSYNC_FREQ_Pin GPIO_PIN_2
#define VSYNC_FREQ_GPIO_Port GPIOE
#define RENDER_TIME_Pin GPIO_PIN_3
#define RENDER_TIME_GPIO_Port GPIOE
#define FRAME_RATE_Pin GPIO_PIN_4
#define FRAME_RATE_GPIO_Port GPIOE
#define MCU_ACTIVE_Pin GPIO_PIN_5
#define MCU_ACTIVE_GPIO_Port GPIOE
#define HeadLight_Pin GPIO_PIN_2
#define HeadLight_GPIO_Port GPIOG
#define TurnLeft_Pin GPIO_PIN_3
#define TurnLeft_GPIO_Port GPIOG
#define TurnRight_Pin GPIO_PIN_9
#define TurnRight_GPIO_Port GPIOG
#define LD3_Pin GPIO_PIN_13
#define LD3_GPIO_Port GPIOG
#define LD4_Pin GPIO_PIN_14
#define LD4_GPIO_Port GPIOG

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
