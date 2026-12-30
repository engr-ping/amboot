/*
 * amboot (auto mcu bootloader) - SBL boot table tests.
 */
#include "test_common.h"
#include "amboot/boot_table.h"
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
    TEST_CHECK(table->magic == AMBOOT_BOOT_TABLE_MAGIC);
    TEST_CHECK(table->version == AMBOOT_BOOT_TABLE_VERSION);
    TEST_CHECK(boot_table_count() == AMBOOT_APP_COUNT);

    entry = boot_table_get(0U);
    TEST_CHECK(entry != 0);
    TEST_CHECK(entry->base_addr == AMBOOT_APP0_BASE);
    TEST_CHECK(entry->size == AMBOOT_APP0_SIZE);
    TEST_CHECK(entry->valid_magic == AMBOOT_APP_VALID_MAGIC);
    TEST_CHECK(entry->enabled != 0U);
    TEST_CHECK(boot_table_get(AMBOOT_APP_COUNT) == 0);
    TEST_CHECK(boot_table_get(AMBOOT_BOOT_TABLE_MAX_ENTRIES) == 0);

    TEST_CHECK(boot_table_find_by_address(AMBOOT_APP1_BASE, 8U, &index));
    TEST_CHECK(index == 1U);
    TEST_CHECK(boot_table_find_by_address(AMBOOT_APP2_BASE +
                                          AMBOOT_APP2_SIZE - 8U,
                                          8U, &index));
    TEST_CHECK(index == 2U);
    TEST_CHECK(!boot_table_find_by_address(AMBOOT_APP2_BASE +
                                           AMBOOT_APP2_SIZE - 4U,
                                           8U, &index));
    TEST_CHECK(!boot_table_find_by_address(AMBOOT_PBL_BASE, 8U, &index));
    TEST_CHECK(!boot_table_find_by_address(AMBOOT_PERSIST_ADDR, 8U, &index));
    TEST_CHECK(!boot_table_find_by_address(AMBOOT_APP0_BASE, 0U, &index));

    (void)printf("test_boot_table OK\n");
    return 0;
}
