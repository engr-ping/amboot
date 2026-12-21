/*
 * aboot - S32K144 pin mux setup (flash mode only).
 *
 * CAN0: PTE4 = RX (ALT5), PTE5 = TX (ALT5).
 * PTD0: GPIO output high (CAN transceiver enable/standby, matching the
 * reference board setup).
 */
#include "hal/hal_pinmux.h"
#include "s32k144_regs.h"

static void port_set_mux(volatile uint32_t *pcr, uint32_t mux)
{
    uint32_t value = *pcr;

    value &= ~(S32K144_PORT_PCR_MUX_MASK |
               S32K144_PORT_PCR_PE_MASK |
               S32K144_PORT_PCR_PS_MASK |
               S32K144_PORT_PCR_PFE_MASK |
               S32K144_PORT_PCR_DSE_MASK);
    value |= (mux << S32K144_PORT_PCR_MUX_SHIFT) &
             S32K144_PORT_PCR_MUX_MASK;
    *pcr = value;
}

void hal_pinmux_init(void)
{
    /* PTD0 as GPIO, output high. */
    S32K144_PTD->PSOR = S32K144_GPIO_BIT_PTD0;
    S32K144_PTD->PDDR = S32K144_PTD->PDDR | S32K144_GPIO_BIT_PTD0;
    port_set_mux(&S32K144_PORTD->PCR[0], S32K144_PORT_PCR_MUX_GPIO);

    /* CAN0 RX/TX. */
    port_set_mux(&S32K144_PORTE->PCR[4], S32K144_PORT_PCR_MUX_ALT5);
    port_set_mux(&S32K144_PORTE->PCR[5], S32K144_PORT_PCR_MUX_ALT5);
}
