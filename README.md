<p align="center">
  <h1 align="center">🔐 SecureBoot</h1>
  <p align="center">
    <em>A bare-metal bootloader for STM32 (Cortex-M3) with CRC-verified firmware updates over UART, flash memory management, and safe application handover — no HAL, no RTOS, no hand-holding.</em>
  </p>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Target-STM32F103%20(Blue%20Pill)-blue?style=flat-square" />
  <img src="https://img.shields.io/badge/Core-ARM%20Cortex--M3-orange?style=flat-square" />
  <img src="https://img.shields.io/badge/Language-C%20%7C%20Python-green?style=flat-square" />
  <img src="https://img.shields.io/badge/HAL-None%20(Bare%20Metal)-red?style=flat-square" />
  <img src="https://img.shields.io/badge/License-MIT-lightgrey?style=flat-square" />
</p>

---

## 🧠 What Is This?

A complete, working bootloader system that lets you:

1. **Flash new firmware** to an STM32 over a serial cable — no debugger needed after the initial setup
2. **Verify firmware integrity** using CRC-32 before booting — no more running corrupted code
3. **Fall back safely** to update mode if no valid application is found

Everything is written from scratch — startup code, vector tables, linker scripts, flash drivers, UART drivers, the packet protocol, the Python host tool. The only dependency is `arm-none-eabi-gcc`.

---

## 🗺️ Flash Memory Layout

The STM32F103's 64KB flash is split into three regions. The bootloader lives in the first 16KB and **never overwrites itself** during an update.

```
  0x08000000 ┌──────────────────────────────┐
             │                              │
             │     BOOTLOADER  (16 KB)      │  ◄── Runs on every power-up
             │     Vector table @ +0x00     │      Checks app, receives updates
             │     UART, Flash, CRC, Proto  │
             │                              │
  0x08004000 ├──────────────────────────────┤
             │                              │
             │     APPLICATION  (47 KB)     │  ◄── Your actual firmware
             │     Own vector table @ +0x00 │      Gets replaced on update
             │                              │
             │                              │
  0x0800FC00 ├──────────────────────────────┤
             │     METADATA     (1 KB)      │  ◄── app_size | CRC-32 | version
             │     Magic: 0xBEEFCAFE       │      Written after successful flash
  0x08010000 └──────────────────────────────┘
```

---

## ⚡ Boot Sequence

```
                        Power On / Reset
                              │
                              ▼
                     ┌─────────────────┐
                     │  GPIO + UART +  │
                     │  CRC32 Init     │
                     └────────┬────────┘
                              │
                              ▼
                    ┌──────────────────┐
                    │ PA0 held LOW?    │──── YES ───▶ Enter Update Mode
                    └────────┬─────────┘                    │
                             │ NO                           │
                             ▼                              │
                    ┌──────────────────┐                    │
                    │ Valid app in     │                    │
                    │ flash?           │──── NO ────▶ Enter Update Mode
                    │ (SP + Magic +    │
                    │  CRC check)      │
                    └────────┬─────────┘
                             │ YES
                             ▼
                    ┌──────────────────┐
                    │ Relocate VTOR    │
                    │ Set MSP          │
                    │ Jump to app      │
                    │ Reset_Handler    │
                    └──────────────────┘
                             │
                             ▼
                      App takes over.
                   Bootloader is dead. 💀
```

The validation checks **three things** before jumping:
1. Is the initial Stack Pointer (word at `0x08004000`) within SRAM range?
2. Does the metadata magic number match `0xBEEFCAFE`?
3. Does the live CRC-32 of flash match the stored checksum?

If any check fails → update mode. No bricked boards.

---

## 📡 Update Protocol

Firmware is sent over UART (115200 baud) using a custom packet protocol with per-packet CRC verification:

```
┌──────┬──────┬──────────┬──────────────────┬──────────────┐
│ 0xAA │ SEQ  │ LEN (2B) │  PAYLOAD (≤256B) │  CRC-32 (4B) │
│ sync │  ID  │  little  │    firmware      │  of SEQ+LEN  │
│ byte │      │  endian  │    chunk         │  +PAYLOAD    │
└──────┴──────┴──────────┴──────────────────┴──────────────┘
```

| Response | Byte   | Meaning |
|----------|--------|---------|
| `ACK`    | `0x06` | Packet good, send next |
| `NACK`   | `0x15` | Packet corrupted, resend it |
| `DONE`   | `0x04` | All packets received & verified |
| `ERR`    | `0x1A` | Fatal error, abort |

The first packet (`SEQ=0xFF`) is a **header** containing firmware size, version, and whole-file CRC. After all data packets arrive, the bootloader re-calculates CRC over the entire flash region and compares — double verification.

---

## 🛠️ Building & Flashing

### Prerequisites
- `arm-none-eabi-gcc` (ARM cross-compiler)
- `python3` + `pyserial` (for the host flasher)
- An ST-Link V2 (for initial bootloader flash only)

### Build Everything

```bash
# Build the bootloader
cd bootloader && make clean && make

# Build the test application
cd ../application && make clean && make
```

### Flash Bootloader (one-time, via ST-Link)

```bash
cd bootloader && make flash
```

### Update Application (via UART — no debugger!)

Wire up a USB-to-serial adapter (`PA9` → RX, `PA10` → TX, `GND` → GND), hold the update button (`PA0` → GND), reset the board, then:

```bash
python3 tools/flash_firmware.py /dev/ttyUSB0 application/build/application.bin
```

You'll see a progress bar and a CRC verification result:

```
[*] Sending 4 data packets (256 bytes each)...
    [████████████████████████████████████████] 100.0%

  FIRMWARE UPDATE SUCCESSFUL!
  Size:    892 bytes
  CRC-32:  0x1A2B3C4D
```

---

## 📂 Project Structure

```
SecureBoot/
├── bootloader/
│   ├── Makefile                   # Build rules (16KB partition)
│   └── src/
│       ├── main.c                 # Boot decision tree + app jump logic
│       ├── uart.c / .h            # USART1 bare-metal driver (115200 baud)
│       ├── flash.c / .h           # Flash unlock/erase/write (halfword granularity)
│       ├── crc32.c / .h           # 256-entry lookup table CRC-32 engine
│       ├── protocol.c / .h        # Packet framing state machine
│       ├── startup.c              # Vector table + C runtime init
│       └── bootloader.ld          # Linker script (16KB Flash partition)
│
├── application/
│   ├── Makefile                   # Build rules (47KB partition)
│   └── src/
│       ├── main.c                 # Test blinky app
│       ├── startup.c              # App vector table
│       └── app.ld                 # Linker script (origin = 0x08004000)
│
└── tools/
    └── flash_firmware.py          # Python CLI host flasher
```

---

## 💡 Key Design Decisions

- **Why no HAL?** Direct register access means the bootloader fits comfortably in 16KB, boots in microseconds, and has zero hidden dependencies. Every instruction is intentional.
- **Why CRC-32 twice?** Per-packet CRC catches transmission errors immediately (so the host can resend). Whole-file CRC catches anything that slipped through — belt and suspenders.
- **Why 256-byte packets?** Small enough that a single corrupted packet only wastes 256 bytes of retransmission. Large enough that protocol overhead (8 bytes/packet) is under 4%.
- **Why `0xBEEFCAFE`?** Because every embedded project needs at least one fun magic number.

---

## 📄 License

MIT — go build something cool with it.
