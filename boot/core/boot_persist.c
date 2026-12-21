/*
 * aboot - optional persistent BootManager mirror.
 *
 * This module is disabled by default.  When enabled, the flash sector is
 * only written from the RAM SBL (or another RAM-resident flash routine),
 * never from the normal boot path.
 */
#include "aboot/boot_persist.h"
#include "aboot/aboot_config.h"
#include "aboot/boot_manager.h"
#include "hal/hal_flash.h"

#if ABOOT_PERSIST_ENABLED
static bool boot_persist_pair_valid(uint32_t value, uint32_t inverse)
{
    return ((value ^ inverse) == 0xFFFFFFFFUL);
}
#endif

bool boot_persist_is_valid(void)
{
#if ABOOT_PERSIST_ENABLED
    BootPersist_t image;
    bool valid = false;

    if (hal_flash_read(ABOOT_PERSIST_ADDR, (uint8_t *)&image, sizeof(image)) == 0) {
        if ((image.magic == ABOOT_PERSIST_MAGIC) &&
            (image.magic_inv == ABOOT_PERSIST_MAGIC_INV) &&
            boot_persist_pair_valid(image.active_app_index,
                                    image.active_app_index_inv) &&
            boot_persist_pair_valid(image.attempt_count,
                                    image.attempt_count_inv) &&
            ((image.active_app_index < ABOOT_APP_COUNT) ||
             (image.active_app_index == ABOOT_BOOT_MGR_INVALID_APP)) &&
            (image.attempt_count <= ABOOT_BOOT_MAX_ATTEMPTS)) {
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
#if ABOOT_PERSIST_ENABLED
    BootPersist_t image;
    bool loaded = false;

    if (boot_persist_is_valid() &&
        (hal_flash_read(ABOOT_PERSIST_ADDR, (uint8_t *)&image, sizeof(image)) == 0)) {
        boot_mgr_init();
        (void)boot_mgr_set_active_app(image.active_app_index);
        (void)boot_mgr_set_attempt_count(image.attempt_count);
        (void)boot_mgr_set_upgrade_request(ABOOT_BOOT_REQ_NONE);
        loaded = true;
    }

    return loaded;
#else
    return false;
#endif
}

bool boot_persist_save(void)
{
#if ABOOT_PERSIST_ENABLED
    BootPersist_t image;
    uint32_t active = ABOOT_BOOT_MGR_INVALID_APP;
    uint32_t count = 0U;
    bool saved = false;

    if (!boot_mgr_get_active_app(&active) ||
        !boot_mgr_get_attempt_count(&count)) {
        return false;
    }

    image.magic = ABOOT_PERSIST_MAGIC;
    image.magic_inv = ABOOT_PERSIST_MAGIC_INV;
    image.active_app_index = active;
    image.active_app_index_inv = ~active;
    image.attempt_count = count;
    image.attempt_count_inv = ~count;
    for (uint32_t i = 0U; i < sizeof(image.pad); i++) {
        image.pad[i] = 0U;
    }

    hal_flash_prepare();
    if (hal_flash_erase(ABOOT_PERSIST_ADDR, ABOOT_PERSIST_SIZE) == 0) {
        if (hal_flash_program(ABOOT_PERSIST_ADDR,
                              (const uint8_t *)&image,
                              sizeof(image)) == 0) {
            saved = true;
        }
    }

    return saved;
#else
    return false;
#endif
}

bool boot_persist_erase(void)
{
#if ABOOT_PERSIST_ENABLED
    return (hal_flash_erase(ABOOT_PERSIST_ADDR, ABOOT_PERSIST_SIZE) == 0);
#else
    return false;
#endif
}
