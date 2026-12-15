#include <stdlib.h>
#include <math.h>
#include "stm32l476xx.h"
#include "motor-control.h"

#define TEMP_ADC ADC1

void switch_to_hsi() {
	RCC->CR |= RCC_CR_HSION;
	while (!(RCC->CR & RCC_CR_HSIRDY));
	RCC->CFGR &= ~0b11;
	RCC->CFGR |=  0b01;
}

void tim1_init() {

}

unsigned int i_datapt = 0;
int data_points[20000];

void ADC_Calibration(void){
	ADC1->CR &= ~ADC_CR_ADEN;

	while((ADC1->ISR & ADC_ISR_ADRDY) == ADC_ISR_ADRDY);

	ADC1->CR &= ~ADC_CR_ADCALDIF;

	ADC1->CR |= ADC_CR_ADCAL;

	while((ADC1->CR & ADC_CR_ADCAL) == ADC_CR_ADCAL);
}

void adc_init() {
	RCC->APB1ENR1 |= RCC_APB1ENR1_USART2EN;
	RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
	// Connect GPIOA pins 0,1,2 to ADC
	GPIOA->ASCR |= 0b10011;
	
	RCC->CFGR &= ~RCC_CFGR_SW;
	RCC->CFGR |=  RCC_CFGR_SW_HSI;
	RCC->CR |= RCC_CR_HSION;
	while (!(RCC->CR & RCC_CR_HSIRDY));

	RCC->AHB2ENR |= RCC_AHB2ENR_ADCEN;
	TEMP_ADC->CR &= ~ADC_CR_DEEPPWD;

	TEMP_ADC->CR |= ADC_CR_ADVREGEN;
	// Wait for voltage regulator to be ready, just guessing here
	int wait_time = 20 * 400;
	while (wait_time != 0) {
		wait_time--;
	};

	// Continuous conversion mode, right-aligned, 12 bit resolution
	TEMP_ADC->CFGR |= ADC_CFGR_CONT;
	TEMP_ADC->CFGR &= ~ADC_CFGR_ALIGN;
	TEMP_ADC->CFGR &= ~ADC_CFGR_RES;

	TEMP_ADC->CFGR &= ~ADC_CFGR_EXTEN;
	ADC123_COMMON->CCR |= ADC_CCR_TSEN;
	ADC123_COMMON->CCR &= ~ADC_CCR_CKMODE;
	ADC123_COMMON->CCR |= ADC_CCR_CKMODE_0;

	int sample_time = 0b100;
	TEMP_ADC->SMPR1 |= sample_time << 15; // page 599
	TEMP_ADC->SMPR1 |= sample_time << 18; // page 599
	TEMP_ADC->SMPR1 |= sample_time << 27; // page 599
	TEMP_ADC->SQR1 |= 0b0010; // Set sequence length to 3
	TEMP_ADC->SQR1 |= 5 << 6; // -> sampleA
	TEMP_ADC->SQR1 |= 6 << 12; // -> sampleB
	TEMP_ADC->SQR1 |= 9 << 18; // -> sampleC

	ADC_Calibration();
	
	NVIC_EnableIRQ(18); // IRQ # for ADC, cf page 397
	TEMP_ADC->IER |= ADC_IER_EOCIE;
	TEMP_ADC->ISR |= ADC_ISR_ADRDY;
	TEMP_ADC->CFGR |= ADC_CFGR_AUTDLY;
	// ADC123_COMMON->CCR |= 0b1011 << 18;
	TEMP_ADC->CR |= ADC_CR_ADEN;
	while ((TEMP_ADC->ISR & ADC_ISR_ADRDY) == 0);
}

// time_gap_1: tB - tA
// time_gap_2: tC - tA
void event_detected(int time_gap_1, int time_gap_2) {
	int x = time_gap_1 + time_gap_2;
	int y = sqrt(3) * (time_gap_2 - time_gap_1);
	double bearing = atan2(y, x) * 180 / (3.14159265);
	time_gap_1++;
	motor_turn_to(bearing, NULL);
}

void handle_end_of_sequence();

volatile int n_conversions = 0;
volatile int n_sequences = 0;
volatile int i_conversion = 0;
volatile int conversions[3] = {0, 0, 0};
void handle_end_of_conversion() {
	n_conversions++;
	TEMP_ADC->ISR |= ADC_ISR_EOC;
	conversions[i_conversion] = TEMP_ADC->DR;
	i_conversion++;
	
	if (i_conversion == 3) {
		i_conversion = 0;
		handle_end_of_sequence();
	}
}

int threshold = 0xD30;
/**
 * Set to '-1' when event has not begun,
 * Set to '0' when event has begun,
 * Reset to '-1' once the event expires or when event is complete
 */
volatile int ticks_since_event_began = -1;
volatile int a_time_offset = -1;
volatile int b_time_offset = -1;
volatile int c_time_offset = -1;

void clear_event() {
	ticks_since_event_began = -1;
	a_time_offset = -1;
	b_time_offset = -1;
	c_time_offset = -1;
}

int sampleA;
int sampleB;
int sampleC;
void handle_end_of_sequence() {
	sampleA = conversions[0];
	sampleB = conversions[1];
	sampleC = conversions[2];
	// if (i_datapt < sizeof(data_points)) {
	// 	data_points[i_datapt++] = sampleA;
	// }

	int is_peakingA = sampleA >= threshold;
	int is_peakingB = sampleB >= threshold;
	int is_peakingC = sampleC >= threshold;
	
	if (ticks_since_event_began >= 200) {
		clear_event();
	} else if (ticks_since_event_began == -1) {
		if (is_peakingA || is_peakingB || is_peakingC) {
			ticks_since_event_began = 0;
		}
	}
	
	if (ticks_since_event_began >= 0) {
		if (is_peakingA && (a_time_offset == -1)) {
			a_time_offset = ticks_since_event_began;
		}
		if (is_peakingB && (b_time_offset == -1)) {
			b_time_offset = ticks_since_event_began;
		}
		if (is_peakingC && (c_time_offset == -1)) {
			c_time_offset = ticks_since_event_began;
		}
		if (a_time_offset >= 0 && b_time_offset >= 0 && c_time_offset >= 0) {
			int time_gap_1 = b_time_offset - a_time_offset;
			int time_gap_2 = c_time_offset - a_time_offset;
			clear_event();
			event_detected(time_gap_1, time_gap_2);
		} else {
			ticks_since_event_began++;
		}
	}
}

void ADC1_2_IRQHandler() {
	handle_end_of_conversion();
}
void SysTick_Handler() {
	motor_handle_systick();
}

void init() {
	switch_to_hsi();
	adc_init();
	motor_init();
}

int main(void) {
	init();
	TEMP_ADC->CR |= ADC_CR_ADSTART;
	
	while (1);
}