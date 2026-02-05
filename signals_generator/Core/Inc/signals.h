/**
 ******************************************************************************
 * @file           : signals.h
 * @brief          : Header for signals.c file.
 *
 * @authors: 		Kamil Tokarski
 ******************************************************************************
 *
 * @brief:			Definicja stałych związanych z sygnałami i ustawieniami
 * sprzętu wykorzystywanego do generacji sygnałów.
 *
 * @add. info:		...
 ******************************************************************************
 */

#include "stm32l0xx_hal.h"

/******************************** DAC section *********************************/

#define DAC_ku 5 // [V/V] wzmocnienie stopnia wyjsciowego
#define DAC_RES 4095 // 2^12 - 1 poziomów napięcia
#define DAC_MAX_VOLT 3160 // napiecie odniesienia DACa [mV]
#define DAC_MAX_AMP 1200 // [mV]
#define DAC_OFFSET 1500.0f // [mV]
#define DAC_MAX_FREQ 1000000 // [Hz] 1 MHz probkowania

#define TIM_FREQ 32000000 // [Hz] 32 MHz zegara
#define TIM6_ARR 32

/****************************** Signals section  ******************************/

#define SAMPLES 2000
#define ARB_SAMPLES 100
#define MIN_FREQ 10 // [Hz]
#define HYBRID_FREQ 500 // [Hz]
#define MAX_FREQ 10000 // [Hz]

typedef enum __attribute__((packed)) {
	SINUS,
	TRIANGLE,
	SQUARE,
	ARBITRAL,
	SAVE1,
	SAVE2,
	SAVE3
} SignalType;

typedef struct {
	SignalType type;
	size_t buffSize;
	uint16_t buffor[SAMPLES];
	uint16_t amplitude;
	uint16_t frequency;
	uint8_t duty;
} Signal;

/**************************** Function Prototypes *****************************/

void StartGenerator(void);
void StopGenerator(void);

void CalculateSamples(Signal* signal);
void calcSinus(uint16_t amp, uint16_t freq);
void calcTriangle(uint16_t amp, uint16_t freq, uint8_t duty);
void setPulse(uint16_t freq, uint8_t duty);
void setArbitrary();
