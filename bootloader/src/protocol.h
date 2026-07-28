/*
 * protocol.h — Firmware Update Packet Protocol
 *
 * Packet: [0xAA][SEQ][LEN_LO][LEN_HI][DATA...][CRC32]
 * Header packet (SEQ=0xFF): payload = fw_size + version + whole-file CRC
 * Responses: ACK(0x06) / NACK(0x15) / DONE(0x04) / ERR(0x1A)
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

#define PKT_START_BYTE      0xAA
#define PKT_MAX_PAYLOAD     256
#define PKT_HEADER_SEQ      0xFF    /* special sequence number for header packet */

#define RESP_ACK            0x06
#define RESP_NACK           0x15
#define RESP_DONE           0x04
#define RESP_ERR            0x1A

typedef struct {
    uint32_t fw_size;
    uint32_t fw_version;
    uint32_t fw_crc32;
} FirmwareHeader;

/* Main entry point — runs the full update sequence, never returns */
void protocol_receive_firmware(void);

#endif /* PROTOCOL_H */
