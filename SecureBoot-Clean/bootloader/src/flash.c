/*
 * flash.c — STM32F103 Internal Flash Driver Implementation
 */

#include "flash.h"

#define FLASH_BASE      0x40022000
#define FLASH_KEYR      (*(volatile uint32_t*)(FLASH_BASE + 0x04))
#define FLASH_SR        (*(volatile uint32_t*)(FLASH_BASE + 0x0C))
#define FLASH_CR        (*(volatile uint32_t*)(FLASH_BASE + 0x10))
#define FLASH_AR        (*(volatile uint32_t*)(FLASH_BASE + 0x14))

#define FLASH_CR_PG     (1 << 0)
#define FLASH_CR_PER    (1 << 1)
#define FLASH_CR_STRT   (1 << 6)
#define FLASH_CR_LOCK   (1 << 7)

#define FLASH_SR_BSY        (1 << 0)
#define FLASH_SR_PGERR      (1 << 2)
#define FLASH_SR_WRPRTERR   (1 << 4)
#define FLASH_SR_EOP        (1 << 5)

#define FLASH_KEY1      0x45670123
#define FLASH_KEY2      0xCDEF89AB

#define APP_START_ADDR  0x08004000
#define APP_END_ADDR    0x0800FC00
#define FLASH_PAGE_SIZE 1024

static int wait_for_flash(void) {
    volatile uint32_t timeout = 0x000FFFFF;

    while (FLASH_SR & FLASH_SR_BSY) {
        if (--timeout == 0) {
            return FLASH_TIMEOUT;
        }
    }

    return FLASH_OK;
}

static void clear_flash_errors(void) {
    FLASH_SR = FLASH_SR_PGERR | FLASH_SR_WRPRTERR | FLASH_SR_EOP;
}

int flash_unlock(void) {
    if (FLASH_CR & FLASH_CR_LOCK) {
        FLASH_KEYR = FLASH_KEY1;
        FLASH_KEYR = FLASH_KEY2;
    }

    if (FLASH_CR & FLASH_CR_LOCK) {
        return FLASH_ERROR;
    }

    clear_flash_errors();
    return FLASH_OK;
}

void flash_lock(void) {
    FLASH_CR |= FLASH_CR_LOCK;
}

int flash_erase_page(uint32_t page_address) {
    int status;

    status = wait_for_flash();
    if (status != FLASH_OK) return status;

    clear_flash_errors();

    FLASH_CR |= FLASH_CR_PER;
    FLASH_AR = page_address;
    FLASH_CR |= FLASH_CR_STRT;

    status = wait_for_flash();

    FLASH_CR &= ~FLASH_CR_PER;

    if (FLASH_SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) {
        clear_flash_errors();
        return FLASH_ERROR;
    }

    return status;
}

int flash_write_halfword(uint32_t address, uint16_t data) {
    int status;

    status = wait_for_flash();
    if (status != FLASH_OK) return status;

    clear_flash_errors();

    FLASH_CR |= FLASH_CR_PG;
    *(volatile uint16_t*)address = data;

    status = wait_for_flash();

    FLASH_CR &= ~FLASH_CR_PG;

    if (FLASH_SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) {
        clear_flash_errors();
        return FLASH_ERROR;
    }

    if (*(volatile uint16_t*)address != data) {
        return FLASH_ERROR;
    }

    return status;
}

int flash_write_buffer(uint32_t address, const uint8_t *data, uint32_t length) {
    uint32_t i;

    for (i = 0; i + 1 < length; i += 2) {
        uint16_t halfword = (uint16_t)data[i] | ((uint16_t)data[i + 1] << 8);

        int status = flash_write_halfword(address + i, halfword);
        if (status != FLASH_OK) {
            return status;
        }
    }

    if (i < length) {
        uint16_t halfword = (uint16_t)data[i] | 0xFF00;

        int status = flash_write_halfword(address + i, halfword);
        if (status != FLASH_OK) {
            return status;
        }
    }

    return FLASH_OK;
}

int flash_erase_app_region(void) {
    uint32_t page_addr;

    for (page_addr = APP_START_ADDR; page_addr < APP_END_ADDR; page_addr += FLASH_PAGE_SIZE) {
        int status = flash_erase_page(page_addr);
        if (status != FLASH_OK) {
            return status;
        }
    }

    return FLASH_OK;
}
