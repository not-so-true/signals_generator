/** ****************************************************************************
 * @file 			signals.c
 *
 * @authors 		Kacper Konopacki, Kamil Tokarski
 ******************************************************************************
 *
 * @brief			Implementacja funkcji obliczających próbki potrzebne do
 * generowania podstawowych sygnałów o zmiennych parametrach.
 *
 * @add. info		Z włączonym buforem wyjściowym z przetwornika DAC w Nucleo
 * L073RZ możemy uzyskać napięcia z przedziału [0.2 , VDDA - 0.2].
 *
 * Implementuje autorski tryb hybrydowy generowania sygnałów:
 * - Poniżej 500 Hz: Stała liczba próbek (100), zmienna częstotliwość taktowania TIM6.
 * - Powyżej 500 Hz: Stała częstotliwość taktowania, zmienna liczba próbek (decyzja o rozdzielczości).
 ******************************************************************************/


#include "signals.h"
#include "EEPROM.h"
#include <math.h>

extern DAC_HandleTypeDef hdac;
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim6;

Signal signal = {0};

void PrepareSignal() {
	// ustawienie domyślnej częstotliwości próbkowania
	__HAL_TIM_SET_AUTORELOAD(&htim6, TIM6_ARR);

	// zerowanie tablicy próbek
	for(int n = 0; n < SAMPLES; n++)
		signal.buffor[n] = 0;

	switch(signal.type) {
	case SINUS:
		calcSinus(signal.amplitude, signal.frequency);
		break;
	case TRIANGLE:
		calcTriangle(signal.amplitude, signal.frequency, signal.duty);
		break;
	case SQUARE:
		setPulse(signal.frequency, signal.duty);
		HAL_TIM_PWM_Start(&htim2,TIM_CHANNEL_1);
		break;
	case ARBITRAL:
		setArbitrary();
		break;
	case SAVE1:
		break;
	case SAVE2:
		break;
	case SAVE3:
		break;
	default:
		break;
	}
}

void StartGenerator() {
	PrepareSignal();

	HAL_DAC_Start_DMA(&hdac, DAC_CHANNEL_2, signal.buffor, signal.buffSize, DAC_ALIGN_12B_R);
	HAL_TIM_Base_Start(&htim6);
}

void StopGenerator() {
	HAL_TIM_Base_Stop(&htim2);
	HAL_TIM_Base_Stop(&htim6);
	HAL_DAC_Stop_DMA(&hdac, DAC_CHANNEL_2);
}

/* amp - amplituda w mV, freq - częstotiwość w Hz, duty - wypełnienie 0 - 100 %
 *
 * zmierzone zakres napięć generowanych przez DACa to ok. 100...2900 mV amplituda
 * na wyjściu może wynosić zatem max 1400 mV, jeśli środek sygnału przyjmiemy na
 * 1500 mV, żeby syngał nie był obcinany (drop out)
 *
 * funkcje calcSinus() i calcTriangle() są realizowane w trybie hybrydowym: do
 * HYBRID_FREQ = 500 Hz zmienia się częstotliwość próbkowania a stała jest liczba
 * próbek, natomiast powyżej jest dokładnie odwrotnie
 *
 * funkcja setPulse() realizuje sygnał prostokątny na innym pinie niż standardowe
 * wyjście generatora w celu uzyskania lepszej jakości sygnału (szybsze zbocza i
 * brak zniekształceń w PWM)
 *
 * w każdym miejscu poniżej dodanie +0.5f to trik na zaokrąglanie zamiast obcinania
 */
void calcSinus(uint16_t amp, uint16_t freq) {
	float sinus_val;

	// skalowanie amplitudy do zakresu napiec DACa
	uint16_t A = (uint16_t) amp / DAC_ku;

	if(A > DAC_MAX_AMP) A = DAC_MAX_AMP;
	if(freq > MAX_FREQ) freq = MAX_FREQ;
	if(freq < MIN_FREQ) freq = MIN_FREQ;

	uint16_t temp_N = (uint32_t) (((float) DAC_MAX_FREQ) / ((float) freq) + 0.5f);
	uint16_t N = (temp_N < SAMPLES) ? temp_N : SAMPLES;

	// obliczanie próbek
	for(int n = 0; n < N; n++) {
		sinus_val = sin(2.0f*M_PI* ((float) n) / ((float) N) );

		signal.buffor[n] = (uint16_t) ( ( A * sinus_val + DAC_OFFSET ) * DAC_RES / (DAC_MAX_VOLT) + 0.5f);

		if (signal.buffor[n] > DAC_RES) signal.buffor[n] = DAC_RES;
	}

	signal.buffSize = N;

	// zmiana częstotliwości próbkowania w przypadku przekroczenia max liczby próbek
	if(freq < HYBRID_FREQ) {
		uint16_t arr_val = (uint16_t) ( ((float) TIM_FREQ) / ((float) freq * SAMPLES) + 0.5f );
		__HAL_TIM_SET_AUTORELOAD(&htim6, arr_val);
	}
}

void calcTriangle(uint16_t amp, uint16_t freq, uint8_t duty) {
	float triangle_val;

	// skalowanie amplitudy do zakresu napiec DACa
	uint16_t A = (uint16_t) amp / DAC_ku;

	if(A > DAC_MAX_AMP) A = DAC_MAX_AMP;
	if(freq > MAX_FREQ) freq = MAX_FREQ;
	if(freq < MIN_FREQ) freq = MIN_FREQ;

	uint16_t temp_N = (uint32_t) (((float) DAC_MAX_FREQ) / ((float) freq) + 0.5f);
	uint16_t N = (temp_N < SAMPLES) ? temp_N : SAMPLES;

	// punkt "zwrotny" wynikajacy z parametru duty
	uint16_t pivot = (uint16_t) (N * duty / 100.0f + 0.5f);

	// obliczanie próbek
	for(int n = 0; n < N; n++) {
		if(n < pivot)
			triangle_val = -1.0f + (2.0f * n / pivot);
		else
			triangle_val = 1.0f - (2.0f * (n - pivot) / (N - pivot));

		signal.buffor[n] = (uint16_t) ( ( A * triangle_val + DAC_OFFSET ) * DAC_RES / (DAC_MAX_VOLT) + 0.5f);

		if (signal.buffor[n] > DAC_RES) signal.buffor[n] = DAC_RES;
	}

	signal.buffSize = N;

	// zmiana częstotliwości próbkowania w przypadku przekroczenia max liczby próbek
	if(freq < HYBRID_FREQ) {
		uint16_t arr_val = (uint16_t) ( ((float) TIM_FREQ) / ((float) freq * SAMPLES) + 0.5f );
		__HAL_TIM_SET_AUTORELOAD(&htim6, arr_val);
	}
}

void setPulse(uint16_t freq, uint8_t duty) {

	if(freq > MAX_FREQ) freq = MAX_FREQ;
	if(freq < MIN_FREQ) freq = MIN_FREQ;

	if(freq > HYBRID_FREQ) {
		uint16_t arr_val = (uint16_t) ( ((float) TIM_FREQ) / freq + 0.5f );
		__HAL_TIM_SET_AUTORELOAD(&htim2, arr_val);

		uint16_t comp_val = (uint16_t) ( (duty * arr_val) / 100.0f + 0.5f );
		__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, comp_val);

		uint16_t presc_val = 1;
		__HAL_TIM_SET_PRESCALER(&htim2, presc_val);
	} else {
		uint16_t arr_val = 100;
		__HAL_TIM_SET_AUTORELOAD(&htim2, 100);

		uint16_t comp_val = (uint16_t) ( (duty * arr_val) / 100.0f + 0.5f );
		__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, comp_val);

		uint16_t presc_val = (uint16_t) ( ((float) TIM_FREQ) / (freq * arr_val) + 0.5f  );
		__HAL_TIM_SET_PRESCALER(&htim2, presc_val);
	}
}

void setArbitrary() {
	uint16_t temp_buff[ARB_SAMPLES] = {0};

	EEPROM_Read(EEPROM_ARB_PAGE, 0, temp_buff, sizeof(temp_buff));

	/* zakładamy, że odebrane próbki są w mV i mają tylko dodatnie wartości, tzn.
	 * są przesunięte o składową stałą do góry: -1400...1400 V -> 100...2900 mV */

	for (int n = 0; n < ARB_SAMPLES; n++) {
		uint32_t temp_val = (uint32_t) (temp_buff[n] * (float) DAC_RES / DAC_MAX_VOLT + 0.5f);

		if (temp_val > DAC_RES) temp_val = DAC_RES;

		signal.buffor[n] = (uint16_t) temp_val;
	}

	// wolniejsza częstotliwość próbkowania dla sygnałów arbitralnych
	__HAL_TIM_SET_AUTORELOAD(&htim6, TIM6_ARR * 2);

    signal.buffSize = ARB_SAMPLES;
}
