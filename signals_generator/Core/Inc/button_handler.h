/**
  ******************************************************************************
  * @file           : button_handler.h
  * @brief          : Header for button_handler.c file.

*/

#include "stm32l0xx_hal.h"

/****************************** Buttons Section *******************************/

#define DEBOUNCE_MS 50
#define LONG_PRESS_MS 1000

typedef struct {
    GPIO_TypeDef* GPIOx;
    uint16_t GPIO_Pin;
    volatile uint32_t last_interrupt_time;
    volatile uint32_t press_start_time;
    volatile uint8_t short_press_flag;
    volatile uint8_t long_press_flag;
} Button_t;

/**************************** Function Prototypes *****************************/

void Button_OnInterrupt(Button_t* btn);
