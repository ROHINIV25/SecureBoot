/*
 * main.c — Test Application (LED Blinker)
 *
 * Runs after the bootloader validates and jumps to 0x08004000.
 * Blink pattern: 2 slow blinks, pause, repeat — visually distinct
 * from the bootloader's 3-quick-blink pattern.
 */

#include <stdint.h>

/* ---- Hardware Registers ---- */

#define RCC_BASE        0x40021000
#define RCC_APB2ENR     (*(volatile uint32_t*)(RCC_BASE + 0x18))

#define GPIOC_BASE      0x40011000
#define GPIOC_CRH       (*(volatile uint32_t*)(GPIOC_BASE + 0x04))
#define GPIOC_BSRR      (*(volatile uint32_t*)(GPIOC_BASE + 0x10))

#define GPIOA_BASE      0x40010800
#define GPIOA_CRH       (*(volatile uint32_t*)(GPIOA_BASE + 0x04))

#define USART1_BASE     0x40013800
#define USART1_SR       (*(volatile uint32_t*)(USART1_BASE + 0x00))
#define USART1_DR       (*(volatile uint32_t*)(USART1_BASE + 0x04))
#define USART1_BRR      (*(volatile uint32_t*)(USART1_BASE + 0x08))
#define USART1_CR1      (*(volatile uint32_t*)(USART1_BASE + 0x0C))

/* ---- Helpers ---- */

static void delay(volatile uint32_t count) { while (count--) {} }

static void led_on(void)  { GPIOC_BSRR = (1 << (13 + 16)); }
static void led_off(void) { GPIOC_BSRR = (1 << 13); }

static void uart_putchar(char c) {
    while (!(USART1_SR & (1 << 7))) {}
    USART1_DR = (uint8_t)c;
}

static void uart_print(const char *str) {
    while (*str) uart_putchar(*str++);
}

static void gpio_init(void) {
    RCC_APB2ENR |= (1 << 2) | (1 << 4) | (1 << 14);   /* GPIOA + GPIOC + USART1 */

    GPIOC_CRH &= ~(0xF << 20);     /* PC13: output push-pull */
    GPIOC_CRH |=  (0x2 << 20);

    GPIOA_CRH &= ~(0xF << 4);      /* PA9: AF push-pull (UART TX) */
    GPIOA_CRH |=  (0xB << 4);

    USART1_BRR = 0x0457;            /* 115200 baud @ 8MHz */
    USART1_CR1 = (1 << 13) | (1 << 3);     /* UE + TE */

    led_off();
}

/* ---- Application Entry Point ---- */

int main(void) {
    gpio_init();

    uart_print("\r\n");
    uart_print("***************************************\r\n");
    uart_print("*   APPLICATION IS RUNNING!           *\r\n");
    uart_print("*   Bootloader jump successful!       *\r\n");
    uart_print("*   Version: 1.0.0                    *\r\n");
    uart_print("***************************************\r\n");

    /* Distinctive blink pattern: 2 blinks → long pause → repeat */
    while (1) {
        led_on();  delay(500 * 800);
        led_off(); delay(500 * 800);

        led_on();  delay(500 * 800);
        led_off();

        delay(1500 * 800);     /* 1.5s pause — makes pattern recognizable */
    }
}
