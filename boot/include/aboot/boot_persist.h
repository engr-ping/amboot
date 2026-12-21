/*
 * aboot - optional persistent BootManager mirror.
 *
 * The default design relies on SRAM retention.  Enabling this module adds a
 * copy in the reserved flash sector.  Saving is intentionally only performed
 * from the RAM SBL, where executing flash code is safe.
 */
#ifndef ABOOT_BOOT_PERSIST_H
#define ABOOT_BOOT_PERSIST_H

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
bool boot_persist_save(void);
bool boot_persist_erase(void);

#endif /* ABOOT_BOOT_PERSIST_H */
