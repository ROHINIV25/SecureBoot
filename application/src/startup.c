/*
 * startup.c — Application Vector Table & C Runtime Init
 *
 * Placed at 0x08004000 by app.ld. The bootloader sets VTOR to this
 * address and jumps to Reset_Handler.
 */

#include <stdint.h>

extern uint32_t _estack;
extern uint32_t _sdata, _edata, _sidata;
extern uint32_t _sbss, _ebss;

extern int main(void);

void Reset_Handler(void) {
    /* Copy .data from Flash → SRAM */
    uint32_t *dst = &_sdata;
    uint32_t *src = &_sidata;
    while (dst < &_edata) *dst++ = *src++;

    /* Zero .bss */
    uint32_t *bss = &_sbss;
    while (bss < &_ebss) *bss++ = 0;

    main();
    while (1) {}
}

__attribute__((weak)) void Default_Handler(void) { while (1) {} }

void NMI_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void)    __attribute__((weak, alias("Default_Handler")));

/* Vector table — placed at 0x08004000 by linker */
__attribute__((section(".isr_vector")))
uint32_t vector_table[] = {
    (uint32_t)&_estack,
    (uint32_t)Reset_Handler,
    (uint32_t)NMI_Handler,
    (uint32_t)HardFault_Handler,
    (uint32_t)MemManage_Handler,
    (uint32_t)BusFault_Handler,
    (uint32_t)UsageFault_Handler,
    0, 0, 0, 0,
    (uint32_t)SVC_Handler,
    (uint32_t)DebugMon_Handler,
    0,
    (uint32_t)PendSV_Handler,
    (uint32_t)SysTick_Handler
};
