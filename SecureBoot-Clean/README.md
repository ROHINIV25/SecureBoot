# SecureBoot — STM32 Bare-Metal Bootloader & Firmware Flasher

A lightweight, secure bare-metal bootloader and companion Python host flasher for STM32 microcontrollers (ARM Cortex-M3). Supports in-system firmware updates over UART with packet framing, CRC-32 image verification, automatic fallback, and hardware vector table relocation.

---

## 📌 Features

- **Partitioned Flash Memory Layout**:
  - **Bootloader Region**: `0x08000000 - 0x08003FFF` (16 KB)
  - **Application Region**: `0x08004000 - 0x0800FBFF` (47 KB)
  - **Metadata Region**: `0x0800FC00 - 0x0800FFFF` (1 KB)
- **Robust Communications Protocol**: Packetized UART messaging (`115200` baud) featuring start-of-packet delimiters (`0xAA`), sequence tracking, payload length headers, and per-packet CRC-32 verification with ACK/NACK signaling.
- **Data Integrity & Fallback**: Computes full-binary CRC-32 verification prior to boot handover. Rejects corrupted image binaries and falls back into update mode safely.
- **Hardware Vector Table Relocation**: Re-maps Cortex-M3 `SCB->VTOR` register dynamically, re-initializes stack pointer (`MSP`), and safely executes application entry point.
- **Python Flasher Tool (`flash_firmware.py`)**: Host CLI utility for chunking `.bin` binaries, serial packet delivery, error retry handling, and real-time progress tracking.

---

## 📐 Memory Map & Boot Flow

```
Flash Address Range          Region Content
+-------------------+ 0x08000000
|  Bootloader (16K) |  Reset_Handler -> GPIO Init -> UART Init -> Check PA0 / Verify CRC
+-------------------+ 0x08004000
|  Application (47K)|  Target Application Code (Relocated Vector Table VTOR = 0x08004000)
+-------------------+ 0x0800FC00
|  Metadata (1K)    |  [app_size (4B) | crc32 (4B) | version (4B) | magic 0xBEEFCAFE (4B)]
+-------------------+ 0x08010000
```

### Execution Decision Tree
1. **Power-on Reset**: Execution starts at bootloader `Reset_Handler`.
2. **Update Button Trigger**: If `PA0` is held LOW during boot, force entry into UART Update Mode.
3. **Application Integrity Validation**:
   - Check if initial Stack Pointer (SP) points within SRAM range (`0x20000000 - 0x20005000`).
   - Read Metadata block at `0x0800FC00` and verify Magic Number (`0xBEEFCAFE`).
   - Calculate live CRC-32 over application flash memory and match against metadata CRC.
4. **Jump to Application**: If valid, relocate `SCB->VTOR` to `0x08004000`, set `MSP`, and jump to application `Reset_Handler`.

---

## 🛠️ Building & Flashing

### Prerequisites
- `arm-none-eabi-gcc` toolchain
- `pyserial` (for Python flasher utility)
- `st-flash` or `openocd` (optional for initial bootloader programming)

### 1. Build Bootloader
```bash
cd bootloader
make clean && make
```

### 2. Build Test Application
```bash
cd ../application
make clean && make
```

### 3. Flash Bootloader to Hardware
```bash
cd ../bootloader
make flash
```

### 4. Upload Application Firmware via UART
Connect USB-to-UART converter to STM32 (`PA9` -> RX, `PA10` -> TX, `GND` -> GND), hold update pin (`PA0` LOW), then execute:
```bash
python3 tools/flash_firmware.py /dev/ttyUSB0 application/build/application.bin --version 0x00010000
```

---

## 📁 Repository Structure

```
SecureBoot/
├── bootloader/
│   ├── Makefile              # Toolchain rules for 16KB partitioned bootloader
│   └── src/
│       ├── main.c            # Boot Decision Tree & Jump logic
│       ├── protocol.c / .h   # Packet protocol state machine & framed UART handler
│       ├── flash.c / .h      # STM32 internal Flash page erase & 16-bit programming
│       ├── crc32.c / .h      # 256-table software CRC-32 calculation engine
│       ├── uart.c / .h       # Bare-metal USART1 registers driver (115200 baud)
│       ├── startup.c         # Vector table & C runtime initialization (.data / .bss)
│       └── bootloader.ld     # Linker script for 16KB bootloader partition
├── application/
│   ├── Makefile              # Toolchain rules for 47KB application binary
│   └── src/
│       ├── main.c            # Test user application logic
│       ├── startup.c         # Application vector table & startup
│       └── app.ld            # Linker script target address 0x08004000
└── tools/
    └── flash_firmware.py     # Python CLI utility for packetized firmware upload
```

---

## 📄 License

Distributed under the MIT License. See `LICENSE` for details.
