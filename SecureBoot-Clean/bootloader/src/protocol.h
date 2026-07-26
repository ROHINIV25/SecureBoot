/*
 * protocol.h — Firmware Update Packet Protocol Header
 *
 * Packet Format:
 *   [0xAA] [SEQ (1B)] [LEN (2B LE)] [DATA (LEN B)] [CRC32 (4B LE)]
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

#define PKT_START_BYTE      0xAA
#define PKT_MAX_PAYLOAD     256
#define PKT_HEADER_SEQ      0xFF

#define RESP_ACK            0x06
#define RESP_NACK           0x15
#define RESP_DONE           0x04
#define RESP_ERR            0x1A

typedef struct {
    uint32_t fw_size;
    uint32_t fw_version;
    uint32_t fw_crc32;
} FirmwareHeader;

void protocol_receive_firmware(void);

#endif /* PROTOCOL_H */
