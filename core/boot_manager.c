#include <stdint.h>
#include "core/boot_manager.h"
#include "core/crc.h"
#include "hal/hal_flash.h"
#include "hal/hal_timer.h"
#include "config/bootloader_config.h"
#include "config/flash_layout.h"

static void jump_to_app(uint32_t sp, uint32_t pc)
{
    (void)sp;
    (void)pc;
    /* TODO: architecture-specific inline asm for real target */
}

void bl_init(void)
{
    hal_timer_init();
    hal_flash_init();
}

boot_mode_t bl_check_mode(void)
{
    /* If app is valid, boot to app; otherwise stay in bootloader */
    if (bl_app_is_valid()) {
        return BOOT_MODE_APP;
    }
    return BOOT_MODE_BL;
}

uint8_t bl_app_is_valid(void)
{
    /*
     * Flash layout at end of app region:
     *   [app code/data ...] [CRC32-4B] [MAGIC-4B]
     *   ^                  ^            ^
     *   BL_APP_BASE        CRC_ADDR     BL_APP_FLAG_ADDR
     */
    const uint32_t *flag = (const uint32_t *)(uintptr_t)BL_APP_FLAG_ADDR;
    if (*flag != BL_APP_MAGIC) {
        return 0;
    }

    uint32_t crc_region_size = BL_APP_MAX_SIZE - 8u; /* exclude CRC + magic */
    const uint8_t *app_start = (const uint8_t *)(uintptr_t)BL_APP_BASE;
    uint32_t calc_crc = crc32(app_start, crc_region_size);

    const uint32_t *stored_crc = (const uint32_t *)(uintptr_t)(BL_APP_BASE + crc_region_size);
    return (calc_crc == *stored_crc) ? 1u : 0u;
}

void bl_jump_to_app(void)
{
    const uint32_t *app_vector = (const uint32_t *)BL_APP_BASE;
    uint32_t sp = app_vector[0];
    uint32_t pc = app_vector[1];
    jump_to_app(sp, pc);
}

void bl_reset(void)
{
    /* TODO: NVIC_SystemReset() or watchdog reset */
}
