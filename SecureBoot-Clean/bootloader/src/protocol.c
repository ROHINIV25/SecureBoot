/*
 * protocol.c — Firmware Update Packet Protocol Implementation
 *
 * Handles framed serial communication, CRC verification per packet, page programming,
 * whole-binary verification, and metadata block update.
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

#define GPIOC_BSRR  (*(volatile uint32_t*)(0x40011000 + 0x10))

static void led_on(void) {
    GPIOC_BSRR = (1 << (13 + 16));
}

static void led_off(void) {
    GPIOC_BSRR = (1 << 13);
}

static void delay(volatile uint32_t count) {
    while (count--) {}
}

static void led_blink(uint32_t delay_ms, int count) {
    for (int i = 0; i < count; i++) {
        led_on();
        delay(delay_ms * 800);
        led_off();
        delay(delay_ms * 800);
    }
}

static int receive_packet(uint8_t *out_seq, uint8_t *out_data,
                          uint16_t *out_len, uint32_t *out_crc) {
    uint32_t scan_count = 0;
    uint8_t byte;

    while (1) {
        byte = uart_getchar();
        if (byte == PKT_START_BYTE) {
            break;
        }
        scan_count++;
        if (scan_count > 10000) {
            return 0;
        }
    }

    *out_seq = uart_getchar();

    uint8_t len_low  = uart_getchar();
    uint8_t len_high = uart_getchar();
    *out_len = (uint16_t)len_low | ((uint16_t)len_high << 8);

    if (*out_len > PKT_MAX_PAYLOAD) {
        return 0;
    }

    for (uint16_t i = 0; i < *out_len; i++) {
        out_data[i] = uart_getchar();
    }

    uint8_t crc_bytes[4];
    crc_bytes[0] = uart_getchar();
    crc_bytes[1] = uart_getchar();
    crc_bytes[2] = uart_getchar();
    crc_bytes[3] = uart_getchar();

    *out_crc = (uint32_t)crc_bytes[0]
             | ((uint32_t)crc_bytes[1] << 8)
             | ((uint32_t)crc_bytes[2] << 16)
             | ((uint32_t)crc_bytes[3] << 24);

    return 1;
}

static int verify_packet_crc(uint8_t seq, const uint8_t *data,
                             uint16_t len, uint32_t received_crc) {
    uint8_t crc_buf[3 + PKT_MAX_PAYLOAD];

    crc_buf[0] = seq;
    crc_buf[1] = (uint8_t)(len & 0xFF);
    crc_buf[2] = (uint8_t)((len >> 8) & 0xFF);

    for (uint16_t i = 0; i < len; i++) {
        crc_buf[3 + i] = data[i];
    }

    uint32_t computed_crc = crc32_calculate(crc_buf, 3 + len);

    return (computed_crc == received_crc) ? 1 : 0;
}

void protocol_receive_firmware(void) {
    uart_print("\r\n");
    uart_print("========================================\r\n");
    uart_print("  SecureBoot Firmware Update Mode\r\n");
    uart_print("========================================\r\n");

    crc32_init();
    uart_print("[UPDATE] CRC-32 initialized.\r\n");

    uart_print("[UPDATE] Waiting for header packet...\r\n");

    uint8_t  seq;
    uint8_t  pkt_data[PKT_MAX_PAYLOAD];
    uint16_t pkt_len;
    uint32_t pkt_crc;

    FirmwareHeader fw_header;
    int header_received = 0;

    while (!header_received) {
        if (!receive_packet(&seq, pkt_data, &pkt_len, &pkt_crc)) {
            uart_print("[UPDATE] Packet receive error, retrying...\r\n");
            uart_putchar(RESP_NACK);
            continue;
        }

        if (seq != PKT_HEADER_SEQ || pkt_len != 12) {
            uart_print("[UPDATE] Invalid header packet, NACK.\r\n");
            uart_putchar(RESP_NACK);
            continue;
        }

        if (!verify_packet_crc(seq, pkt_data, pkt_len, pkt_crc)) {
            uart_print("[UPDATE] Header CRC mismatch, NACK.\r\n");
            uart_putchar(RESP_NACK);
            continue;
        }

        fw_header.fw_size = (uint32_t)pkt_data[0]
                          | ((uint32_t)pkt_data[1] << 8)
                          | ((uint32_t)pkt_data[2] << 16)
                          | ((uint32_t)pkt_data[3] << 24);

        fw_header.fw_version = (uint32_t)pkt_data[4]
                             | ((uint32_t)pkt_data[5] << 8)
                             | ((uint32_t)pkt_data[6] << 16)
                             | ((uint32_t)pkt_data[7] << 24);

        fw_header.fw_crc32 = (uint32_t)pkt_data[8]
                           | ((uint32_t)pkt_data[9] << 8)
                           | ((uint32_t)pkt_data[10] << 16)
                           | ((uint32_t)pkt_data[11] << 24);

        header_received = 1;
    }

    uart_print("[UPDATE] Header parsed successfully.\r\n");

    if (fw_header.fw_size == 0 || fw_header.fw_size > 48128) {
        uart_print("[UPDATE] ERROR: Invalid firmware size!\r\n");
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    uart_putchar(RESP_ACK);

    uart_print("[UPDATE] Unlocking flash...\r\n");
    if (flash_unlock() != FLASH_OK) {
        uart_print("[UPDATE] ERROR: Flash unlock failed!\r\n");
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    uart_print("[UPDATE] Erasing application region...\r\n");
    led_on();
    if (flash_erase_app_region() != FLASH_OK) {
        uart_print("[UPDATE] ERROR: Erase failed!\r\n");
        flash_lock();
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }
    led_off();
    uart_print("[UPDATE] Erase complete.\r\n");

    uart_print("[UPDATE] Receiving data packets...\r\n");

    uint32_t app_base = (uint32_t)&_app_start;
    uint32_t bytes_written = 0;
    uint8_t  expected_seq = 0;

    while (bytes_written < fw_header.fw_size) {
        if (!receive_packet(&seq, pkt_data, &pkt_len, &pkt_crc)) {
            uart_print("[UPDATE] Receive error, NACK.\r\n");
            uart_putchar(RESP_NACK);
            continue;
        }

        if (seq != expected_seq) {
            if (seq == (uint8_t)(expected_seq - 1)) {
                uart_putchar(RESP_ACK);
            } else {
                uart_print("[UPDATE] Unexpected SEQ, NACK.\r\n");
                uart_putchar(RESP_NACK);
            }
            continue;
        }

        if (!verify_packet_crc(seq, pkt_data, pkt_len, pkt_crc)) {
            uart_print("[UPDATE] CRC mismatch, NACK.\r\n");
            uart_putchar(RESP_NACK);
            continue;
        }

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

        if ((bytes_written % 1024) == 0) {
            uart_putchar('.');
        }
    }

    uart_print("\r\n[UPDATE] Binary payload received completely.\r\n");

    uart_print("[UPDATE] Verifying binary CRC-32...\r\n");

    uint32_t flash_crc = crc32_calculate_flash(app_base, fw_header.fw_size);

    if (flash_crc != fw_header.fw_crc32) {
        uart_print("[UPDATE] ERROR: CRC-32 verification mismatch!\r\n");
        flash_lock();
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    uart_print("[UPDATE] CRC-32 VERIFIED OK.\r\n");

    uart_print("[UPDATE] Writing metadata header...\r\n");

    uint32_t meta_addr = (uint32_t)&_metadata_start;

    if (flash_erase_page(meta_addr) != FLASH_OK) {
        uart_print("[UPDATE] ERROR: Metadata erase failed!\r\n");
        flash_lock();
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    AppMetadata meta;
    meta.app_size = fw_header.fw_size;
    meta.crc32    = fw_header.fw_crc32;
    meta.version  = fw_header.fw_version;
    meta.magic    = APP_MAGIC;

    if (flash_write_buffer(meta_addr, (const uint8_t*)&meta, sizeof(AppMetadata)) != FLASH_OK) {
        uart_print("[UPDATE] ERROR: Metadata write failed!\r\n");
        flash_lock();
        uart_putchar(RESP_ERR);
        while (1) { led_blink(50, 1); }
    }

    flash_lock();

    uart_print("\r\n========================================\r\n");
    uart_print("  Firmware Update SUCCESSFUL\r\n");
    uart_print("========================================\r\n");

    uart_putchar(RESP_DONE);

    led_blink(300, 5);

    while (1) {}
}
