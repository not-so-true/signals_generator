/**
 * @file ui.c
 * @brief Obsługa UI oraz maszyny stanów menu.
 * @authors Kacper Konopacki, Kamil Tokarski
 * * @details Moduł zarządza wyświetlaczem LCD 16x2, interpretuje sygnały z enkodera
 * i przycisków oraz kontroluje przepływ między stanami:
 * - **STATE_SIGNAL_SELECT**: Wybór rodzaju przebiegu.
 * - **STATE_PARAM_EDIT**: Edycja parametrów (amplituda, częstotliwość, wypełnienie), przełączanie wyjścia
 * oraz umożliwienie zapisu.
 * - **STATE_SAVE_MENU**: Zarządzanie slotami pamięci EEPROM.
 * - **STATE_OVERWRITE_SAVE**: Potwierdzenie nadpisania istniejącego zapisu.
 */

#include "ui.h"
#include "i2c-lcd.h"
#include "button_handler.h"
#include <stdio.h>
#include <string.h>
#include "EEPROM.h"
#include "signals.h"

extern I2C_HandleTypeDef hi2c1;
extern UART_HandleTypeDef huart2;

extern Button_t btn_up, btn_dwn, btn_lft, btn_rht, btn_mid, btn_rst, btn_en;
extern UserInterface_t ui;

extern Signal signal;

const char* SIGNAL_NAMES[] = {"SINUS", "RAMP", "SQUARE", "ARBITRARY", "SAVE 1", "SAVE 2", "SAVE 3"};
const char* SIGNAL_NAMES_SHORT[] = {"SINUS", "RAMP", "SQU", "ARB", "SAVE1", "SAVE2", "SAVE3"};
char PARAMETERS[6][17];

uint32_t msg_timeout = 0;
const char* current_msg1 = NULL;
const char* current_msg2 = NULL;

uint8_t output_select = 0;
uint8_t save_select = 0;
uint8_t overwrite_confirmation_select = 0;

typedef struct {
	uint8_t is_written;
    uint8_t signal_type;
    uint32_t frequency;
    uint8_t amp_digits[3];
    uint8_t duty;
} SaveSlot_t;

SaveSlot_t saveslots[3];

#define SIGNAL_COUNT (sizeof(SIGNAL_NAMES) / sizeof(SIGNAL_NAMES[0]))
#define PARAMETERS_COUNT (sizeof(PARAMETERS) / sizeof(PARAMETERS[0]))

//uart
uint16_t arbitral_buffer[ARB_SAMPLES]; // tu trafią dane z PC

void UI_Init(void) {
	lcd_init();
    ui.current_state = STATE_PARAM_EDIT;
    ui.selected_signal = 0;
    ui.selected_parameter = 0;
    ui.scroll_offset = 0;
    ui.last_activity = HAL_GetTick();
    ui.digit_idx = 1;
    UI_UpdateDisplay();
    HAL_UART_Receive_IT(&huart2, (uint8_t*)arbitral_buffer, ARB_SAMPLES * 2);
}

void UI_Process(int32_t enc_diff) {
	//wyswietlanie tymczasowej wiadomosci
	if (msg_timeout != 0 && HAL_GetTick() >= msg_timeout) {
	        msg_timeout = 0;
	        current_msg1 = NULL;
	        current_msg2 = NULL;
	        UI_UpdateDisplay();
	    }

	// ignorowanie funkcji w trakcie wyswietlania tymczasowej wiadomosci
	if (msg_timeout != 0) return;

    switch (ui.current_state) {
		case STATE_SIGNAL_SELECT:
			// poruszanie gora/dol
			int8_t move = 0;
			if (btn_up.short_press_flag || enc_diff < 0) move = -1;
			if (btn_dwn.short_press_flag || enc_diff > 0) move = 1;

			if (move != 0) {
				int16_t new_selection = ui.selected_signal + move;

				// LOGIKA ZAWIJANIA
				if (new_selection < 0) {
					// zawijanie z początku na koniec
					ui.selected_signal = SIGNAL_COUNT - 1;
					ui.scroll_offset = SIGNAL_COUNT - 2;
				}
				else if (new_selection >= SIGNAL_COUNT) {
					// zawijanie z końca na początek
					ui.selected_signal = 0;
					ui.scroll_offset = 0;
				}
				else {
					// wybór
					ui.selected_signal = new_selection;

					// przewijanie
					if (ui.selected_signal >= ui.scroll_offset + 2) {
						ui.scroll_offset++;
					}
					if (ui.selected_signal < ui.scroll_offset) {
						ui.scroll_offset--;
					}
				}

				UI_UpdateDisplay();
				btn_up.short_press_flag = btn_dwn.short_press_flag = 0;
			}

			if (btn_mid.short_press_flag || btn_en.short_press_flag) {
				btn_mid.short_press_flag = 0;
				btn_en.short_press_flag = 0;
				if (ui.selected_signal >= 4) {
					uint8_t slot = ui.selected_signal - 4;
					if (saveslots[slot].is_written) {
						UI_LoadSlotToCurrent(slot);
						UI_TemporaryDisplay("LOADED", SIGNAL_NAMES[ui.selected_signal]);
					} else {
						UI_TemporaryDisplay("SLOT EMPTY", "SET PARAMS FIRST");
						return;
					}
				}
				ui.current_state = STATE_PARAM_EDIT;
				ui.scroll_offset = 0;	//wyzerowanie pozycji kursora
				ui.selected_parameter = 0;
				if (ui.selected_signal == 2) {
					signal.amplitude = 3300;
					ui.amp_digits[0] = 3;
					ui.amp_digits[1] = 3;
					ui.amp_digits[2] = 0;
				} else {
					signal.amplitude = 1000;
					ui.amp_digits[0] = 1;
					ui.amp_digits[1] = 0;
					ui.amp_digits[2] = 0;
				}

				//przekazanie wybranego sygnalu
				if (ui.selected_signal < 4) signal.type = ui.selected_signal;
				else signal.type = saveslots[ui.selected_signal-4].signal_type; //nie wiem czy tu nie bedzie trzeba zrobic nowej zmiennej
																				//zeby sie wyswietlalo save1 a nie np sin
				UI_UpdateDisplay();

				if(ui.selected_signal == 2) UI_TemporaryDisplay("CONNECT TO", "PA0");
				else UI_TemporaryDisplay("CONNECT TO", "D14");
			}
			break;

        case STATE_PARAM_EDIT:
			if (ui.sub_state == SUB_NAVIGATE) {
				// poruszanie gora/dol
				int8_t move = 0;
				if (btn_up.short_press_flag || enc_diff < 0) move = -1;
				if (btn_dwn.short_press_flag || enc_diff > 0) move = 1;

				if (move != 0) {
					// wybór
					int16_t new_selection = ui.selected_parameter + move;
					if (new_selection >= 0 && new_selection < PARAMETERS_COUNT) {
						ui.selected_parameter = new_selection;
						// przewijanie ekranu
						if (ui.selected_parameter >= ui.scroll_offset + 2) {
							ui.scroll_offset++;
						}
						if (ui.selected_parameter < ui.scroll_offset) {
							ui.scroll_offset--;
						}
						UI_UpdateDisplay();
					}
					btn_up.short_press_flag = btn_dwn.short_press_flag = 0;
				}

				if (btn_mid.short_press_flag || btn_en.short_press_flag) {
					btn_mid.short_press_flag = 0;
					btn_en.short_press_flag = 0;
					ui.sub_state = SUB_EDIT;
					ui.digit_idx = 1;
					output_select = ui.output;
					UI_UpdateDisplay();

				}
			}
			else if (ui.sub_state == SUB_EDIT) {
				if ((ui.selected_signal == 4 || ui.selected_signal == 5 || ui.selected_signal == 6)&& (ui.selected_parameter != 0 && ui.selected_parameter != 4)) {
					UI_TemporaryDisplay("CHANGE SIGNAL","FIRST");
					ui.sub_state = SUB_NAVIGATE;
					ui.scroll_offset = 0;	//wyzerowanie pozycji kursora
					ui.selected_parameter = 0;
					UI_UpdateDisplay();
				} else {
					switch (ui.selected_parameter) {
						case 0: //powrót do wyboru sygnału
							ui.current_state = STATE_SIGNAL_SELECT;
							ui.sub_state = SUB_NAVIGATE;
							ui.scroll_offset = ui.selected_signal ;	//wyzerowanie pozycji kursora
							ui.selected_parameter = 0;
							ui.output = 0;
							StopGenerator();
							UI_UpdateDisplay();
							break;

						case 1: //amplituda
							if (ui.selected_signal != 2 && ui.selected_signal != 3) {
								//wybór cyfry
								if (btn_lft.short_press_flag) { if(ui.digit_idx > 0) ui.digit_idx--; btn_lft.short_press_flag = 0; UI_UpdateDisplay(); }
								if (btn_rht.short_press_flag) { if(ui.digit_idx < 2) ui.digit_idx++; btn_rht.short_press_flag = 0; UI_UpdateDisplay(); }
								//aktualizacja liczby
								if (enc_diff != 0) {
									int8_t val;
									val = ui.amp_digits[ui.digit_idx] + enc_diff;
									if (val > 9) val = 0;
									if (val < 0) val = 9;
									ui.amp_digits[ui.digit_idx] = val;
									signal.amplitude = 1000*ui.amp_digits[0] + 100*ui.amp_digits[1] + 10*ui.amp_digits[2];
									if (signal.amplitude > 1200*DAC_ku) {
										signal.amplitude = 1200*DAC_ku;
										ui.amp_digits[0] = 6;
										ui.amp_digits[1] = 0;
										ui.amp_digits[2] = 0;
									}
									UI_UpdateDisplay();
								}
							} else {
								ui.sub_state = SUB_NAVIGATE;
								UI_UpdateDisplay();
							}
							break;

						case 2: // freq
							if (ui.selected_signal != 3) {
								if (btn_lft.short_press_flag) {
									if(ui.digit_idx > 1 ) ui.digit_idx--;
									btn_lft.short_press_flag = 0;
									UI_UpdateDisplay();
								}
								if (btn_rht.short_press_flag) {
									if(ui.digit_idx < 3) ui.digit_idx++;
									btn_rht.short_press_flag = 0;
									UI_UpdateDisplay();
								}

								if (enc_diff != 0) {
									int8_t val;
									val = ui.freq_digits[ui.digit_idx] + enc_diff;
									if (val > 9) val = 0;
									if (val < 0) val = 9;
									ui.freq_digits[ui.digit_idx] = val;

									signal.frequency = 1000*ui.freq_digits[1] + 100*ui.freq_digits[2] + 10*ui.freq_digits[3] + ui.freq_digits[4];


									UI_UpdateDisplay();
								}
							} else {
								ui.sub_state = SUB_NAVIGATE;
								UI_UpdateDisplay();
							}
						    break;

						case 3: //duty
							if (ui.selected_signal == 1 || ui.selected_signal == 2) {
								if (enc_diff != 0) {
									int16_t new_duty = signal.duty + (enc_diff * 5); // skok o 5%
									if (new_duty > 100) new_duty = 100;
									if (new_duty < 0) new_duty = 0;
									signal.duty = (uint16_t)new_duty;
									UI_UpdateDisplay();
								}
							} else {
								ui.sub_state = SUB_NAVIGATE;
								UI_UpdateDisplay();
							}
							break;

						case 4: //output
								output_select ^= 1;
								ui.output = output_select;

								if(ui.output == 1)
									StartGenerator();
								else
									StopGenerator();

								btn_lft.short_press_flag = btn_rht.short_press_flag = 0;
								ui.sub_state = SUB_NAVIGATE;
								UI_UpdateDisplay();
								break;

						case 5: //save
							ui.current_state = STATE_SAVE_MENU;
							save_select = 1; // domyślny slot 1
							ui.sub_state = SUB_NAVIGATE;
							ui.scroll_offset = ui.selected_signal ;	//wyzerowanie pozycji kursora
							ui.selected_parameter = 0;
							UI_UpdateDisplay();
							break;

						default:
							break;
					}
				}
				if (btn_mid.short_press_flag || btn_en.short_press_flag) {
					btn_mid.short_press_flag = 0;
					btn_en.short_press_flag = 0;
					btn_up.short_press_flag = 0;
					btn_dwn.short_press_flag = 0;
					ui.output = output_select;
					ui.sub_state = SUB_NAVIGATE;
					if(ui.output == 1) {
						StopGenerator();
						StartGenerator();
					}
					UI_UpdateDisplay();
				}

			}

        case STATE_SAVE_MENU:
        	 if (btn_up.short_press_flag || btn_dwn.short_press_flag) {
				save_select ^= 2; // przełącz góra/dół (bit 1)
				btn_up.short_press_flag = btn_dwn.short_press_flag = 0;
				UI_UpdateDisplay();
			}
			if (btn_lft.short_press_flag || btn_rht.short_press_flag) {
				save_select ^= 1; // przełącz lewo/prawo (bit 0)
				btn_lft.short_press_flag = btn_rht.short_press_flag = 0;
				UI_UpdateDisplay();
			}

			// przycisk zatwierdzenia, do dodania akceptowanie enkoderem
			if (btn_mid.short_press_flag || btn_en.short_press_flag) {
				btn_mid.short_press_flag = 0;
				btn_en.short_press_flag = 0;
				if (save_select == 0) {
					ui.current_state = STATE_PARAM_EDIT;
					ui.scroll_offset = 0;	//wyzerowanie pozycji kursora
					ui.selected_parameter = 0;; // powrót
				} else if (saveslots[save_select-1].is_written == 0){
					UI_SaveToEEPROM(save_select-1);
					ui.current_state = STATE_PARAM_EDIT;
					ui.selected_signal = 3 + save_select;
					UI_TemporaryDisplay("SAVING...", " ");
				} else if (saveslots[save_select-1].is_written == 1){
					ui.current_state = STATE_OVERWRITE_SAVE;
					UI_UpdateDisplay();
					return;
				}
				ui.current_state = STATE_PARAM_EDIT;
				ui.scroll_offset = 0;	//wyzerowanie pozycji kursora
				ui.selected_parameter = 0;
				UI_UpdateDisplay();
			}
        	break;

        case STATE_OVERWRITE_SAVE:
        	if (btn_lft.short_press_flag || btn_rht.short_press_flag || enc_diff != 0) {
				overwrite_confirmation_select ^= 1;
				btn_lft.short_press_flag = btn_rht.short_press_flag = 0;
				UI_UpdateDisplay();
        	}

        	if (btn_mid.short_press_flag || btn_en.short_press_flag) {
					btn_mid.short_press_flag = 0;
					btn_en.short_press_flag = 0;
				if (overwrite_confirmation_select == 0) {
					UI_SaveToEEPROM(save_select-1);
					ui.current_state = STATE_PARAM_EDIT;
					ui.selected_signal = 3 + save_select;
					UI_TemporaryDisplay("SAVING...", " ");
				}
				ui.current_state = STATE_PARAM_EDIT;
				ui.scroll_offset = 0;	//wyzerowanie pozycji kursora
				ui.selected_parameter = 0;
				UI_UpdateDisplay();
        	}
        	break;

        case STATE_SLEEP:
        	break;
			}




}


void UI_UpdateDisplay(void) {
	if(ui.sub_state != SUB_EDIT) lcd_clear();
    lcd_send_cmd(0x0C);
    //temp message
    if (HAL_GetTick() < msg_timeout && current_msg1 != NULL) {
		lcd_put_cur(0, 0);
		lcd_send_string((char*)current_msg1);
		lcd_put_cur(1, 0);
		lcd_send_string((char*)current_msg2);
		return;
	}
    switch (ui.current_state) {
		case STATE_SIGNAL_SELECT:
			for (uint8_t i = 0; i < 2; i++) {
				uint8_t item_index = ui.scroll_offset + i;
				if (item_index < SIGNAL_COUNT) {
					lcd_put_cur(i, 0);
					lcd_send_string(item_index == ui.selected_signal ? ">" : " ");
					lcd_send_string(SIGNAL_NAMES[item_index]);
				}
			}
			break;

		case STATE_PARAM_EDIT:
			snprintf(PARAMETERS[0], 17, "SIG:   %s", SIGNAL_NAMES_SHORT[ui.selected_signal]);
			if(ui.selected_signal != 3) {
				snprintf(PARAMETERS[1], 17, "AMP:   %d.%d%d  V", ui.amp_digits[0], ui.amp_digits[1], ui.amp_digits[2]);
				snprintf(PARAMETERS[2], 17, "FREQ: %5lu Hz", signal.frequency);
			} else {
				snprintf(PARAMETERS[1], 17, "AMP:      -  V");
				snprintf(PARAMETERS[2], 17, "FREQ:     - Hz");
			}
			if(ui.selected_signal == 1 || ui.selected_signal == 2) {
				snprintf(PARAMETERS[3], 17, "DUTY:     %d% % ", signal.duty);
			} else {
				snprintf(PARAMETERS[3], 17, "DUTY:     -");
			}

			uint8_t out_to_show = (ui.sub_state == SUB_EDIT && ui.selected_parameter == 4) ? output_select : ui.output;
			snprintf(PARAMETERS[4], 17, "OUT:      %s", out_to_show ? "ON " : "OFF");

			for (uint8_t i = 0; i < 2; i++) {
				uint8_t item_index = ui.scroll_offset + i;
				if (item_index < PARAMETERS_COUNT) {
					lcd_put_cur(i, 0);
					lcd_send_string((ui.sub_state == SUB_NAVIGATE && item_index == ui.selected_parameter) ? ">" : " ");
					lcd_send_string(PARAMETERS[item_index]);
				}
			}
			snprintf(PARAMETERS[5], 17, "SAVE...");

			// obsługa kursora dla edycji amplitudy, częstotliwości
			if (ui.sub_state == SUB_EDIT) {
				uint8_t cursor_row = (ui.selected_parameter >= ui.scroll_offset) ? (ui.selected_parameter - ui.scroll_offset) : 255;

				if (cursor_row < 2) {
					uint8_t cursor_col = 0;

					if (ui.selected_parameter == 1) { // AMP: X.XX V
						cursor_col = (ui.digit_idx == 0) ? 8 : (ui.digit_idx + 9);
					}
					else if (ui.selected_parameter == 2) { // FREQ: XXXXX Hz
						cursor_col = 7 + ui.digit_idx;
					}

					if (cursor_col > 0) {
						lcd_put_cur(cursor_row, cursor_col);
						lcd_send_cmd(0x0E);
						return;
					}
				}
			}
			lcd_send_cmd(0x0C);
			break;
		case STATE_SAVE_MENU:
			lcd_clear();
			// gorny wiersz
			lcd_put_cur(0, 1);
			if (save_select == 0) lcd_send_string("[");
			lcd_send_data(0x7F); // strzalka w lewo
			if (save_select == 0) lcd_send_string("]");

			lcd_put_cur(0, 9);
			lcd_send_string(save_select == 1 ? ">SAVE 1"  : " SAVE 1");

			// dolny wiersz
			lcd_put_cur(1, 0);
			lcd_send_string(save_select == 2 ? ">SAVE 2" : " SAVE 2");
			lcd_put_cur(1, 9);
			lcd_send_string(save_select == 3 ? ">SAVE 3" : " SAVE 3");
			break;
		case STATE_OVERWRITE_SAVE:
			lcd_clear();
			lcd_put_cur(0, 0);
			lcd_send_string("OVERWRITE?");
			lcd_put_cur(1, 0);
			// dolny wiersz
			lcd_put_cur(1, 0);
			lcd_send_string(overwrite_confirmation_select == 0 ? ">YES" : " YES");
			lcd_put_cur(1, 9);
			lcd_send_string(overwrite_confirmation_select == 1 ? ">NO" : " NO");
			break;
		case STATE_SLEEP:
			break;
    }
}



void UI_SaveToEEPROM(uint8_t slot) {
    saveslots[slot].is_written = 1;
	saveslots[slot].signal_type = ui.selected_signal;
	saveslots[slot].frequency = signal.frequency;
	memcpy(saveslots[slot].amp_digits, ui.amp_digits, 3);
	saveslots[slot].duty = signal.duty;

	EEPROM_Write(slot, 0, (uint8_t*)&saveslots[slot], sizeof(SaveSlot_t));
}

void UI_LoadAllSaves(void) {
    for (uint8_t i = 0; i < 3; i++) {
        EEPROM_Read(i, 0, (uint8_t*)&saveslots[i], sizeof(SaveSlot_t));

        if (saveslots[i].is_written != 1) {
            saveslots[i].is_written = 0;
        }
    }
}

void UI_LoadSlotToCurrent(uint8_t slot) {
    if (saveslots[slot].is_written) {
        signal.frequency = saveslots[slot].frequency;
        signal.duty = saveslots[slot].duty;
        memcpy(ui.amp_digits, saveslots[slot].amp_digits, 3);

		signal.amplitude = 1000*ui.amp_digits[0] + 100*ui.amp_digits[1] + 10*ui.amp_digits[2];


        uint32_t temp_freq = signal.frequency;
        ui.freq_digits[4] = temp_freq % 10;
        ui.freq_digits[3] = (temp_freq / 10) % 10;
        ui.freq_digits[2] = (temp_freq / 100) % 10;
        ui.freq_digits[1] = (temp_freq / 1000) % 10;
        ui.freq_digits[0] = 0;
    }
}

void UI_TemporaryDisplay(const char* message1, const char* message2) {
    current_msg1 = message1;
    current_msg2 = message2;
    msg_timeout = HAL_GetTick() + 1500;
    UI_UpdateDisplay();
}

void UART_Handler(void) {
	if (ui.uart_data_ready) {
			//ile stron zajmuje bufor
			uint16_t start_page = 50;
			uint16_t num_pages = (ARB_SAMPLES * 2 / PAGE_SIZE) + 1;

			//czyszczenie przed zapisem
			for (uint16_t i = 0; i < num_pages; i++) {
				EEPROM_PageErase(start_page + i);
			}

			EEPROM_Write(50, 0, (uint16_t*)arbitral_buffer, ARB_SAMPLES * 2);

			uint16_t verify_buffer[ARB_SAMPLES];

			memset(verify_buffer, 0, sizeof(verify_buffer));
			EEPROM_Read(50, 0, (uint16_t*)verify_buffer, ARB_SAMPLES * 2);

			UI_TemporaryDisplay("EEPROM WRITTEN","SUCCESFULLY");

			ui.uart_data_ready = 0;
			HAL_UART_Receive_IT(&huart2, (uint8_t*)arbitral_buffer, ARB_SAMPLES * 2);
		  }
}

void UART_Log(char* msg) {
    HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100);
    HAL_UART_Transmit(&huart2, (uint8_t*)"\r\n", 2, 10); // Nowa linia
}

/**
 * @brief Tester łączności i system monitorowania stanu sprzętu.
 * @param is_first_init 1: Pełna inicjalizacja z komunikatami, 0: Ciche sprawdzenie w tle.
 * @return int 0 jeśli OK, 1 jeśli wystąpił błąd krytyczny.
 */
int UI_ConnectivityTester(uint8_t is_first_init) {
    // lcd
    if (HAL_I2C_IsDeviceReady(&hi2c1, 0x4E, 1, 10) != HAL_OK) {
        UART_Log("ERROR: LCD connection failed");
        return 1; // kod błędu LCD
    }

    // eeprom
    if (HAL_I2C_IsDeviceReady(&hi2c1, 0xA0, 1, 10) != HAL_OK) {
        UART_Log("ERROR: EEPROM connection failed");
        return 2; // kod błędu EEPROM
    }

    return 0;
}
