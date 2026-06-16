#include <stdint.h>
#include "core/boot_manager.h"
#include "core/crc.h"
#include "hal/hal_can.h"
#include "hal/hal_flash.h"
#include "hal/hal_timer.h"
#include "hal/hal_system.h"
#include "config/bootloader_config.h"
#include "config/flash_layout.h"

/* Boot flag in last word of RAM — preserved across soft reset on S32K144 */
#define BOOT_FLAG_ADDR   (*(volatile uint32_t *)0x1FFFFFFCu)
#define BOOT_FLAG_MAGIC  (0xDEADBEEFu)

static void jump_to_app(uint32_t sp, uint32_t pc)
{
    __asm__ volatile (
        "   cpsid   i           \n"  /* Disable interrupts */
        "   msr     msp, %[sp]  \n"  /* Set Main Stack Pointer */
        "   dsb                  \n"  /* Data synchronization barrier */
        "   isb                  \n"  /* Instruction synchronization barrier */
        "   bx      %[pc]       \n"  /* Branch to app reset handler */
        :
        : [sp] "r" (sp), [pc] "r" (pc)
        : "memory"
    );
}

void bl_init(void)
{
    hal_timer_init();
    hal_flash_init();
}

boot_mode_t bl_check_mode(void)
{
    /* Check RAM boot flag first — if set, always jump to app */
    if (BOOT_FLAG_ADDR == BOOT_FLAG_MAGIC) {
        /* Clear flag so next reset doesn't re-enter app immediately */
        BOOT_FLAG_ADDR = 0x00000000u;
        if (bl_app_is_valid()) {
            return BOOT_MODE_APP;
        }
    }

    /* No flag — check if app is valid (first boot or watchdog) */
    if (bl_app_is_valid()) {
        return BOOT_MODE_APP;
    }

    return BOOT_MODE_BL;
}

uint8_t bl_app_is_valid(void)
{
    const uint32_t *flag = (const uint32_t *)(uintptr_t)BL_APP_FLAG_ADDR;
    if (*flag != BL_APP_MAGIC) {
        return 0;
    }

    /*
     * TODO: Enable CRC check when app build pipeline computes CRC.
     * For now, magic match is sufficient to consider app valid.
     *
    uint32_t crc_region_size = BL_APP_MAX_SIZE - 8u;
    const uint8_t *app_start = (const uint8_t *)(uintptr_t)BL_APP_BASE;
    uint32_t calc_crc = crc32(app_start, crc_region_size);
    const uint32_t *stored_crc = (const uint32_t *)(uintptr_t)(BL_APP_BASE + crc_region_size);
    return (calc_crc == *stored_crc) ? 1u : 0u;
    */
    return 1u;
}

void bl_jump_to_app(void)
{
    /* Deinit peripherals to give clean state to app */
    hal_can_deinit();
    hal_timer_deinit();

    /* Flush RAM and pipeline before jump */
    __asm__ volatile ("dsb" ::: "memory");
    __asm__ volatile ("isb" ::: "memory");

    const uint32_t *app_vector = (const uint32_t *)BL_APP_BASE;
    uint32_t sp = app_vector[0];
    uint32_t pc = app_vector[1];
    jump_to_app(sp, pc);
}

void bl_reset(void)
{
    hal_system_reset();
}
