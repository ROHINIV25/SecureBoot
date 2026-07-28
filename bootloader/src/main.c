/*
 * main.c — SecureBoot Bootloader Entry Point
 *
 * On every power-up: init hardware → check update button (PA0) →
 * validate app (SP + magic + CRC) → jump or enter update mode.
 *
 * LED (PC13, active-low):
 *   3 quick blinks = bootloader alive
 *   1 slow blink   = jumping to valid app
 */

#include <stdint.h>
#include "uart.h"
#include "flash.h"
#include "crc32.h"
#include "protocol.h"

/* ---- Hardware Registers ---- */

#define RCC_BASE        0x40021000
#define RCC_APB2ENR     (*(volatile uint32_t*)(RCC_BASE + 0x18))

#define GPIOA_BASE      0x40010800
#define GPIOA_CRL       (*(volatile uint32_t*)(GPIOA_BASE + 0x00))
#define GPIOA_IDR       (*(volatile uint32_t*)(GPIOA_BASE + 0x08))

#define GPIOC_BASE      0x40011000
#define GPIOC_CRH       (*(volatile uint32_t*)(GPIOC_BASE + 0x04))
#define GPIOC_ODR       (*(volatile uint32_t*)(GPIOC_BASE + 0x0C))
#define GPIOC_BSRR      (*(volatile uint32_t*)(GPIOC_BASE + 0x10))

/* ---- Linker Script Symbols ---- */

extern uint32_t _app_start;        /* 0x08004000 — app flash region */
extern uint32_t _metadata_start;   /* 0x0800FC00 — metadata block */

/* ---- App Metadata (stored at end of flash) ---- */

typedef struct __attribute__((packed)) {
    uint32_t app_size;
    uint32_t crc32;
    uint32_t version;
    uint32_t magic;         /* must be APP_MAGIC for valid metadata */
} AppMetadata;

#define APP_MAGIC   0xBEEFCAFE

/* ---- Helpers ---- */

static void delay(volatile uint32_t count) {
    while (count--) {}
}

static void led_on(void) {
    GPIOC_BSRR = (1 << (13 + 16));     /* PC13 LOW = LED ON (active-low) */
}

static void led_off(void) {
    GPIOC_BSRR = (1 << 13);            /* PC13 HIGH = LED OFF */
}

static void led_blink(uint32_t delay_ms_approx, int count) {
    for (int i = 0; i < count; i++) {
        led_on();
        delay(delay_ms_approx * 800);
        led_off();
        delay(delay_ms_approx * 800);
    }
}

/* Configure PA0 (input pull-up, update button) and PC13 (output, LED) */
static void gpio_init(void) {
    RCC_APB2ENR |= (1 << 2) | (1 << 4);    /* Enable clocks: GPIOA + GPIOC */

    GPIOA_CRL &= ~(0xF << 0);              /* PA0: input pull-up */
    GPIOA_CRL |=  (0x8 << 0);

    GPIOC_CRH &= ~(0xF << 20);             /* PC13: output push-pull, 2MHz */
    GPIOC_CRH |=  (0x2 << 20);

    led_off();
}

/* ---- App Validation ---- */

/* Verify that a real, uncorrupted application exists in flash */
static int check_app_valid(void) {
    uint32_t app_sp = *(volatile uint32_t*)((uint32_t)&_app_start);

    uart_print("[BOOT] Checking app validity...\r\n");

    /* Check 1: SP must point into SRAM (0x20000000 – 0x20005000) */
    if (app_sp < 0x20000000 || app_sp > 0x20005000) {
        uart_print("[BOOT] FAIL: SP invalid\r\n");
        return 0;
    }

    /* Check 2: Metadata magic number must be present */
    AppMetadata* meta = (AppMetadata*)((uint32_t)&_metadata_start);
    if (meta->magic != APP_MAGIC) {
        uart_print("[BOOT] FAIL: Magic mismatch\r\n");
        return 0;
    }

    /* Check 3: CRC-32 of flash must match stored value */
    uint32_t computed_crc = crc32_calculate_flash(
        (uint32_t)&_app_start, meta->app_size
    );
    if (computed_crc != meta->crc32) {
        uart_print("[BOOT] FAIL: CRC mismatch\r\n");
        return 0;
    }

    uart_print("[BOOT] App VALID (CRC OK)\r\n");
    return 1;
}

/* Returns 1 if update button (PA0) is held LOW */
static int check_update_button(void) {
    return !(GPIOA_IDR & (1 << 0));
}

/* ---- Jump to Application ---- */

#define SCB_VTOR    (*(volatile uint32_t*)0xE000ED08)

/*
 * Transfer execution to the application at 0x08004000.
 * This is a one-way trip — the bootloader ceases to exist after this.
 */
static void jump_to_app(void) {
    uint32_t app_address = (uint32_t)&_app_start;

    /* Read app's vector table: word 0 = SP, word 1 = Reset_Handler */
    uint32_t app_sp          = *(volatile uint32_t*)(app_address);
    uint32_t app_reset_addr  = *(volatile uint32_t*)(app_address + 4);

    uart_print("[BOOT] Jumping to application...\r\n");

    __asm volatile ("cpsid i");                 /* Disable all interrupts */

    RCC_APB2ENR &= ~((1 << 14) | (1 << 4) | (1 << 2));  /* Reset peripherals */

    SCB_VTOR = app_address;                     /* Relocate vector table */

    __asm volatile ("msr msp, %0" : : "r" (app_sp));     /* Set stack pointer */

    /* Jump — no return */
    void (*app_reset_handler)(void) = (void (*)(void))app_reset_addr;
    app_reset_handler();

    while (1) {}    /* should never reach here */
}

static void enter_update_mode(void) {
    protocol_receive_firmware();
    /* never returns */
}

/* ---- Entry Point ---- */

int main(void) {
    gpio_init();
    uart_init();
    crc32_init();

    uart_print("\r\n=== SecureBoot Bootloader v0.3 ===\r\n");

    led_blink(80, 3);   /* bootloader alive signal */

    if (check_update_button()) {
        uart_print("[BOOT] Update button detected — entering update mode.\r\n");
        enter_update_mode();
    }

    if (check_app_valid()) {
        led_blink(300, 1);
        jump_to_app();
    }

    uart_print("[BOOT] No valid app found — entering update mode.\r\n");
    enter_update_mode();

    while (1) {}
}
