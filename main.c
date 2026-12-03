#include "stm32l476xx.h"

#define TEMP_ADC ADC1

void uart_init() {
	RCC->APB1ENR1 |= RCC_APB1ENR1_USART2EN;
	RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
	GPIOA->MODER &= ~0b11110000;
	GPIOA->MODER |=  0b10100000;
	GPIOA->AFR[0] &= ~0x0000FF00;
	GPIOA->AFR[0] |=  0x00007700;

	for (int i = 0; i < 1e3; i++);

	// Set to 9600 baud assuming 4 MHz (417 ~ 4 MHz / 9600)
	USART2->BRR = (4 * 417) & 0xFFFF;
	USART2->CR1 &= ~USART_CR1_OVER8;
	USART2->CR1 &= ~USART_CR1_PCE;

	// Enable transmitter and receiver
	USART2->CR1 |=  USART_CR1_TE;
	USART2->CR1 |=  USART_CR1_RE;

	// 8 bit data
	USART2->CR1 &= ~USART_CR1_M1;
	USART2->CR1 &= ~USART_CR1_M0;
	// 1 stop bit
	USART2->CR2 &= ~USART_CR2_STOP;

	// Enable interrupts
	NVIC_EnableIRQ(USART2_IRQn);
	USART2->CR1 |= USART_CR1_RXNEIE;
	USART2->CR1 &= ~USART_CR1_TXEIE;

	// Enable
	USART2->CR1 |=  USART_CR1_UE;
}

void uart_send(char *arr) {
	for (int i = 0; arr[i] != 0; i++) {
		// Wait until not busy
		while ((USART2->ISR & USART_ISR_TC) == 0);
		USART2->TDR = arr[i];
	}
}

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

int *TS_CAL1_ADDR = (int*) 0x1FFF75A8;
int *TS_CAL2_ADDR = (int*) 0x1FFF75CA;
void temperature_convert(int measured, char *temperature) {
	double with_ref_rescale = measured * 1.1;
	int TS_CAL1 = *TS_CAL1_ADDR & 0xFFFF;
	int TS_CAL2 = *TS_CAL2_ADDR & 0xFFFF;
	double scale_factor = (110.0 - 30.0) / ((double) (TS_CAL2 - TS_CAL1));
	double with_convert_celsius = scale_factor * (with_ref_rescale - TS_CAL1) + 30;
	double with_convert = with_convert_celsius * 1.8 + 32;

	int tenths_precision = (double) (with_convert * 10);
	int hundreds_place = (tenths_precision / 1000);
	temperature[0] = hundreds_place == 0 ? ' ' : '0' + hundreds_place;
	temperature[1] = '0' + ((tenths_precision / 100) % 10);
	temperature[2] = '0' + ((tenths_precision / 10) % 10);
	temperature[3] = '.';
	temperature[4] = '0' + (tenths_precision % 10);
	temperature[5] = '\r';
	temperature[6] = '\n';
	temperature[7] = 0;
}

void init() {
	uart_init();
	adc_init();
}

void USART2_IRQHandler(void) {
	char received = USART2->RDR;
	if (!(received == 't' || received == 'T')) return;

	// Wait until ADC is ready for conversion
	while ((TEMP_ADC->ISR & ADC_ISR_ADRDY) == 0);
	TEMP_ADC->CR |= ADC_CR_ADSTART;

	// Wait until End-of-Sequence flag is raised
	while ((TEMP_ADC->ISR & ADC_ISR_EOC) == 0);
	char formatted_precision[8];
	int measured = TEMP_ADC->DR;
	temperature_convert(measured, formatted_precision);
	uart_send(formatted_precision);
}

int main(void) {
	RCC->CCIPR &= ~RCC_CCIPR_USART2SEL;
	RCC->CCIPR |=  RCC_CCIPR_USART2SEL_0;
	init();
	for (int i = 0; i < 5e3; i++);
	uart_send("ready\r\n");
	while (1) {
		if (USART2->ISR & USART_ISR_RXNE) {
			// Don't know why removing this if-statement breaks everything
		}
	}
}