/*
 * crc32.h — Software CRC-32 Engine Header
 */

#ifndef CRC32_H
#define CRC32_H

#include <stdint.h>

void crc32_init(void);
uint32_t crc32_calculate(const uint8_t *data, uint32_t length);
uint32_t crc32_calculate_flash(uint32_t start_address, uint32_t length);

#endif /* CRC32_H */
