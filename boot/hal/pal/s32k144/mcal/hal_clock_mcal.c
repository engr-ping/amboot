/*
 * amboot (auto mcu bootloader) PAL - S32K144 clock tree through the AUTOSAR MCAL Mcu driver
 * (RTD 3.0.0).
 *
 * Called only from the PBL flash-mode entry point.  The clock setting and
 * mode are the generated configuration in boot/hal/s32ds/Can_S32K144/generate:
 * McuClockSettingConfig_0 (SOSC 8 MHz -> SPLL -> core/bus 48 MHz) and
 * McuModeSettingConf_0.  The call order follows the RTD example main().
 */
#include <stdbool.h>
#include "hal/hal_clock.h"
#include "amboot/ambootcfg.h"
#include "Mcu.h"

/* Bounded wait for the System PLL lock. */
#define AMBOOT_MCAL_PLL_LOCK_LOOPS        1000000UL

#if (MCU_NO_PLL == STD_OFF)
static bool mcal_wait_pll_locked(void)
{
    uint32_t loops = 0U;

    while (loops < AMBOOT_MCAL_PLL_LOCK_LOOPS) {
        if (Mcu_GetPllStatus() == MCU_PLL_LOCKED) {
            return true;
        }
        loops++;
    }
    return false;
}
#endif /* (MCU_NO_PLL == STD_OFF) */

void hal_clock_init(void)
{
#if (MCU_PRECOMPILE_SUPPORT == STD_ON)
    Mcu_Init(NULL_PTR);
#else
    Mcu_Init(&Mcu_Config);
#endif /* (MCU_PRECOMPILE_SUPPORT == STD_ON) */

    (void)Mcu_InitClock(McuClockSettingConfig_0);

#if (MCU_NO_PLL == STD_OFF)
    /* Never switch the system clock to an unlocked PLL. */
    if (mcal_wait_pll_locked()) {
        (void)Mcu_DistributePllClock();
    }
#endif /* (MCU_NO_PLL == STD_OFF) */

    Mcu_SetMode(McuModeSettingConf_0);
}

uint32_t hal_clock_get_cpu_hz(void)
{
    return AMBOOT_CPU_CLOCK_HZ;
}

uint32_t hal_clock_get_bus_hz(void)
{
    return AMBOOT_BUS_CLOCK_HZ;
}
