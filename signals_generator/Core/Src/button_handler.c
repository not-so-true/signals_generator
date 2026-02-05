/**
 ******************************************************************************
 * @file: 			button_handler.c
 *
 * @authors: 		Kacper Konopacki
 ******************************************************************************
 * @brief Obsługa przycisków interfejsu
 * @details Moduł przetwarza sygnały z przerwań zewnętrznych (EXTI).
 * Wykorzystuje pomiar czasu systemowego (Systick), aby odfiltrować drgania styków
 * oraz rozróżnić krótkie kliknięcie od długiego przytrzymania przycisku.
 ******************************************************************************
 */

#include "button_handler.h"

void Button_OnInterrupt(Button_t* btn) {
    uint32_t current_time = HAL_GetTick();
    GPIO_PinState state = HAL_GPIO_ReadPin(btn->GPIOx, btn->GPIO_Pin);

    if (state == GPIO_PIN_RESET) {
        if ((current_time - btn->last_interrupt_time) > DEBOUNCE_MS) {
            btn->press_start_time = current_time;
        }
    } 
    else {
        if (btn->press_start_time != 0) {
            uint32_t duration = current_time - btn->press_start_time;
            
            if (duration >= DEBOUNCE_MS) {
                if (duration >= LONG_PRESS_MS) {
                    btn->long_press_flag = 1;
                } else {
                    btn->short_press_flag = 1;
                }
            }
        }
        btn->press_start_time = 0;
    }
    btn->last_interrupt_time = current_time;
}
