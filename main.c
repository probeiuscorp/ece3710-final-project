#include "stm32l476xx.h"

#define TEMP_ADC ADC1

void ADC_Calibration(void){
	ADC1->CR &= ~ADC_CR_ADEN;

	while((ADC1->ISR & ADC_ISR_ADRDY) == ADC_ISR_ADRDY);

	ADC1->CR &= ~ADC_CR_ADCALDIF;

	ADC1->CR |= ADC_CR_ADCAL;

	while((ADC1->CR & ADC_CR_ADCAL) == ADC_CR_ADCAL);
}

void adc_init() {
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

	// Single convert mode, right-aligned, 12 bit resolution
	TEMP_ADC->CFGR &= ~ADC_CFGR_CONT;
	TEMP_ADC->CFGR &= ~ADC_CFGR_ALIGN;
	TEMP_ADC->CFGR &= ~ADC_CFGR_RES;

	TEMP_ADC->CFGR &= ~ADC_CFGR_EXTEN;
	ADC123_COMMON->CCR |= ADC_CCR_TSEN;
	ADC123_COMMON->CCR &= ~ADC_CCR_CKMODE;
	ADC123_COMMON->CCR |= ADC_CCR_CKMODE_0;

	TEMP_ADC->SMPR2 |= 0b111 << 21; // page 599
	TEMP_ADC->SQR1 |= 0b0000; // Set sequence length to 1
	TEMP_ADC->SQR1 |= 17 << 6; // Set sequence #1 to be ch17

	ADC_Calibration();

	TEMP_ADC->ISR |= ADC_ISR_ADRDY;
	TEMP_ADC->CR |= ADC_CR_ADEN;
	while ((TEMP_ADC->ISR & ADC_ISR_ADRDY) == 0);
}

void init() {
	adc_init();
}

int main(void) {
	init();
	while (1) {
		if (USART2->ISR & USART_ISR_RXNE) {
			// Don't know why removing this if-statement breaks everything
		}
	}
}