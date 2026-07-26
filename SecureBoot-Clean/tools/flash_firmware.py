#!/usr/bin/env python3
"""
SecureBoot Firmware Flasher — flash_firmware.py

Companion Python host flasher utility for serial transmission of firmware binary
to STM32 bootloader using framed packet protocol with CRC-32 verification.

USAGE:
    python3 flash_firmware.py <serial_port> <firmware.bin> [--version 0x00010000]
"""

import sys
import struct
import time

try:
    import serial
except ImportError:
    print("ERROR: pyserial is not installed.")
    print("Install it with: pip install pyserial")
    sys.exit(1)


PKT_START       = 0xAA
PKT_HEADER_SEQ  = 0xFF
PKT_MAX_PAYLOAD = 256

RESP_ACK  = 0x06
RESP_NACK = 0x15
RESP_DONE = 0x04
RESP_ERR  = 0x1A

MAX_RETRIES = 5


def crc32_calculate(data: bytes) -> int:
    import zlib
    return zlib.crc32(data) & 0xFFFFFFFF


def build_packet(seq: int, payload: bytes) -> bytes:
    length = len(payload)
    crc_input = bytes([seq, length & 0xFF, (length >> 8) & 0xFF]) + payload
    crc = crc32_calculate(crc_input)

    packet = bytes([PKT_START, seq, length & 0xFF, (length >> 8) & 0xFF])
    packet += payload
    packet += struct.pack('<I', crc)

    return packet


def wait_for_response(ser, timeout=10.0) -> int:
    ser.timeout = timeout
    resp = ser.read(1)
    if len(resp) == 0:
        return -1
    return resp[0]


def flash_firmware(port: str, firmware_path: str, version: int = 0x00010000):
    print(f"[*] Reading firmware: {firmware_path}")
    with open(firmware_path, 'rb') as f:
        firmware_data = f.read()

    fw_size = len(firmware_data)
    fw_crc = crc32_calculate(firmware_data)

    print(f"[*] Firmware size:    {fw_size} bytes ({fw_size/1024:.1f} KB)")
    print(f"[*] Firmware CRC-32:  0x{fw_crc:08X}")
    print(f"[*] Firmware version: 0x{version:08X}")
    print()

    if fw_size > 48128:
        print("[!] ERROR: Firmware too large! Max is 48128 bytes (47KB).")
        sys.exit(1)

    if fw_size == 0:
        print("[!] ERROR: Firmware file is empty!")
        sys.exit(1)

    print(f"[*] Opening serial port: {port} at 115200 baud")
    try:
        ser = serial.Serial(port, 115200, timeout=5)
    except serial.SerialException as e:
        print(f"[!] ERROR: Cannot open {port}: {e}")
        sys.exit(1)

    time.sleep(0.5)
    ser.reset_input_buffer()

    print("[*] Serial port opened successfully.\n")

    print("[*] Sending header packet...")

    header_payload = struct.pack('<III', fw_size, version, fw_crc)
    header_packet = build_packet(PKT_HEADER_SEQ, header_payload)

    for attempt in range(MAX_RETRIES):
        ser.write(header_packet)
        resp = wait_for_response(ser, timeout=30.0)

        if resp == RESP_ACK:
            print("[*] Header ACK received. Erasing Flash...")
            print()
            break
        elif resp == RESP_NACK:
            print(f"[!] Header NACK (attempt {attempt+1}/{MAX_RETRIES}), retrying...")
        elif resp == RESP_ERR:
            print("[!] Bootloader reported FATAL ERROR. Aborting.")
            ser.close()
            sys.exit(1)
        elif resp == -1:
            print(f"[!] Timeout waiting for header response (attempt {attempt+1})")
        else:
            print(f"[!] Unexpected response: 0x{resp:02X}")
    else:
        print("[!] Failed to send header after max retries. Aborting.")
        ser.close()
        sys.exit(1)

    total_packets = (fw_size + PKT_MAX_PAYLOAD - 1) // PKT_MAX_PAYLOAD
    print(f"[*] Sending {total_packets} data packets ({PKT_MAX_PAYLOAD} bytes each)...")

    seq = 0
    offset = 0

    while offset < fw_size:
        chunk_size = min(PKT_MAX_PAYLOAD, fw_size - offset)
        chunk = firmware_data[offset:offset + chunk_size]

        packet = build_packet(seq & 0xFF, chunk)

        for attempt in range(MAX_RETRIES):
            ser.write(packet)
            resp = wait_for_response(ser, timeout=5.0)

            if resp == RESP_ACK:
                break
            elif resp == RESP_NACK:
                print(f"\n[!] NACK on packet {seq} (attempt {attempt+1}), retrying...")
            elif resp == RESP_ERR:
                print(f"\n[!] FATAL ERROR on packet {seq}. Aborting.")
                ser.close()
                sys.exit(1)
            elif resp == -1:
                print(f"\n[!] Timeout on packet {seq} (attempt {attempt+1})")
            else:
                print(f"\n[!] Unexpected response: 0x{resp:02X}")
        else:
            print(f"\n[!] Failed to send packet {seq} after max retries.")
            ser.close()
            sys.exit(1)

        offset += chunk_size
        seq += 1

        progress = offset / fw_size * 100
        bar_len = 40
        filled = int(bar_len * offset // fw_size)
        bar = '█' * filled + '░' * (bar_len - filled)
        print(f"\r    [{bar}] {progress:5.1f}%  ({offset}/{fw_size} bytes)", end='')

    print()
    print()

    print("[*] All packets sent. Waiting for bootloader verification...")

    resp = wait_for_response(ser, timeout=15.0)

    if resp == RESP_DONE:
        print()
        print("=" * 50)
        print("  FIRMWARE UPDATE SUCCESSFUL!")
        print(f"  Size:    {fw_size} bytes")
        print(f"  Version: 0x{version:08X}")
        print(f"  CRC-32:  0x{fw_crc:08X}")
        print("=" * 50)
    elif resp == RESP_ERR:
        print("[!] Bootloader CRC verification FAILED!")
    elif resp == -1:
        print("[!] Timeout waiting for final response.")
    else:
        print(f"[!] Unexpected final response: 0x{resp:02X}")

    ser.close()


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print("SecureBoot Firmware Flasher")
        print(f"Usage: python3 {sys.argv[0]} <serial_port> <firmware.bin> [--version 0x00010000]")
        sys.exit(1)

    port = sys.argv[1]
    firmware = sys.argv[2]

    ver = 0x00010000
    if '--version' in sys.argv:
        idx = sys.argv.index('--version')
        if idx + 1 < len(sys.argv):
            ver = int(sys.argv[idx + 1], 16)

    flash_firmware(port, firmware, ver)
