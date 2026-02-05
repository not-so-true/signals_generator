/**
  ******************************************************************************
  * @file           : ui.h
  * @brief          : Header for ui.c file.
  ******************************************************************************
*/

#ifndef UI_H
#define UI_H

#include "main.h"

typedef enum {
    STATE_PARAM_EDIT,
    STATE_SIGNAL_SELECT,
	STATE_SAVE_MENU,
	STATE_OVERWRITE_SAVE,
    STATE_SLEEP
} AppState_t;

typedef enum {
    SUB_NAVIGATE, // wybor powrot, amp, freq
    SUB_EDIT      // edycja cyfry
} ParamSubState_t;

typedef struct {
    AppState_t current_state;
    ParamSubState_t sub_state;
    uint8_t selected_signal;
	uint8_t selected_parameter;   	// do poruszania sie w param edit
    uint32_t last_activity;
	uint8_t amp_digits[3];  // np. [0, 5, 0] dla 0.50 V
	uint8_t freq_digits[5]; // np. [0, 1, 0, 0, 0] dla 01000 Hz
	uint8_t digit_idx;
	uint8_t scroll_offset; // który element jest na górze ekranu

	uint8_t output 		:1;
	volatile uint8_t uart_data_ready	:1;

} UserInterface_t;



// pfp
void UI_Init(void);
void UI_Process(int32_t enc_diff);
void UI_UpdateDisplay(void);
void UI_TemporaryDisplay(const char* message1, const char* message2);
void UI_LoadAllSaves(void);
void UI_LoadSlotToCurrent(uint8_t slot);
void UART_Handler(void);
void UART_Log(char* msg);
int UI_ConnectivityTester(uint8_t is_first_init);
#endif
