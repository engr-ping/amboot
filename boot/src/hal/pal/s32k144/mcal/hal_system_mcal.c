/*
 * amboot (auto mcu bootloader) - S32K144 system/core control (Cortex-M4F).
 *
 * Core registers (VTOR, AIRCR) and the SIM retention bit come from the
 * RTD device headers.  Reset uses SCB->AIRCR directly rather than
 * Mcu_PerformReset(): the latter needs Mcu_Init to have stored the Mcu
 * configuration first, which the boot path does not guarantee.
 */
#include "hal/hal_system.h"
#include "S32K144_SCB.h"
#include "S32K144_SIM.h"

void hal_disable_irq(void)
{
    __asm__ volatile ("cpsid i" ::: "memory");
}

void hal_enable_irq(void)
{
    __asm__ volatile ("cpsie i" ::: "memory");
}

void hal_set_vtor(uint32_t base)
{
    S32_SCB->VTOR = base;
    __asm__ volatile ("dsb" ::: "memory");
    __asm__ volatile ("isb" ::: "memory");
}

/* Switch to the application stacks and branch without touching the stack in
 * C code.  Keeping MSP/PSP update and branch in one naked routine avoids
 * pushing or popping through the new stack before the application starts.
 * The argument registers follow AN12218's JumpToUserApplication(r0=SP, r1=PC)
 * convention, but unlike a C function body no C code can clobber r0/r1. */
AMBOOT_NAKED AMBOOT_NORETURN void hal_jump_to_app(uint32_t, uint32_t)
{
    __asm__ ("msr msp, r0\n\t"
             "msr psp, r0\n\t"
             "isb\n\t"
             "bx r1");
}

void hal_system_reset(void)
{
    __asm__ volatile ("dsb" ::: "memory");
    S32_SCB->AIRCR = S32_SCB_AIRCR_VECTKEY(0x05FAU) |
                     S32_SCB_AIRCR_SYSRESETREQ(1U);
    __asm__ volatile ("dsb" ::: "memory");
    for (;;) {
    }
}


void hal_isb(void)
{
    __asm__ volatile ("isb" ::: "memory");
}

void hal_retention_prepare(void)
{
    uint32_t value = IP_SIM->CHIPCTL;

    /* S32K144: clearing SRAMU_RETEN preserves SRAM_U (BootManager) across a
     * soft reset.  Only this retention bit is touched. */
    value &= ~SIM_CHIPCTL_SRAMU_RETEN_MASK;
    IP_SIM->CHIPCTL = value;
}
