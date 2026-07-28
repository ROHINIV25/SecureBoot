/*
 * uart.h — USART1 Driver Interface
 *
 * PA9 = TX, PA10 = RX, 115200 baud @ 8MHz HSI.
 * All I/O is blocking — suitable for bootloader use.
 */

#ifndef UART_H
#define UART_H

#include <stdint.h>

void    uart_init(void);                 /* Configure USART1 peripheral */
void    uart_putchar(char c);            /* Send one byte (blocking) */
void    uart_print(const char *str);     /* Send null-terminated string */
void    uart_print_hex(uint32_t val);    /* Print as "0xABCD1234" */
uint8_t uart_getchar(void);             /* Receive one byte (blocking) */
int     uart_rx_available(void);         /* Non-blocking: 1 if data waiting */

#endif /* UART_H */
