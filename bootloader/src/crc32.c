/*
 * crc32.c — CRC-32 with Lookup Table
 *
 * Polynomial: 0xEDB88320 (reflected form of 0x04C11DB7).
 * Table is 256 × 4 = 1KB in RAM — trades memory for speed.
 */

#include "crc32.h"

static uint32_t crc_table[256];

/* Pre-compute the CRC result for every possible byte value (0x00–0xFF) */
void crc32_init(void) {
    uint32_t polynomial = 0xEDB88320;

    for (uint32_t i = 0; i < 256; i++) {
        uint32_t crc = i;
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1) ? ((crc >> 1) ^ polynomial) : (crc >> 1);
        }
        crc_table[i] = crc;
    }
}

/* Compute CRC-32 over a byte buffer */
uint32_t crc32_calculate(const uint8_t *data, uint32_t length) {
    uint32_t crc = 0xFFFFFFFF;

    for (uint32_t i = 0; i < length; i++) {
        uint8_t idx = (crc ^ data[i]) & 0xFF;
        crc = (crc >> 8) ^ crc_table[idx];
    }

    return crc ^ 0xFFFFFFFF;    /* final inversion (standard convention) */
}

/* Same algorithm but reads directly from a flash address */
uint32_t crc32_calculate_flash(uint32_t start_address, uint32_t length) {
    uint32_t crc = 0xFFFFFFFF;

    for (uint32_t i = 0; i < length; i++) {
        uint8_t byte = *(volatile uint8_t*)(start_address + i);
        uint8_t idx = (crc ^ byte) & 0xFF;
        crc = (crc >> 8) ^ crc_table[idx];
    }

    return crc ^ 0xFFFFFFFF;
}
