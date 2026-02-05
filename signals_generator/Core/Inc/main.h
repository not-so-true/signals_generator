/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l0xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define MCO_Pin GPIO_PIN_0
#define MCO_GPIO_Port GPIOH
#define USART_TX_Pin GPIO_PIN_2
#define USART_TX_GPIO_Port GPIOA
#define USART_RX_Pin GPIO_PIN_3
#define USART_RX_GPIO_Port GPIOA
#define MID_Pin GPIO_PIN_10
#define MID_GPIO_Port GPIOB
#define MID_EXTI_IRQn EXTI4_15_IRQn
#define DWN_Pin GPIO_PIN_7
#define DWN_GPIO_Port GPIOC
#define DWN_EXTI_IRQn EXTI4_15_IRQn
#define RHT_Pin GPIO_PIN_8
#define RHT_GPIO_Port GPIOA
#define RHT_EXTI_IRQn EXTI4_15_IRQn
#define LFT_Pin GPIO_PIN_9
#define LFT_GPIO_Port GPIOA
#define LFT_EXTI_IRQn EXTI4_15_IRQn
#define TMS_Pin GPIO_PIN_13
#define TMS_GPIO_Port GPIOA
#define TCK_Pin GPIO_PIN_14
#define TCK_GPIO_Port GPIOA
#define EN_SW_Pin GPIO_PIN_4
#define EN_SW_GPIO_Port GPIOB
#define EN_SW_EXTI_IRQn EXTI4_15_IRQn
#define UP_Pin GPIO_PIN_6
#define UP_GPIO_Port GPIOB
#define UP_EXTI_IRQn EXTI4_15_IRQn

/* USER CODE BEGIN Private defines */
/**
 * @struct SystemState_t
 * @brief Główna struktura zarządzająca diagnostyką i czasem systemowym.
 */
typedef struct {
    uint32_t last_health_check;    /** czas ostatniego sprawdzenia I2C [ms] */
    uint32_t health_check_interval; /** interwał diagnostyki (60000ms) */
    uint8_t is_initialized;        /** flaga potwierdzająca poprawne uruchomienie */
    HAL_StatusTypeDef last_i2c_status; /** status ostatniej operacji na magistrali */
} SystemState_t;

/**
 * @brief Globalna instancja stanu systemu.
 */
extern SystemState_t sys;

void Generator_Init(void);
void Handle_Menu(void);

void Handle_Diagnostics(void);
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
