/*
 * amboot (auto mcu bootloader) - S32K144 watchdog.
 *
 * The watchdog is enabled out of reset.  hal_wdog_disable() turns it off on
 * PBL entry; hal_wdog_init() disables it (AMBOOT_WDOG_ENABLE=0) or configures
 * it (AMBOOT_WDOG_ENABLE=1).  Access is through the device header WDOG_Type
 * (IP_WDOG).
 */
#include <stdbool.h>
#include <stdint.h>
#include "hal/hal_wdog.h"
#include "amboot/ambootcfg.h"
#include "S32K144_WDOG.h"

#define HAL_WDOG_WAIT_LOOPS          100000UL
#define HAL_WDOG_UNLOCK_VALUE        0xD928C520UL
#define HAL_WDOG_REFRESH_VALUE       0xB480A602UL
/* CMD32EN | CLK=LPO | UPDATE, EN=0 (RCS bit is read-only, ignored on write) */
#define HAL_WDOG_CS_DISABLE_VALUE    0x00002520UL
#define HAL_WDOG_DEFAULT_TOVAL       0x00000400UL
#define HAL_WDOG_ENABLED_TOVAL       0x0000EA60UL /* 60000 LPO cycles */

static bool s_wdog_enabled;

static bool wdog_wait_unlocked(bool unlocked)
{
    uint32_t loops = 0U;
    bool ok = false;

    while (loops < HAL_WDOG_WAIT_LOOPS) {
        bool is_unlocked = ((IP_WDOG->CS & WDOG_CS_ULK_MASK) != 0U);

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

    while (loops < HAL_WDOG_WAIT_LOOPS) {
        if ((IP_WDOG->CS & WDOG_CS_RCS_MASK) != 0U) {
            ok = true;
            break;
        }
        loops++;
    }
    return ok;
}

static bool wdog_unlock(void)
{
    IP_WDOG->CNT = HAL_WDOG_UNLOCK_VALUE;
    (void)IP_WDOG->CNT;
    return wdog_wait_unlocked(true);
}

static void wdog_disable_config(void)
{
    if (!wdog_unlock()) {
        return;
    }

    IP_WDOG->CS = HAL_WDOG_CS_DISABLE_VALUE;
    IP_WDOG->TOVAL = HAL_WDOG_DEFAULT_TOVAL;
    IP_WDOG->WIN = 0U;
    IP_WDOG->CNT = HAL_WDOG_REFRESH_VALUE;
    (void)wdog_wait_rcs();
    s_wdog_enabled = false;
}

/* Called first on PBL entry: the reset-default watchdog would otherwise reset the MCU during the boot window. */
void hal_wdog_disable(void)
{
    wdog_disable_config();
}

void hal_wdog_init(void)
{
    s_wdog_enabled = false;

#if AMBOOT_WDOG_ENABLE
    /* If already enabled, leave the configuration alone and just track it. */
    if ((IP_WDOG->CS & WDOG_CS_EN_MASK) != 0U) {
        s_wdog_enabled = true;
        return;
    }

    if (!wdog_unlock()) {
        return;
    }

    {
        uint32_t cs = WDOG_CS_CMD32EN_MASK |
                      WDOG_CS_CLK(1U) |
                      WDOG_CS_UPDATE_MASK |
                      WDOG_CS_EN_MASK;

        IP_WDOG->CS = cs;
        IP_WDOG->TOVAL = HAL_WDOG_ENABLED_TOVAL;
        IP_WDOG->WIN = 0U;
        (void)wdog_wait_unlocked(false);
        (void)wdog_wait_rcs();
        s_wdog_enabled = true;
        IP_WDOG->CNT = HAL_WDOG_REFRESH_VALUE;
    }
#else
    /* Disabled by configuration; also clears the reset-default enable bit. */
    wdog_disable_config();
#endif
}

void hal_wdog_feed(void)
{
    if (s_wdog_enabled) {
        IP_WDOG->CNT = HAL_WDOG_REFRESH_VALUE;
    }
}
