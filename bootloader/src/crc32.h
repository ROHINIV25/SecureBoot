/*
 * crc32.h — Software CRC-32 Engine
 *
 * Standard CRC-32 (polynomial 0xEDB88320, same as Ethernet/ZIP/PNG).
 * Uses a 256-entry lookup table generated at runtime to save flash space.
 */

#ifndef CRC32_H
#define CRC32_H

#include <stdint.h>

void     crc32_init(void);          /* Build the lookup table (call once) */
uint32_t crc32_calculate(const uint8_t *data, uint32_t length);
uint32_t crc32_calculate_flash(uint32_t start_address, uint32_t length);

#endif /* CRC32_H */
