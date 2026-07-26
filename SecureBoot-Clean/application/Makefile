# Test Application — Makefile

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

TARGET  = application
SRC_DIR = src
BUILD   = build

SRCS     = $(SRC_DIR)/main.c $(SRC_DIR)/startup.c
LDSCRIPT = $(SRC_DIR)/app.ld

CFLAGS  = -mcpu=cortex-m3 -mthumb -nostdlib -Wall -O2 -ffreestanding -g
LDFLAGS = -T $(LDSCRIPT) -nostdlib -Wl,--gc-sections

all: $(BUILD)/$(TARGET).bin
	@echo ""
	@echo "=== APP BUILD SUCCESSFUL ==="
	@$(SIZE) $(BUILD)/$(TARGET).elf
	@echo ""

$(BUILD)/$(TARGET).elf: $(SRCS) $(LDSCRIPT) | $(BUILD)
	$(CC) $(CFLAGS) $(LDFLAGS) $(SRCS) -o $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD):
	mkdir -p $(BUILD)

size: $(BUILD)/$(TARGET).elf
	$(SIZE) $<

clean:
	rm -rf $(BUILD)

.PHONY: all size clean
