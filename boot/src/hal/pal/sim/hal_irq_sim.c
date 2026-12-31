/*
 * amboot (auto mcu bootloader) - simulated interrupt controller.
 */
#include "hal/hal_irq.h"
#include "sim_board.h"

static uint32_t s_irq_init_count;

void hal_irq_init(void)
{
    s_irq_init_count++;
}

uint32_t sim_get_irq_init_count(void)
{
    return s_irq_init_count;
}
