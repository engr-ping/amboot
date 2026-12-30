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

void hal_set_msp(uint32_t msp)
{
    __asm__ volatile ("msr msp, %0" :: "r" (msp) : "memory");
}

void hal_branch_to(uint32_t pc)
{
    __asm__ volatile ("bx %0" :: "r" (pc) : "memory");
    for (;;) {
    }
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

void hal_dmb(void)
{
    __asm__ volatile ("dmb" ::: "memory");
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
