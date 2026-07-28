/*
 * uart.c — USART1 Bare-Metal Driver for STM32F103
 *
 * Configures PA9 (TX) and PA10 (RX) at 115200 baud using the 8MHz HSI clock.
 * All functions are blocking — fine for a bootloader that waits patiently.
 */

#include "uart.h"

/* ---- Register Addresses ---- */

#define RCC_BASE        0x40021000
#define RCC_APB2ENR     (*(volatile uint32_t*)(RCC_BASE + 0x18))

#define GPIOA_BASE      0x40010800
#define GPIOA_CRH       (*(volatile uint32_t*)(GPIOA_BASE + 0x04))

#define USART1_BASE     0x40013800
#define USART1_SR       (*(volatile uint32_t*)(USART1_BASE + 0x00))
#define USART1_DR       (*(volatile uint32_t*)(USART1_BASE + 0x04))
#define USART1_BRR      (*(volatile uint32_t*)(USART1_BASE + 0x08))
#define USART1_CR1      (*(volatile uint32_t*)(USART1_BASE + 0x0C))

#define USART_SR_TXE    (1 << 7)    /* TX data register empty */
#define USART_SR_RXNE   (1 << 5)    /* RX data register not empty */

#define USART_CR1_UE    (1 << 13)   /* USART enable */
#define USART_CR1_TE    (1 << 3)    /* Transmitter enable */
#define USART_CR1_RE    (1 << 2)    /* Receiver enable */

/* ---- Implementation ---- */

void uart_init(void) {
    /* Enable clocks for USART1 and GPIOA */
    RCC_APB2ENR |= (1 << 14) | (1 << 2);

    /* PA9 = Alternate function push-pull (TX), 50MHz */
    GPIOA_CRH &= ~(0xF << 4);
    GPIOA_CRH |=  (0xB << 4);

    /* PA10 = Floating input (RX) */
    GPIOA_CRH &= ~(0xF << 8);
    GPIOA_CRH |=  (0x4 << 8);

    /* Baud rate: 8MHz / 115200 = 69.44 → BRR = 0x0457 (fixed-point) */
    USART1_BRR = 0x0457;

    /* Enable USART with TX + RX */
    USART1_CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

void uart_putchar(char c) {
    while (!(USART1_SR & USART_SR_TXE)) {}     /* wait until TX buffer is free */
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
        uart_putchar(hex_chars[(val >> (i * 4)) & 0xF]);
    }
}

uint8_t uart_getchar(void) {
    while (!(USART1_SR & USART_SR_RXNE)) {}    /* block until a byte arrives */
    return (uint8_t)USART1_DR;
}

int uart_rx_available(void) {
    return (USART1_SR & USART_SR_RXNE) ? 1 : 0;
}
