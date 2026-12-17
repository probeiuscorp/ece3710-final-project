#ifndef UART_H
#define UART_H

void uart_init();
void uart_send_string(char *arr);
void uart_send_sequence(int a, int b, int c);
void uart_handle_interrupt();

#endif
