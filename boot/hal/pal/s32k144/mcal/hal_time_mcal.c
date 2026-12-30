/*
 * amboot (auto mcu bootloader) - S32K144 millisecond time base (flash mode only).
 *
 * Built on the RTD OsIf SysTick implementation (OsIf_Timer_System_Internal_*).
 * SysTick runs from the core clock with TICKINT=0: polled, no interrupt.
 * Reload is 0xFFFFFF, so the counter wraps about every 349 ms at 48 MHz;
 * hal_time_get_ms() must be called at least that often.  This module is the
 * only writer of s_ms.
 *
 * The OsIf dispatcher (OsIf_Init / OsIf_GetElapsed(OSIF_COUNTER_SYSTEM)) is
 * not used: OSIF_USE_SYSTEM_TIMER is STD_OFF in this project's OsIf_Cfg.h
 * and changing it would alter the timeouts of every RTD driver.  Hence there
 * is no OsIf_Init ordering dependency.
 */
#include <stdint.h>
#include "hal/hal_time.h"
#include "amboot/ambootcfg.h"
#include "OsIf_Timer_System_Internal_Systick.h"

#define HAL_TIME_TICKS_PER_MS   (AMBOOT_CPU_CLOCK_HZ / 1000UL)

static uint32_t s_ref_ticks;       /* SysTick reference, advanced by GetElapsed */
static uint32_t s_residual_ticks;  /* ticks not yet forming a whole millisecond */
static uint32_t s_ms;

void hal_time_init(void)
{
    OsIf_Timer_System_Internal_Init(AMBOOT_CPU_CLOCK_HZ);
    s_ref_ticks = OsIf_Timer_System_Internal_GetCounter();
    s_residual_ticks = 0U;
    s_ms = 0U;
}

uint32_t hal_time_get_ticks(void)
{
    return OsIf_Timer_System_Internal_GetCounter();
}

uint32_t hal_time_get_ms(void)
{
    s_residual_ticks += OsIf_Timer_System_Internal_GetElapsed(&s_ref_ticks);
    while (s_residual_ticks >= HAL_TIME_TICKS_PER_MS) {
        s_residual_ticks -= HAL_TIME_TICKS_PER_MS;
        s_ms++;
    }
    return s_ms;
}

/* Core debug/DWT registers (Cortex-M4 private peripheral bus, not a chip
 * peripheral).  Used only by hal_busy_delay_ms(). */
#define HAL_DWT_CTRL       (*(volatile uint32_t *)0xE0001000UL)
#define HAL_DWT_CYCCNT     (*(volatile uint32_t *)0xE0001004UL)
#define HAL_DEMCR          (*(volatile uint32_t *)0xE000EDFCUL)
#define HAL_DEMCR_TRCENA   (1UL << 24)
#define HAL_DWT_CYCCNTENA  (1UL << 0)

void hal_busy_delay_ms(uint32_t ms)
{
    uint32_t cycles = (AMBOOT_BOOT_RESET_CLOCK_HZ / 1000UL) * ms;
    uint32_t start;

    HAL_DEMCR |= HAL_DEMCR_TRCENA;
    HAL_DWT_CTRL |= HAL_DWT_CYCCNTENA;
    start = HAL_DWT_CYCCNT;
    while ((HAL_DWT_CYCCNT - start) < cycles) {
    }
}

void hal_time_delay_ms(uint32_t ms)
{
    uint32_t start = hal_time_get_ms();

    while ((hal_time_get_ms() - start) < ms) {
    }
}
