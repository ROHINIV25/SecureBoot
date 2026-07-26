/*
 * uart.c — USART1 Bare-Metal Implementation for STM32F103
 *
 * Configures USART1 peripheral registers (PA9 TX, PA10 RX) at 115200 baud.
 */

#include "uart.h"

#define RCC_BASE        0x40021000
#define RCC_APB2ENR     (*(volatile uint32_t*)(RCC_BASE + 0x18))

#define GPIOA_BASE      0x40010800
#define GPIOA_CRH       (*(volatile uint32_t*)(GPIOA_BASE + 0x04))

#define USART1_BASE     0x40013800
#define USART1_SR       (*(volatile uint32_t*)(USART1_BASE + 0x00))
#define USART1_DR       (*(volatile uint32_t*)(USART1_BASE + 0x04))
#define USART1_BRR      (*(volatile uint32_t*)(USART1_BASE + 0x08))
#define USART1_CR1      (*(volatile uint32_t*)(USART1_BASE + 0x0C))

#define USART_SR_TXE    (1 << 7)
#define USART_SR_RXNE   (1 << 5)

#define USART_CR1_UE    (1 << 13)
#define USART_CR1_TE    (1 << 3)
#define USART_CR1_RE    (1 << 2)

void uart_init(void) {
    RCC_APB2ENR |= (1 << 14) | (1 << 2);

    GPIOA_CRH &= ~(0xF << 4);
    GPIOA_CRH |=  (0xB << 4);

    GPIOA_CRH &= ~(0xF << 8);
    GPIOA_CRH |=  (0x4 << 8);

    USART1_BRR = 0x0457;

    USART1_CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

void uart_putchar(char c) {
    while (!(USART1_SR & USART_SR_TXE)) {
    }
    USART1_DR = (uint8_t)c;
}

void uart_print(const char *str) {
    while (*str) {
        uart_putchar(*str++);
    }
}

void uart_print_hex(uint32_t val) {
    const char hex_chars[] = "0123456789ABCDEF";

    uart_putchar('0');
    uart_putchar('x');

    for (int i = 7; i >= 0; i--) {
        uint8_t nibble = (val >> (i * 4)) & 0xF;
        uart_putchar(hex_chars[nibble]);
    }
}

uint8_t uart_getchar(void) {
    while (!(USART1_SR & USART_SR_RXNE)) {
    }
    return (uint8_t)USART1_DR;
}

int uart_rx_available(void) {
    return (USART1_SR & USART_SR_RXNE) ? 1 : 0;
}
