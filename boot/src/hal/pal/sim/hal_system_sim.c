/*
 * amboot (auto mcu bootloader) - simulated core control.
 */
#include "hal/hal_system.h"
#include "sim_board.h"

static sim_control_hook_t s_hook;
static uint32_t s_last_pc;
static uint32_t s_last_vtor;
static uint32_t s_last_msp;
static uint32_t s_reset_count;
static uint32_t s_irq_disable_count;

void hal_disable_irq(void)
{
    s_irq_disable_count++;
}

void hal_enable_irq(void)
{
}

void hal_set_vtor(uint32_t base)
{
    s_last_vtor = base;
}

void hal_set_msp(uint32_t msp)
{
    s_last_msp = msp;
}

void hal_branch_to(uint32_t pc)
{
    s_last_pc = pc;
    if (s_hook != 0) {
        s_hook(pc, false);
    }
    for (;;) {
    }
}

void hal_system_reset(void)
{
    s_reset_count++;
    if (s_hook != 0) {
        s_hook(0U, true);
    }
    for (;;) {
    }
}

void hal_dmb(void)
{
#if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile ("" ::: "memory");
#endif
}

void hal_isb(void)
{
#if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile ("" ::: "memory");
#endif
}

void hal_retention_prepare(void)
{
}

void sim_set_control_hook(sim_control_hook_t hook)
{
    s_hook = hook;
}

uint32_t sim_get_last_jump_pc(void)
{
    return s_last_pc;
}

uint32_t sim_get_last_vtor(void)
{
    return s_last_vtor;
}

uint32_t sim_get_last_msp(void)
{
    return s_last_msp;
}

uint32_t sim_get_reset_count(void)
{
    return s_reset_count;
}

uint32_t sim_get_irq_disable_count(void)
{
    return s_irq_disable_count;
}
