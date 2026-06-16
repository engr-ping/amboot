#include "hal/hal_system.h"
#include <stdint.h>

/* AIRCR for system reset */
#define SCB_AIRCR        (*(volatile uint32_t *)0xE000ED0Cu)
#define AIRCR_VECTKEY    (0x05FAu << 16u)
#define AIRCR_SYSRESETREQ (1u << 2u)

#define NVIC_ISER(n)     (*(volatile uint32_t *)(0xE000E100u + ((n) * 4u)))
#define NVIC_ICER(n)     (*(volatile uint32_t *)(0xE000E180u + ((n) * 4u)))

/* WDOG registers */
#define WDOG_CS          (*(volatile uint16_t *)0x40064000u)
#define WDOG_CNT         (*(volatile uint16_t *)0x40064002u)

void hal_system_reset(void)
{
    __asm__ volatile ("dsb" ::: "memory");
    SCB_AIRCR = AIRCR_VECTKEY | AIRCR_SYSRESETREQ;
    __asm__ volatile ("dsb" ::: "memory");
    while (1) { }
}

void hal_system_disable_irq(void)
{
    __asm__ volatile ("cpsid i" ::: "memory");
}

void hal_system_enable_irq(void)
{
    __asm__ volatile ("cpsie i" ::: "memory");
}

void hal_system_disable_wdog(void)
{
    WDOG_CNT = 0x20C3u;
    WDOG_CNT = 0x28D9u;
    WDOG_CS  = 0u;
    __asm__ volatile ("dsb" ::: "memory");
}
