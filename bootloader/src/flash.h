/*
 * flash.h — STM32F103 Internal Flash Driver
 *
 * Provides unlock/lock, page erase (1KB granularity), and
 * halfword (16-bit) programming — the smallest unit the hardware supports.
 */

#ifndef FLASH_H
#define FLASH_H

#include <stdint.h>

#define FLASH_OK        0
#define FLASH_ERROR     1
#define FLASH_TIMEOUT   2

int  flash_unlock(void);                /* Remove write protection (key sequence) */
void flash_lock(void);                  /* Re-enable write protection */
int  flash_erase_page(uint32_t page_address);   /* Erase one 1KB page */
int  flash_write_halfword(uint32_t address, uint16_t data);
int  flash_write_buffer(uint32_t address, const uint8_t *data, uint32_t length);
int  flash_erase_app_region(void);      /* Erase all 47 pages in app region */

#endif /* FLASH_H */
