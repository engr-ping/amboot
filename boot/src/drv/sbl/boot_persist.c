/*
 * amboot (auto mcu bootloader) - optional persistent BootManager mirror, SBL side (write).
 *
 * This module is disabled by default.  When enabled, the flash sector is
 * only written from the RAM SBL, never from the PBL normal boot path.
 */
#include "amboot/boot_persist.h"
#include "amboot/ambootcfg.h"
#include "hal/hal_flash.h"

bool boot_persist_save(uint32_t active_app_index, uint32_t attempt_count)
{
#if AMBOOT_PERSIST_ENABLED
    BootPersist_t image;
    uint32_t active = active_app_index;
    uint32_t count = attempt_count;
    bool saved = false;


    image.magic = AMBOOT_PERSIST_MAGIC;
    image.magic_inv = AMBOOT_PERSIST_MAGIC_INV;
    image.active_app_index = active;
    image.active_app_index_inv = ~active;
    image.attempt_count = count;
    image.attempt_count_inv = ~count;
    for (uint32_t i = 0U; i < sizeof(image.pad); i++) {
        image.pad[i] = 0U;
    }

    hal_flash_prepare();
    if (hal_flash_erase(AMBOOT_PERSIST_ADDR, AMBOOT_PERSIST_SIZE) == 0) {
        if (hal_flash_program(AMBOOT_PERSIST_ADDR,
                              (const uint8_t *)&image,
                              sizeof(image)) == 0) {
            saved = true;
        }
    }

    return saved;
#else
    (void)active_app_index;
    (void)attempt_count;
    return false;
#endif
}

bool boot_persist_erase(void)
{
#if AMBOOT_PERSIST_ENABLED
    return (hal_flash_erase(AMBOOT_PERSIST_ADDR, AMBOOT_PERSIST_SIZE) == 0);
#else
    return false;
#endif
}
