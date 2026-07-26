# SecureBoot Bootloader — Makefile

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

TARGET  = bootloader
SRC_DIR = src
BUILD   = build

SRCS    = $(SRC_DIR)/main.c $(SRC_DIR)/startup.c $(SRC_DIR)/uart.c $(SRC_DIR)/flash.c $(SRC_DIR)/crc32.c $(SRC_DIR)/protocol.c
LDSCRIPT = $(SRC_DIR)/bootloader.ld

CFLAGS  = -mcpu=cortex-m3 -mthumb -nostdlib -Wall -O2 -ffreestanding -g
LDFLAGS = -T $(LDSCRIPT) -nostdlib -Wl,--gc-sections

all: $(BUILD)/$(TARGET).bin
	@echo ""
	@echo "=== BUILD SUCCESSFUL ==="
	@$(SIZE) $(BUILD)/$(TARGET).elf
	@echo ""

$(BUILD)/$(TARGET).elf: $(SRCS) $(LDSCRIPT) | $(BUILD)
	$(CC) $(CFLAGS) $(LDFLAGS) $(SRCS) -o $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD):
	mkdir -p $(BUILD)

flash: $(BUILD)/$(TARGET).bin
	openocd -f interface/stlink-v2.cfg -f target/stm32f1x.cfg \
		-c "program $(BUILD)/$(TARGET).bin verify reset exit 0x08000000"

size: $(BUILD)/$(TARGET).elf
	$(SIZE) $<

clean:
	rm -rf $(BUILD)

.PHONY: all flash size clean
