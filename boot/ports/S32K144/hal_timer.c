#include "hal/hal_timer.h"
#include <stdint.h>

/*============================================================
 *  S32K144 LPTMR (Low-Power Timer) HAL for bootloader
 *
 *  Uses LPTMR0 with 1 kHz LPO clock for 1 ms tick
 *  LPTMR0 base: 0x40040000
 *============================================================*/

#define REG32(addr) (*(volatile uint32_t *)(addr))

/* LPTMR0 registers */
#define LPTMR0_BASE         (0x40040000UL)
#define LPTMR0_CSR          REG32(LPTMR0_BASE + 0x000UL)
#define LPTMR0_PSR          REG32(LPTMR0_BASE + 0x004UL)
#define LPTMR0_CMR          REG32(LPTMR0_BASE + 0x008UL)
#define LPTMR0_CNR          REG32(LPTMR0_BASE + 0x00CUL)

/* CSR bits */
#define CSR_TEN             (1UL << 0)   /* Timer Enable */
#define CSR_TMS             (1UL << 1)   /* Timer Mode Select (0=counter) */
#define CSR_TFC             (1UL << 2)   /* Timer Free-Running Counter */
#define CSR_TPP             (1UL << 3)   /* Timer Pin Polarity */
#define CSR_TPS             (1UL << 4)   /* Timer Pin Select */
#define CSR_TIE             (1UL << 6)   /* Timer Interrupt Enable */
#define CSR_TCF             (1UL << 7)   /* Timer Compare Flag */

/* PSR bits */
#define PSR_PRESCALE_SHIFT  (3U)
#define PSR_PRESCALE_MASK   (0x7UL << PSR_PRESCALE_SHIFT)
#define PSR_PCS_SHIFT       (0U)
#define PSR_PCS_MASK        (0x3UL << PSR_PCS_SHIFT)

/* PCC for LPTMR0 */
#define PCC_LPTMR0_ADDR     (0x4006501CUL)
#define PCC_CGC             (1UL << 31UL)
#define PCC_LPTMR0          REG32(PCC_LPTMR0_ADDR)

static volatile uint32_t s_tick_ms;

void LPTMR0_IRQHandler(void)
{
    /* Clear TCF */
    LPTMR0_CSR = LPTMR0_CSR | CSR_TCF;
    s_tick_ms++;
}

int hal_timer_init(void)
{
    s_tick_ms = 0;

    /* Enable clock to LPTMR0 */
    PCC_LPTMR0 |= PCC_CGC;

    /* Disable timer first */
    LPTMR0_CSR = 0;

    /* Use LPO clock (128 kHz), prescaler /128 => 1 kHz tick */
    /* PCS = 1 (LPO clock), PRESCALE = 11 (divide by 128) */
    LPTMR0_PSR = (1UL << PSR_PCS_SHIFT) | (11UL << PSR_PRESCALE_SHIFT);

    /* Compare value: 0 (free-running, count up) */
    LPTMR0_CMR = 0xFFFFU;

    /* Enable timer, free-running mode */
    LPTMR0_CSR = CSR_TEN | CSR_TFC;

    return 0;
}

uint32_t hal_timer_get_ms(void)
{
    return s_tick_ms;
}

void hal_timer_delay_ms(uint32_t ms)
{
    uint32_t start = hal_timer_get_ms();
    while ((hal_timer_get_ms() - start) < ms) {
        /* spin */
    }
}

int hal_timer_deinit(void)
{
    /* Disable LPTMR0 */
    LPTMR0_CSR = 0;
    return 0;
}
