/*
 * flash.h — STM32F103 Internal Flash Driver Header
 */

#ifndef FLASH_H
#define FLASH_H

#include <stdint.h>

#define FLASH_OK        0
#define FLASH_ERROR     1
#define FLASH_TIMEOUT   2

int flash_unlock(void);
void flash_lock(void);
int flash_erase_page(uint32_t page_address);
int flash_write_halfword(uint32_t address, uint16_t data);
int flash_write_buffer(uint32_t address, const uint8_t *data, uint32_t length);
int flash_erase_app_region(void);

#endif /* FLASH_H */
