/*
 * protocol.c — Firmware Update Protocol Implementation
 *
 * Flow: receive header → erase flash → receive data packets (ACK/NACK each)
 *       → verify whole-file CRC → write metadata → DONE.
 */

#include "protocol.h"
#include "uart.h"
#include "flash.h"
#include "crc32.h"

extern uint32_t _app_start;
extern uint32_t _metadata_start;

typedef struct __attribute__((packed)) {
    uint32_t app_size;
    uint32_t crc32;
    uint32_t version;
    uint32_t magic;
} AppMetadata;

#define APP_MAGIC   0xBEEFCAFE

/* ---- LED helpers (PC13, active-low) ---- */

#define GPIOC_BSRR  (*(volatile uint32_t*)(0x40011000 + 0x10))

static void led_on(void)  { GPIOC_BSRR = (1 << (13 + 16)); }
static void led_off(void) { GPIOC_BSRR = (1 << 13); }

static void delay(volatile uint32_t count) { while (count--) {} }

static void led_blink(uint32_t delay_ms, int count) {
    for (int i = 0; i < count; i++) {
        led_on();  delay(delay_ms * 800);
        led_off(); delay(delay_ms * 800);
    }
}

/* ---- Packet Reception ---- */

/*
 * Scan for 0xAA start byte, then read [SEQ][LEN][DATA][CRC].
 * Returns 1 on success, 0 on timeout or bad length.
 */
static int receive_packet(uint8_t *out_seq, uint8_t *out_data,
                          uint16_t *out_len, uint32_t *out_crc) {
    uint32_t scan_count = 0;
    uint8_t byte;

    /* Scan for start byte — skip any garbage on the line */
    while (1) {
        byte = uart_getchar();
        if (byte == PKT_START_BYTE) break;
        if (++scan_count > 10000) return 0;
    }

    /* Sequence number */
    *out_seq = uart_getchar();

    /* Payload length (2 bytes, little-endian) */
    uint8_t len_low  = uart_getchar();
    uint8_t len_high = uart_getchar();
    *out_len = (uint16_t)len_low | ((uint16_t)len_high << 8);
    if (*out_len > PKT_MAX_PAYLOAD) return 0;

    /* Payload data */
    for (uint16_t i = 0; i < *out_len; i++) {
        out_data[i] = uart_getchar();
    }

    /* CRC-32 (4 bytes, little-endian) */
    uint8_t crc_bytes[4];
    for (int i = 0; i < 4; i++) crc_bytes[i] = uart_getchar();

    *out_crc = (uint32_t)crc_bytes[0]
             | ((uint32_t)crc_bytes[1] << 8)
             | ((uint32_t)crc_bytes[2] << 16)
             | ((uint32_t)crc_bytes[3] << 24);

    return 1;
}

/* Recompute CRC over [SEQ, LEN_LO, LEN_HI, DATA...] and compare */
static int verify_packet_crc(uint8_t seq, const uint8_t *data,
                             uint16_t len, uint32_t received_crc) {
    uint8_t crc_buf[3 + PKT_MAX_PAYLOAD];

    crc_buf[0] = seq;
    crc_buf[1] = (uint8_t)(len & 0xFF);
    crc_buf[2] = (uint8_t)((len >> 8) & 0xFF);

    for (uint16_t i = 0; i < len; i++)
        crc_buf[3 + i] = data[i];

    uint32_t computed = crc32_calculate(crc_buf, 3 + len);
    return (computed == received_crc) ? 1 : 0;
}

/* ---- Main Protocol State Machine ---- */

void protocol_receive_firmware(void) {
    uart_print("\r\n========================================\r\n");
    uart_print("  SecureBoot — Firmware Update Mode\r\n");
    uart_print("========================================\r\n");

    crc32_init();

    /* --- Phase 1: Header Packet --- */

    uart_print("[UPDATE] Waiting for header packet...\r\n");

    uint8_t  seq;
    uint8_t  pkt_data[PKT_MAX_PAYLOAD];
    uint16_t pkt_len;
    uint32_t pkt_crc;

    FirmwareHeader fw_header;
    int header_received = 0;

    while (!header_received) {
        if (!receive_packet(&seq, pkt_data, &pkt_len, &pkt_crc)) {
            uart_putchar(RESP_NACK);
            continue;
        }
        if (seq != PKT_HEADER_SEQ || pkt_len != 12) {
            uart_putchar(RESP_NACK);
            continue;
        }
        if (!verify_packet_crc(seq, pkt_data, pkt_len, pkt_crc)) {
            uart_putchar(RESP_NACK);
            continue;
        }

        /* Parse: [fw_size(4)][fw_version(4)][fw_crc32(4)], all little-endian */
        fw_header.fw_size    = (uint32_t)pkt_data[0]  | ((uint32_t)pkt_data[1] << 8)
                             | ((uint32_t)pkt_data[2] << 16) | ((uint32_t)pkt_data[3] << 24);
        fw_header.fw_version = (uint32_t)pkt_data[4]  | ((uint32_t)pkt_data[5] << 8)
                             | ((uint32_t)pkt_data[6] << 16) | ((uint32_t)pkt_data[7] << 24);
        fw_header.fw_crc32   = (uint32_t)pkt_data[8]  | ((uint32_t)pkt_data[9] << 8)
                             | ((uint32_t)pkt_data[10] << 16) | ((uint32_t)pkt_data[11] << 24);
        header_received = 1;
    }

    uart_print("[UPDATE] Header OK.\r\n");

    /* Sanity: app must fit in 47KB */
    if (fw_header.fw_size == 0 || fw_header.fw_size > 48128) {
        uart_print("[UPDATE] ERROR: Invalid firmware size!\r\n");
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    uart_putchar(RESP_ACK);

    /* --- Phase 2: Erase Flash --- */

    uart_print("[UPDATE] Erasing application region...\r\n");
    if (flash_unlock() != FLASH_OK) {
        uart_print("[UPDATE] ERROR: Flash unlock failed!\r\n");
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    led_on();
    if (flash_erase_app_region() != FLASH_OK) {
        uart_print("[UPDATE] ERROR: Erase failed!\r\n");
        flash_lock();
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }
    led_off();

    /* --- Phase 3: Receive & Write Data Packets --- */

    uart_print("[UPDATE] Receiving data...\r\n");

    uint32_t app_base = (uint32_t)&_app_start;
    uint32_t bytes_written = 0;
    uint8_t  expected_seq = 0;

    while (bytes_written < fw_header.fw_size) {
        if (!receive_packet(&seq, pkt_data, &pkt_len, &pkt_crc)) {
            uart_putchar(RESP_NACK);
            continue;
        }

        /* Handle out-of-order: duplicate of previous → ACK but don't rewrite */
        if (seq != expected_seq) {
            if (seq == (uint8_t)(expected_seq - 1))
                uart_putchar(RESP_ACK);
            else
                uart_putchar(RESP_NACK);
            continue;
        }

        if (!verify_packet_crc(seq, pkt_data, pkt_len, pkt_crc)) {
            uart_putchar(RESP_NACK);
            continue;
        }

        /* Write this chunk to flash */
        uint32_t write_addr = app_base + bytes_written;
        if (flash_write_buffer(write_addr, pkt_data, pkt_len) != FLASH_OK) {
            uart_print("[UPDATE] Flash write failed.\r\n");
            flash_lock();
            uart_putchar(RESP_ERR);
            while (1) { led_blink(50, 1); }
        }

        bytes_written += pkt_len;
        expected_seq++;

        uart_putchar(RESP_ACK);

        /* Progress dot every 1KB */
        if ((bytes_written % 1024) == 0) uart_putchar('.');
    }

    /* --- Phase 4: Whole-File CRC Verification --- */

    uart_print("\r\n[UPDATE] Verifying CRC-32...\r\n");

    uint32_t flash_crc = crc32_calculate_flash(app_base, fw_header.fw_size);
    if (flash_crc != fw_header.fw_crc32) {
        uart_print("[UPDATE] ERROR: CRC mismatch — firmware corrupted!\r\n");
        flash_lock();
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    /* --- Phase 5: Write Metadata Block --- */

    uart_print("[UPDATE] Writing metadata...\r\n");

    uint32_t meta_addr = (uint32_t)&_metadata_start;
    if (flash_erase_page(meta_addr) != FLASH_OK) {
        uart_print("[UPDATE] ERROR: Metadata erase failed!\r\n");
        flash_lock();
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    AppMetadata meta = {
        .app_size = fw_header.fw_size,
        .crc32    = fw_header.fw_crc32,
        .version  = fw_header.fw_version,
        .magic    = APP_MAGIC
    };

    if (flash_write_buffer(meta_addr, (const uint8_t*)&meta, sizeof(AppMetadata)) != FLASH_OK) {
        uart_print("[UPDATE] ERROR: Metadata write failed!\r\n");
        flash_lock();
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    /* --- Phase 6: Success --- */

    flash_lock();

    uart_print("\r\n========================================\r\n");
    uart_print("  Firmware Update SUCCESSFUL\r\n");
    uart_print("  Reset the board to boot.\r\n");
    uart_print("========================================\r\n");

    uart_putchar(RESP_DONE);
    led_blink(300, 5);

    while (1) {}    /* halt — user must reset to boot the new app */
}
