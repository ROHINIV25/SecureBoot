/*
 * uart.h — USART1 Bare-Metal Driver Header for STM32F103
 */

#ifndef UART_H
#define UART_H

#include <stdint.h>

void uart_init(void);
void uart_putchar(char c);
void uart_print(const char *str);
void uart_print_hex(uint32_t val);
uint8_t uart_getchar(void);
int uart_rx_available(void);

#endif /* UART_H */
