/*
 * amboot (auto mcu bootloader) - optional persistent BootManager mirror, PBL side (read-only).
 *
 * The PBL only validates and loads the persistent sector.  Erasing and
 * programming it is an SBL responsibility (sbl/boot_persist.c).
 */
#include "amboot/boot_persist.h"
#include "amboot/ambootcfg.h"
#include "amboot/amboot_app.h"
#include "amboot/app_table.h"
#include "amboot/boot_manager.h"
#include "hal/hal_flash.h"

#if AMBOOT_PERSIST_ENABLED
static bool boot_persist_pair_valid(uint32_t value, uint32_t inverse)
{
    return ((value ^ inverse) == 0xFFFFFFFFUL);
}
#endif

bool boot_persist_is_valid(void)
{
#if AMBOOT_PERSIST_ENABLED
    BootPersist_t image;
    bool valid = false;

    if (hal_flash_read(AMBOOT_PERSIST_ADDR, (uint8_t *)&image, sizeof(image)) == 0) {
        if ((image.magic == AMBOOT_PERSIST_MAGIC) &&
            (image.magic_inv == AMBOOT_PERSIST_MAGIC_INV) &&
            boot_persist_pair_valid(image.active_app_index,
                                    image.active_app_index_inv) &&
            boot_persist_pair_valid(image.attempt_count,
                                    image.attempt_count_inv) &&
            ((image.active_app_index < AMBOOT_APP_COUNT) ||
             (image.active_app_index == AMBOOT_BM_INVALID_APP)) &&
            (image.attempt_count <= AMBOOT_BOOT_MAX_ATTEMPTS)) {
            valid = true;
        }
    }

    return valid;
#else
    return false;
#endif
}

bool boot_persist_load(void)
{
#if AMBOOT_PERSIST_ENABLED
    BootPersist_t image;
    bool loaded = false;

    if (boot_persist_is_valid() &&
        (hal_flash_read(AMBOOT_PERSIST_ADDR, (uint8_t *)&image, sizeof(image)) == 0)) {
        bm_init();
        (void)app_state_set_active_app(image.active_app_index);
        (void)app_state_set_attempt_count(image.attempt_count);
        (void)amboot_boot_set_upgrade_request(AMBOOT_BOOT_REQ_NONE);
        loaded = true;
    }

    return loaded;
#else
    return false;
#endif
}
