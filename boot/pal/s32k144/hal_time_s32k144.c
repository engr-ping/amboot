/*
 * aboot - S32K144 SysTick polling millisecond time base.
 */
#include "hal/hal_time.h"
#include "aboot/aboot_config.h"
#include "s32k144_regs.h"

static uint32_t s_ms;

static void systick_poll(void)
{
    uint32_t csr = S32K144_SYSTICK->CSR;

    if ((csr & S32K144_SYSTICK_CSR_COUNTFLAG) != 0U) {
        s_ms++;
    }
}

void hal_time_init(void)
{
    uint32_t reload = (ABOOT_CPU_CLOCK_HZ / 1000UL) - 1UL;

    S32K144_SYSTICK->CSR = 0U;
    S32K144_SYSTICK->RVR = reload;
    S32K144_SYSTICK->CVR = 0U;
    S32K144_SYSTICK->CSR = S32K144_SYSTICK_CSR_ENABLE |
                           S32K144_SYSTICK_CSR_CLKSOURCE;
    s_ms = 0U;
}

uint32_t hal_time_get_ms(void)
{
    systick_poll();
    return s_ms;
}

void hal_time_delay_ms(uint32_t ms)
{
    uint32_t start = hal_time_get_ms();

    while ((hal_time_get_ms() - start) < ms) {
    }
}
