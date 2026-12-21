/*
 * aboot - S32K144 watchdog PAL (flash mode only).
 */
#include <stdbool.h>
#include "hal/hal_wdog.h"
#include "aboot/aboot_config.h"
#include "s32k144_regs.h"

#define S32K144_WDOG_WAIT_LOOPS 100000UL

static bool s_wdog_enabled;

static bool wdog_wait_unlocked(bool unlocked)
{
    uint32_t loops = 0U;
    bool ok = false;

    while (loops < S32K144_WDOG_WAIT_LOOPS) {
        bool is_unlocked =
            ((S32K144_WDOG->CS & S32K144_WDOG_CS_ULK_MASK) != 0U);

        if (is_unlocked == unlocked) {
            ok = true;
            break;
        }
        loops++;
    }
    return ok;
}

static bool wdog_wait_rcs(void)
{
    uint32_t loops = 0U;
    bool ok = false;

    while (loops < S32K144_WDOG_WAIT_LOOPS) {
        if ((S32K144_WDOG->CS & S32K144_WDOG_CS_RCS_MASK) != 0U) {
            ok = true;
            break;
        }
        loops++;
    }
    return ok;
}

static bool wdog_unlock(void)
{
    S32K144_WDOG->CNT = S32K144_WDOG_UNLOCK_VALUE;
    (void)S32K144_WDOG->CNT;
    return wdog_wait_unlocked(true);
}

void hal_wdog_init(void)
{
    s_wdog_enabled = false;

    /* If already enabled, leave the configuration alone and just track it. */
    if ((S32K144_WDOG->CS & S32K144_WDOG_CS_EN_MASK) != 0U) {
        s_wdog_enabled = true;
        return;
    }

    if (!wdog_unlock()) {
        return;
    }

#if ABOOT_WDOG_ENABLE
    {
        uint32_t cs = S32K144_WDOG_CS_CMD32EN_MASK |
                      S32K144_WDOG_CS_CLK_LPO |
                      S32K144_WDOG_CS_UPDATE_MASK |
                      S32K144_WDOG_CS_EN_MASK;

        S32K144_WDOG->CS = cs;
        S32K144_WDOG->TOVAL = S32K144_WDOG_ENABLED_TOVAL;
        S32K144_WDOG->WIN = 0U;
        (void)wdog_wait_unlocked(false);
        (void)wdog_wait_rcs();
        s_wdog_enabled = true;
        S32K144_WDOG->CNT = S32K144_WDOG_REFRESH_VALUE;
    }
#else
    S32K144_WDOG->CS = S32K144_WDOG_CS_DISABLE_VALUE;
    S32K144_WDOG->TOVAL = S32K144_WDOG_DEFAULT_TOVAL;
    S32K144_WDOG->WIN = 0U;
    S32K144_WDOG->CNT = S32K144_WDOG_REFRESH_VALUE;
    (void)wdog_wait_rcs();
    s_wdog_enabled = false;
#endif
}

void hal_wdog_feed(void)
{
    if (s_wdog_enabled) {
        S32K144_WDOG->CNT = S32K144_WDOG_REFRESH_VALUE;
    }
}
