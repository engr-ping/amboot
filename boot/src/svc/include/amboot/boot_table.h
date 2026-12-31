/*
 * amboot (auto mcu bootloader) - SBL boot table.
 *
 * The boot table describes the flash segments that the SBL is allowed to
 * erase/program (application slots).  It lives in the RAM SBL image only;
 * the PBL does not include, parse or depend on this table.  Changing the
 * flashed segment layout therefore only requires updating the SBL boot table
 * and rebuilding the SBL image.
 */
#ifndef AMBOOT_BOOT_TABLE_H
#define AMBOOT_BOOT_TABLE_H

#include <stdint.h>
#include <stdbool.h>
#include "amboot/sbl_api.h"

#define AMBOOT_BOOT_TABLE_MAGIC        0x42543031UL /* "BT01" */
#define AMBOOT_BOOT_TABLE_VERSION      1U

typedef struct {
    uint32_t base_addr;      /* segment start, 4 KB aligned */
    uint32_t size;           /* segment size, 4 KB aligned */
    uint32_t valid_magic;    /* valid magic at segment_end - 4 */
    uint32_t enabled;        /* 1 = segment may be flashed */
} BootTableEntry_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t entry_count;
    uint32_t reserved;
    BootTableEntry_t entries[AMBOOT_BOOT_TABLE_MAX_ENTRIES];
} BootTable_t;

const BootTable_t *boot_table_get_instance(void);
bool boot_table_is_valid(void);
uint32_t boot_table_count(void);
const BootTableEntry_t *boot_table_get(uint32_t index);
bool boot_table_find_by_address(uint32_t addr,
                                uint32_t len,
                                uint32_t *index);

#endif /* AMBOOT_BOOT_TABLE_H */
