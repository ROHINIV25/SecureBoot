/*
 * bootloader.ld — Linker Script (16KB Bootloader Partition)
 *
 * Flash layout: Bootloader 16KB | App 47KB | Metadata 1KB
 * The bootloader is confined to the first 16KB so it can never
 * overwrite itself during a firmware update.
 */

ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 16K
    SRAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}

_estack = ORIGIN(SRAM) + LENGTH(SRAM);     /* 0x20005000 — top of stack */

/* Addresses used by bootloader C code */
_app_start      = 0x08004000;   /* where application flash begins */
_app_end        = 0x0800FC00;
_metadata_start = 0x0800FC00;   /* CRC, size, version, magic */

SECTIONS
{
    /* Vector table — must be at the very start of flash */
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } > FLASH

    /* Code + read-only data */
    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text*)
        *(.rodata)
        *(.rodata*)
        . = ALIGN(4);
        _etext = .;
    } > FLASH

    /* Initialized variables — stored in Flash, copied to SRAM at boot */
    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > SRAM AT> FLASH

    /* Zero-initialized variables — zeroed by startup code */
    .bss :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > SRAM
}
