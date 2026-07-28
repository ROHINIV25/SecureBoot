/*
 * flash.c — STM32F103 Internal Flash Driver
 *
 * Flash can only be written 16 bits at a time and must be erased (→ 0xFF)
 * before programming. Erase granularity is 1KB pages.
 */

#include "flash.h"

/* ---- Flash Controller Registers ---- */

#define FLASH_BASE      0x40022000
#define FLASH_KEYR      (*(volatile uint32_t*)(FLASH_BASE + 0x04))
#define FLASH_SR        (*(volatile uint32_t*)(FLASH_BASE + 0x0C))
#define FLASH_CR        (*(volatile uint32_t*)(FLASH_BASE + 0x10))
#define FLASH_AR        (*(volatile uint32_t*)(FLASH_BASE + 0x14))

/* CR bits */
#define FLASH_CR_PG     (1 << 0)    /* Programming mode */
#define FLASH_CR_PER    (1 << 1)    /* Page erase mode */
#define FLASH_CR_STRT   (1 << 6)    /* Start erase operation */
#define FLASH_CR_LOCK   (1 << 7)    /* Flash is locked */

/* SR bits */
#define FLASH_SR_BSY        (1 << 0)    /* Busy — operation in progress */
#define FLASH_SR_PGERR      (1 << 2)    /* Programming error */
#define FLASH_SR_WRPRTERR   (1 << 4)    /* Write protection error */
#define FLASH_SR_EOP        (1 << 5)    /* End of operation */

/* Unlock keys — must be written in this exact order */
#define FLASH_KEY1      0x45670123
#define FLASH_KEY2      0xCDEF89AB

/* App region boundaries (must match bootloader.ld) */
#define APP_START_ADDR  0x08004000
#define APP_END_ADDR    0x0800FC00
#define FLASH_PAGE_SIZE 1024

/* ---- Internal Helpers ---- */

/* Spin until the flash controller finishes (BSY goes low) */
static int wait_for_flash(void) {
    volatile uint32_t timeout = 0x000FFFFF;
    while (FLASH_SR & FLASH_SR_BSY) {
        if (--timeout == 0) return FLASH_TIMEOUT;
    }
    return FLASH_OK;
}

/* Clear sticky error flags (write-1-to-clear) */
static void clear_flash_errors(void) {
    FLASH_SR = FLASH_SR_PGERR | FLASH_SR_WRPRTERR | FLASH_SR_EOP;
}

/* ---- Public API ---- */

int flash_unlock(void) {
    if (FLASH_CR & FLASH_CR_LOCK) {
        FLASH_KEYR = FLASH_KEY1;    /* key sequence must be exact */
        FLASH_KEYR = FLASH_KEY2;
    }
    if (FLASH_CR & FLASH_CR_LOCK) return FLASH_ERROR;

    clear_flash_errors();
    return FLASH_OK;
}

void flash_lock(void) {
    FLASH_CR |= FLASH_CR_LOCK;
}

int flash_erase_page(uint32_t page_address) {
    int status = wait_for_flash();
    if (status != FLASH_OK) return status;

    clear_flash_errors();

    FLASH_CR |= FLASH_CR_PER;       /* select page-erase mode */
    FLASH_AR = page_address;         /* target page */
    FLASH_CR |= FLASH_CR_STRT;      /* go — takes ~20-40ms */

    status = wait_for_flash();
    FLASH_CR &= ~FLASH_CR_PER;      /* exit erase mode */

    if (FLASH_SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) {
        clear_flash_errors();
        return FLASH_ERROR;
    }
    return status;
}

int flash_write_halfword(uint32_t address, uint16_t data) {
    int status = wait_for_flash();
    if (status != FLASH_OK) return status;

    clear_flash_errors();

    FLASH_CR |= FLASH_CR_PG;                       /* enter programming mode */
    *(volatile uint16_t*)address = data;            /* write to flash address */

    status = wait_for_flash();
    FLASH_CR &= ~FLASH_CR_PG;

    if (FLASH_SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) {
        clear_flash_errors();
        return FLASH_ERROR;
    }

    /* Read-back verification */
    if (*(volatile uint16_t*)address != data) return FLASH_ERROR;

    return status;
}

/* Write arbitrary byte buffer, handling halfword alignment internally */
int flash_write_buffer(uint32_t address, const uint8_t *data, uint32_t length) {
    uint32_t i;

    /* Process pairs of bytes as halfwords (little-endian) */
    for (i = 0; i + 1 < length; i += 2) {
        uint16_t halfword = (uint16_t)data[i] | ((uint16_t)data[i + 1] << 8);
        int status = flash_write_halfword(address + i, halfword);
        if (status != FLASH_OK) return status;
    }

    /* Handle odd trailing byte — pad high byte with 0xFF (erased state) */
    if (i < length) {
        uint16_t halfword = (uint16_t)data[i] | 0xFF00;
        int status = flash_write_halfword(address + i, halfword);
        if (status != FLASH_OK) return status;
    }

    return FLASH_OK;
}

/* Erase all 47 pages in the application region (~2 seconds) */
int flash_erase_app_region(void) {
    for (uint32_t addr = APP_START_ADDR; addr < APP_END_ADDR; addr += FLASH_PAGE_SIZE) {
        int status = flash_erase_page(addr);
        if (status != FLASH_OK) return status;
    }
    return FLASH_OK;
}
