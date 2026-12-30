/*
 * amboot (auto mcu bootloader) - optional persistent BootManager mirror.
 *
 * The default design relies on SRAM retention.  Enabling this module adds a
 * copy in the reserved flash sector.  Saving is intentionally only performed
 * from the RAM SBL, where executing flash code is safe.
 */
#ifndef AMBOOT_BOOT_PERSIST_H
#define AMBOOT_BOOT_PERSIST_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t magic;
    uint32_t magic_inv;
    uint32_t active_app_index;
    uint32_t active_app_index_inv;
    uint32_t attempt_count;
    uint32_t attempt_count_inv;
    uint8_t  pad[8];
} BootPersist_t;

bool boot_persist_is_valid(void);
bool boot_persist_load(void);
/* Saves the given BootManager state to the persistent sector (SBL only). */
bool boot_persist_save(uint32_t active_app_index, uint32_t attempt_count);
bool boot_persist_erase(void);

#endif /* AMBOOT_BOOT_PERSIST_H */
