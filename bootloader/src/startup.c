/*
 * startup.c — Bootloader Vector Table & C Runtime Init
 *
 * Cortex-M3 boot sequence: hardware reads vector_table[0] → MSP,
 * vector_table[1] → Reset_Handler, then we copy .data and zero .bss
 * before calling main().
 */

#include <stdint.h>

/* Linker-provided addresses */
extern uint32_t _estack;
extern uint32_t _sdata, _edata, _sidata;
extern uint32_t _sbss, _ebss;

extern int main(void);

void Reset_Handler(void) {
    /* Copy initialized data from Flash to SRAM */
    uint32_t *dst = &_sdata;
    uint32_t *src = &_sidata;
    while (dst < &_edata) *dst++ = *src++;

    /* Zero-fill BSS */
    uint32_t *bss = &_sbss;
    while (bss < &_ebss) *bss++ = 0;

    main();

    while (1) {}    /* trap — main() must never return in bare-metal */
}

/* Default handler for unhandled exceptions — infinite loop */
__attribute__((weak)) void Default_Handler(void) { while (1) {} }

/* Cortex-M3 exception aliases — override in main.c if needed */
void NMI_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void)    __attribute__((weak, alias("Default_Handler")));

/* Vector table — placed at 0x08000000 by the linker */
__attribute__((section(".isr_vector")))
uint32_t vector_table[] = {
    (uint32_t)&_estack,              /* Initial stack pointer */
    (uint32_t)Reset_Handler,         /* Reset — entry point */
    (uint32_t)NMI_Handler,
    (uint32_t)HardFault_Handler,
    (uint32_t)MemManage_Handler,
    (uint32_t)BusFault_Handler,
    (uint32_t)UsageFault_Handler,
    0, 0, 0, 0,                      /* Reserved */
    (uint32_t)SVC_Handler,
    (uint32_t)DebugMon_Handler,
    0,                                /* Reserved */
    (uint32_t)PendSV_Handler,
    (uint32_t)SysTick_Handler
};
