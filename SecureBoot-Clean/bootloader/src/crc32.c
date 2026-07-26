/*
 * crc32.c — Software CRC-32 Implementation
 *
 * Pre-computes 256-entry lookup table using polynomial 0xEDB88320 (Ethernet/ZIP standard).
 */

#include "crc32.h"

static uint32_t crc_table[256];

void crc32_init(void) {
    uint32_t polynomial = 0xEDB88320;

    for (uint32_t i = 0; i < 256; i++) {
        uint32_t crc = i;

        for (int bit = 0; bit < 8; bit++) {
            if (crc & 1) {
                crc = (crc >> 1) ^ polynomial;
            } else {
                crc = crc >> 1;
            }
        }

        crc_table[i] = crc;
    }
}

uint32_t crc32_calculate(const uint8_t *data, uint32_t length) {
    uint32_t crc = 0xFFFFFFFF;

    for (uint32_t i = 0; i < length; i++) {
        uint8_t table_index = (crc ^ data[i]) & 0xFF;
        crc = (crc >> 8) ^ crc_table[table_index];
    }

    return crc ^ 0xFFFFFFFF;
}

uint32_t crc32_calculate_flash(uint32_t start_address, uint32_t length) {
    uint32_t crc = 0xFFFFFFFF;

    for (uint32_t i = 0; i < length; i++) {
        uint8_t byte = *(volatile uint8_t*)(start_address + i);
        uint8_t table_index = (crc ^ byte) & 0xFF;
        crc = (crc >> 8) ^ crc_table[table_index];
    }

    return crc ^ 0xFFFFFFFF;
}
