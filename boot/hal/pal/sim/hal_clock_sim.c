/*
 * amboot (auto mcu bootloader) - simulated clock and pin mux.
 */
#include "hal/hal_clock.h"
#include "hal/hal_pinmux.h"
#include "amboot/ambootcfg.h"
#include "sim_board.h"

static uint32_t s_clock_init_count;
static uint32_t s_pinmux_init_count;

void hal_clock_init(void)
{
    s_clock_init_count++;
}

uint32_t hal_clock_get_cpu_hz(void)
{
    return AMBOOT_CPU_CLOCK_HZ;
}

uint32_t hal_clock_get_bus_hz(void)
{
    return AMBOOT_BUS_CLOCK_HZ;
}

void hal_pinmux_init(void)
{
    s_pinmux_init_count++;
}

uint32_t sim_get_clock_init_count(void)
{
    return s_clock_init_count;
}

uint32_t sim_get_pinmux_init_count(void)
{
    return s_pinmux_init_count;
}
