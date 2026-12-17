#include "uart.h"
#include "motor-control.h"
#include "stm32l476xx.h"

void uart_init() {
	NVIC_EnableIRQ(USART2_IRQn);
	
	RCC->APB1ENR1 |= RCC_APB1ENR1_USART2EN;
	RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
	GPIOA->MODER &= ~0b11110000;
	GPIOA->MODER |=  0b10100000;
	GPIOA->AFR[0] &= ~0x0000FF00;
	GPIOA->AFR[0] |=  0x00007700;

	for (int i = 0; i < 1e3; i++);

	// 16 MHz / 9600 baud
	USART2->BRR = 1667 & 0xFFFF;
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

void uart_send_string(char *arr) {	
	for (int i = 0; arr[i] != 0; i++) {
		// Wait until not busy
		while ((USART2->ISR & USART_ISR_TC) == 0);
		USART2->TDR = arr[i];
	}
}

char hex_to_ch(int n) {
	return n >= 10 ? ('A' - 10) + n : '0' + n;
}
void write_12bit_hex(int n, char *to) {
	to[0] = hex_to_ch((n >> 8) & 0xF);
	to[1] = hex_to_ch((n >> 4) & 0xF);
	to[2] = hex_to_ch((n >> 0) & 0xF);
}

char update_message[14] = "FFF FFF FFF\r\n";
void uart_send_sequence(int a, int b, int c) {
	write_12bit_hex(a, update_message + 0);
	write_12bit_hex(b, update_message + 4);
	write_12bit_hex(c, update_message + 8);
	uart_send_string(update_message);
}

void uart_handle_interrupt() {
	motor_turn_to(60);
}
