/*
 * aboot - S32K144 clock tree and peripheral clock gates.
 *
 * Flash mode runs from SIRC 8 MHz with core/bus/slow dividers = /1.  This
 * function is only called from boot_flash_mode_init().
 */
#include "hal/hal_clock.h"
#include "aboot/aboot_config.h"
#include "s32k144_regs.h"

#define S32K144_CLOCK_WAIT_LOOPS 200000UL

static void pcc_set_clock(uint32_t index, uint32_t pcs)
{
    uint32_t value = ((pcs << S32K144_PCC_PCS_SHIFT) &
                      S32K144_PCC_PCS_MASK) |
                     S32K144_PCC_CGC_MASK;

    S32K144_PCC->PCCn[index] = value;
}

void hal_clock_init(void)
{
    uint32_t loops;

    /* Configure SIRC high range (8 MHz), async dividers /1, enable SIRC. */
    S32K144_SCG->SIRCCFG = S32K144_SCG_SIRCCFG_RANGE_HIGH;
    S32K144_SCG->SIRCDIV = S32K144_SCG_SIRCDIV_DIV1 |
                           S32K144_SCG_SIRCDIV_DIV2;
    S32K144_SCG->SIRCCSR = S32K144_SCG_SIRCCSR_SIRCEN_MASK |
                           S32K144_SCG_SIRCCSR_SIRCSTEN_MASK |
                           S32K144_SCG_SIRCCSR_SIRCLPEN_MASK;

    loops = 0U;
    while (((S32K144_SCG->SIRCCSR &
             S32K144_SCG_SIRCCSR_SIRCVLD_MASK) == 0U) &&
           (loops < S32K144_CLOCK_WAIT_LOOPS)) {
        loops++;
    }

    /* Select SIRC with core/bus/slow dividers all divide-by-1. */
    S32K144_SCG->RCCR = (uint32_t)(S32K144_SCG_SCS_SIRC <<
                                   S32K144_SCG_SCS_SHIFT);

    loops = 0U;
    while ((((S32K144_SCG->CSR & S32K144_SCG_SCS_MASK) >>
             S32K144_SCG_SCS_SHIFT) != S32K144_SCG_SCS_SIRC) &&
           (loops < S32K144_CLOCK_WAIT_LOOPS)) {
        loops++;
    }

    /* Enable clocks needed in flash mode. */
    pcc_set_clock(S32K144_PCC_INDEX_FTFC, S32K144_PCC_PCS_SIRC);
    pcc_set_clock(S32K144_PCC_INDEX_FLEXCAN0, S32K144_PCC_PCS_SIRC);
    pcc_set_clock(S32K144_PCC_INDEX_PORTA, S32K144_PCC_PCS_OFF);
    pcc_set_clock(S32K144_PCC_INDEX_PORTD, S32K144_PCC_PCS_OFF);
    pcc_set_clock(S32K144_PCC_INDEX_PORTE, S32K144_PCC_PCS_OFF);
}

uint32_t hal_clock_get_cpu_hz(void)
{
    return ABOOT_CPU_CLOCK_HZ;
}

uint32_t hal_clock_get_bus_hz(void)
{
    return ABOOT_BUS_CLOCK_HZ;
}
