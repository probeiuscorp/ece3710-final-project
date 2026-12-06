#include <math.h>
#include "stm32l476xx.h"

#define TEMP_ADC ADC1

void tim1_init() {

}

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
	// Connect GPIOA to ADC
	GPIOA->ASCR |= 1;
	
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
	
	// Already connected? PA0 -> ADC12_IN5, PA1 -> ADC12_IN6, PA4 -> ADC12_IN9
	// Connect ADC123_INP1 to ???
	// Connect ADC123_INN1 to ???
	// Connect ADC123_INP2 to ???  
	// Connect ADC123_INN2 to ???
	// Connect ADC123_INP3 to ??? 
	// Connect ADC123_INN3 to ???

	TEMP_ADC->SMPR1 |= 0b100<< 15; // page 599
	// TEMP_ADC->SQR1 |= 0b0010; // Set sequence length to 1
	TEMP_ADC->SQR1 |= 0b0010; // Set sequence length to 1
	TEMP_ADC->SQR1 |= 5 << 6; // Set sequence #1 to be IN_5
	TEMP_ADC->SQR1 |= 5 << 12; // Set sequence #1 to be IN_5
	TEMP_ADC->SQR1 |= 5 << 18; // Set sequence #1 to be IN_5
	// TEMP_ADC->SQR1 |= 6 << 12; // Set sequence #2 to be IN_6
	// TEMP_ADC->SQR1 |= 9 << 18; // Set sequence #3 to be IN_9

	ADC_Calibration();
	
	NVIC_EnableIRQ(18); // IRQ # for ADC, cf page 397
	TEMP_ADC->IER |= ADC_IER_EOCIE;
	TEMP_ADC->IER |= ADC_IER_EOSIE;
	TEMP_ADC->ISR |= ADC_ISR_ADRDY;
	TEMP_ADC->CR |= ADC_CR_ADEN;
	while ((TEMP_ADC->ISR & ADC_ISR_ADRDY) == 0);
}

volatile int i_conversion = 0;
volatile int conversions[3] = {0, 0, 0};
void handle_end_of_conversion() {
	conversions[i_conversion] = TEMP_ADC->DR;
	i_conversion = (i_conversion + 1) % 3;
	TEMP_ADC->ISR |= ADC_ISR_EOC;
}

int threshold = 100;
volatile int has_event_begun = 0;
volatile int b_time_offset = 0;
volatile int c_time_offset = 0;

volatile int greatest_sample = 0;
volatile int greatest_sample_time = 0;
volatile int current_time = 0;
volatile int sub_time = 0;

// big sample: 0x290
// baseline: 0x280 += 5
void handle_end_of_sequence() {
	int sample = TEMP_ADC->DR;
	int reference = greatest_sample;
	reference++;
	reference--;
	
	if (sample >= greatest_sample) {
		greatest_sample = sample;
		greatest_sample_time = current_time;
	}
	
	sub_time++;
	if (sub_time >= 10000) {
		sub_time = 0;
		current_time++;
	}
	TEMP_ADC->ISR |= ADC_ISR_EOS;
	
	/*
	int is_peakingA = conversions[0] >= threshold;
	int is_peakingB = conversions[1] >= threshold;
	int is_peakingC = conversions[2] >= threshold;
	
	if (!has_event_begun) {
		if (is_peakingA || is_peakingB || is_peakingC) {
			has_event_begun = 1;
		}
	}
	
	TEMP_ADC->ISR |= ADC_ISR_EOS;
	*/
}

void ADC1_2_IRQHandler() {
	if (TEMP_ADC->ISR & ADC_ISR_EOS) {
		handle_end_of_sequence();
	} else {
		handle_end_of_conversion();
	}
}

void init() {
	adc_init();
}

int main(void) {
	init();
	TEMP_ADC->CR |= ADC_CR_ADSTART;
	while (1) {
		int greatest = greatest_sample;
		int time = greatest_sample_time;
	}
}