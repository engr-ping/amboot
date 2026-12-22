/*
 * aboot - SBL boot table data and lookup (SBL-only).
 *
 * The entries below are the flash segments the SBL can erase/program.  This
 * table is deliberately independent of the PBL application descriptor table:
 * the PBL does not link this file, does not parse these entries, and does
 * not need to be modified when the SBL flashing layout changes.
 */
#include "aboot/boot_table.h"
#include "aboot/aboot_config.h"
#include "hal/hal_flash.h"

static const BootTable_t s_boot_table = {
    ABOOT_BOOT_TABLE_MAGIC,
    ABOOT_BOOT_TABLE_VERSION,
    3U,
    0U,
    {
        /* APP0: highest priority */
        { 0x0000C000UL, 0x00028000UL, ABOOT_APP_VALID_MAGIC, 1U },
        /* APP1 */
        { 0x00034000UL, 0x00028000UL, ABOOT_APP_VALID_MAGIC, 1U },
        /* APP2 */
        { 0x0005C000UL, 0x00023000UL, ABOOT_APP_VALID_MAGIC, 1U },
        { 0U, 0U, 0U, 0U },
        { 0U, 0U, 0U, 0U },
        { 0U, 0U, 0U, 0U },
        { 0U, 0U, 0U, 0U },
        { 0U, 0U, 0U, 0U }
    }
};

static bool boot_table_header_valid(const BootTable_t *table)
{
    return ((table != 0) &&
            (table->magic == ABOOT_BOOT_TABLE_MAGIC) &&
            (table->version == ABOOT_BOOT_TABLE_VERSION) &&
            (table->entry_count > 0U) &&
            (table->entry_count <= ABOOT_BOOT_TABLE_MAX_ENTRIES));
}

static bool boot_table_entry_range_valid(const BootTableEntry_t *entry,
                                         const hal_flash_info_t *info)
{
    const uint32_t persist_start = ABOOT_PERSIST_ADDR;
    const uint32_t persist_end = ABOOT_PERSIST_ADDR + ABOOT_PERSIST_SIZE;
    const uint32_t pbl_end = ABOOT_PBL_BASE + ABOOT_PBL_SIZE;
    const uint32_t flash_end = info->base + info->size;
    uint32_t entry_end;
    bool ok = false;

    if ((entry != 0) && (info != 0) && (info->sector_size != 0U)) {
        if ((entry->size == 0U) ||
            ((entry->base_addr % info->sector_size) != 0U) ||
            ((entry->size % info->sector_size) != 0U) ||
            (entry->valid_magic != ABOOT_APP_VALID_MAGIC)) {
            return false;
        }
        if ((entry->base_addr < info->base) ||
            (entry->base_addr >= flash_end) ||
            (entry->size > (flash_end - entry->base_addr))) {
            return false;
        }
        if (entry->base_addr < pbl_end) {
            return false;
        }
        entry_end = entry->base_addr + entry->size;
        if ((entry->base_addr < persist_end) &&
            (entry_end > persist_start)) {
            return false;
        }
        ok = true;
    }
    return ok;
}

const BootTable_t *boot_table_get_instance(void)
{
    return &s_boot_table;
}

bool boot_table_is_valid(void)
{
    const BootTable_t *table = boot_table_get_instance();
    const hal_flash_info_t *info = hal_flash_info();
    uint32_t i;
    uint32_t j;
    bool ok = false;

    if (boot_table_header_valid(table) && (info != 0)) {
        ok = true;
        for (i = 0U; (i < table->entry_count) && ok; i++) {
            const BootTableEntry_t *entry = &table->entries[i];

            if (entry->enabled == 0U) {
                continue;
            }
            if (!boot_table_entry_range_valid(entry, info)) {
                ok = false;
                break;
            }
            for (j = 0U; j < i; j++) {
                const BootTableEntry_t *other = &table->entries[j];

                if ((other->enabled != 0U) &&
                    (entry->base_addr <
                     (other->base_addr + other->size)) &&
                    (other->base_addr <
                     (entry->base_addr + entry->size))) {
                    ok = false;
                    break;
                }
            }
        }
    }
    return ok;
}

uint32_t boot_table_count(void)
{
    uint32_t count = 0U;
    const BootTable_t *table = boot_table_get_instance();

    if (boot_table_is_valid()) {
        count = table->entry_count;
    }
    return count;
}

const BootTableEntry_t *boot_table_get(uint32_t index)
{
    const BootTable_t *table = boot_table_get_instance();
    const BootTableEntry_t *entry = 0;

    if (boot_table_header_valid(table) && (index < table->entry_count)) {
        if (table->entries[index].enabled != 0U) {
            entry = &table->entries[index];
        }
    }
    return entry;
}

bool boot_table_find_by_address(uint32_t addr,
                                uint32_t len,
                                uint32_t *index)
{
    const BootTable_t *table = boot_table_get_instance();
    bool found = false;

    if ((index != 0) && (len > 0U) && boot_table_header_valid(table)) {
        uint32_t i;

        for (i = 0U; i < table->entry_count; i++) {
            const BootTableEntry_t *entry = &table->entries[i];
            uint32_t offset;

            if ((entry->enabled == 0U) || (addr < entry->base_addr)) {
                continue;
            }
            offset = addr - entry->base_addr;
            if ((offset < entry->size) &&
                (len <= (entry->size - offset))) {
                *index = i;
                found = true;
                break;
            }
        }
    }
    return found;
}
