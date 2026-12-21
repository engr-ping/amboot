/*
 * aboot - S32K144 system/core control PAL (Cortex-M4F).
 */
#include "hal/hal_system.h"
#include "s32k144_regs.h"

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
    S32K144_SCB_VTOR = base;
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
    S32K144_SCB_AIRCR = S32K144_SCB_AIRCR_VECTKEY |
                       S32K144_SCB_AIRCR_SYSRESETREQ;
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
    uint32_t value = S32K144_SIM->CHIPCTL;

    /* S32K144: clearing SRAMU_RETEN preserves SRAM_U (BootManager) across a
     * soft reset.  Only this retention bit is touched. */
    value &= ~S32K144_SIM_CHIPCTL_SRAMU_RETEN_MASK;
    S32K144_SIM->CHIPCTL = value;
}
