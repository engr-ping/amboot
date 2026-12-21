/*
 * aboot - SBL boot table tests.
 */
#include "test_common.h"
#include "aboot/boot_table.h"
#include "hal/hal_flash.h"

int main(void)
{
    const BootTable_t *table;
    const BootTableEntry_t *entry;
    uint32_t index = 99U;

    sim_reset_all();
    sim_flash_reset();
    TEST_CHECK(hal_flash_init() == 0);

    TEST_CHECK(boot_table_is_valid());
    table = boot_table_get_instance();
    TEST_CHECK(table != 0);
    TEST_CHECK(table->magic == ABOOT_BOOT_TABLE_MAGIC);
    TEST_CHECK(table->version == ABOOT_BOOT_TABLE_VERSION);
    TEST_CHECK(boot_table_count() == ABOOT_APP_COUNT);

    entry = boot_table_get(0U);
    TEST_CHECK(entry != 0);
    TEST_CHECK(entry->base_addr == ABOOT_APP0_BASE);
    TEST_CHECK(entry->size == ABOOT_APP0_SIZE);
    TEST_CHECK(entry->valid_magic == ABOOT_APP_VALID_MAGIC);
    TEST_CHECK(entry->enabled != 0U);
    TEST_CHECK(boot_table_get(ABOOT_APP_COUNT) == 0);
    TEST_CHECK(boot_table_get(ABOOT_BOOT_TABLE_MAX_ENTRIES) == 0);

    TEST_CHECK(boot_table_find_by_address(ABOOT_APP1_BASE, 8U, &index));
    TEST_CHECK(index == 1U);
    TEST_CHECK(boot_table_find_by_address(ABOOT_APP2_BASE +
                                          ABOOT_APP2_SIZE - 8U,
                                          8U, &index));
    TEST_CHECK(index == 2U);
    TEST_CHECK(!boot_table_find_by_address(ABOOT_APP2_BASE +
                                           ABOOT_APP2_SIZE - 4U,
                                           8U, &index));
    TEST_CHECK(!boot_table_find_by_address(ABOOT_PBL_BASE, 8U, &index));
    TEST_CHECK(!boot_table_find_by_address(ABOOT_PERSIST_ADDR, 8U, &index));
    TEST_CHECK(!boot_table_find_by_address(ABOOT_APP0_BASE, 0U, &index));

    (void)printf("test_boot_table OK\n");
    return 0;
}
