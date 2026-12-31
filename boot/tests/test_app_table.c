/*
 * amboot (auto mcu bootloader) - application table and candidate selection tests.
 */
#include "test_common.h"
#include "amboot/boot_manager.h"
#include "hal/hal_flash.h"
#include "hal/hal_memory.h"

static int test_descriptor_table(void)
{
    const AppDescriptor_t *desc;

    sim_reset_all();
    sim_flash_reset();
    TEST_CHECK(hal_flash_init() == 0);
    TEST_CHECK(app_table_init());
    TEST_CHECK(app_table_count() == AMBOOT_APP_COUNT);
    TEST_CHECK(app_table_count() == 3U);

    desc = app_table_get(0U);
    TEST_CHECK(desc != 0);
    TEST_CHECK(desc->base_addr == AMBOOT_APP0_BASE);
    TEST_CHECK(desc->size >= 0x1000UL);
    TEST_CHECK(app_table_get(AMBOOT_APP_COUNT) == 0);
    return 0;
}

static int test_priority_and_validity(void)
{
    uint32_t index = 99U;
    uint32_t count = 99U;

    sim_reset_all();
    sim_flash_reset();
    TEST_CHECK(hal_flash_init() == 0);
    TEST_CHECK(app_table_init());
    bm_init();
    app_table_reset_exhausted();

    /* Nothing valid. */
    TEST_CHECK(app_select_candidate(&index, &count) < 0);
    TEST_CHECK(!app_is_valid(0U));

    test_install_app(0U);
    test_install_app(1U);
    test_install_app(2U);

    TEST_CHECK(app_signature_valid(0U));
    TEST_CHECK(app_vector_valid(0U));
    TEST_CHECK(app_is_valid(0U));

    /* Priority: lowest index first. */
    TEST_CHECK(app_select_candidate(&index, &count) == 0);
    TEST_CHECK(index == 0U);
    TEST_CHECK(count == 0U);

    /* Exhausting slot 0 falls through to slot 1. */
    app_mark_exhausted(0U);
    TEST_CHECK(app_is_exhausted(0U));
    TEST_CHECK(app_select_candidate(&index, &count) == 1);
    TEST_CHECK(index == 1U);
    TEST_CHECK(count == 0U);

    app_clear_exhausted(0U);
    TEST_CHECK(app_select_candidate(&index, &count) == 0);

    /* Invalid signature skips the slot. */
    test_remove_app_signature(0U);
    TEST_CHECK(app_select_candidate(&index, &count) == 1);
    TEST_CHECK(index == 1U);

    /* Restore signature but make vector table PC out of the slot. */
    test_install_app(0U);
    {
        uint8_t vectors[8];
        const AppDescriptor_t *desc = app_table_get(0U);

        test_put_le32(&vectors[0], 0x20008000UL);
        test_put_le32(&vectors[4], desc->base_addr + desc->size);
        sim_flash_set(desc->base_addr, vectors, sizeof(vectors));
    }
    TEST_CHECK(app_signature_valid(0U));
    TEST_CHECK(!app_vector_valid(0U));
    TEST_CHECK(!app_is_valid(0U));
    TEST_CHECK(app_select_candidate(&index, &count) == 1);

    /* Vector MSP alignment/range checks. */
    test_install_app(0U);
    {
        uint8_t vectors[8];
        const AppDescriptor_t *desc = app_table_get(0U);

        test_put_le32(&vectors[0], 0x20008004UL);
        test_put_le32(&vectors[4], desc->base_addr + 0x101UL);
        sim_flash_set(desc->base_addr, vectors, sizeof(vectors));
    }
    TEST_CHECK(!app_vector_valid(0U));

    /* MSP inside the shared BootManager reservation is rejected. */
    test_install_app(0U);
    {
        uint8_t vectors[8];
        const AppDescriptor_t *desc = app_table_get(0U);

        test_put_le32(&vectors[0], AMBOOT_BM_ADDR + 8U);
        test_put_le32(&vectors[4], desc->base_addr + 0x101UL);
        sim_flash_set(desc->base_addr, vectors, sizeof(vectors));
    }
    TEST_CHECK(!app_vector_valid(0U));

    test_install_app(0U);
    {
        uint8_t vectors[8];
        const AppDescriptor_t *desc = app_table_get(0U);

        test_put_le32(&vectors[0], 0x20008000UL);
        test_put_le32(&vectors[4], desc->base_addr + 0x100UL);
        sim_flash_set(desc->base_addr, vectors, sizeof(vectors));
    }
    TEST_CHECK(!app_vector_valid(0U));

    /* Address lookup boundaries. */
    {
        const AppDescriptor_t *desc = app_table_get(2U);
        uint32_t found = 99U;

        TEST_CHECK(app_find_by_address(desc->base_addr, 8U, &found));
        TEST_CHECK(found == 2U);
        TEST_CHECK(app_find_by_address(desc->base_addr + desc->size - 8U,
                                       8U, &found));
        TEST_CHECK(found == 2U);
        TEST_CHECK(!app_find_by_address(desc->base_addr + desc->size - 4U,
                                        8U, &found));
        TEST_CHECK(!app_find_by_address(AMBOOT_PBL_BASE, 8U, &found));
        TEST_CHECK(!app_find_by_address(AMBOOT_PERSIST_ADDR, 8U, &found));
        TEST_CHECK(!app_find_by_address(desc->base_addr, 0U, &found));
    }

    return 0;
}

int main(void)
{
    if (test_descriptor_table() != 0) {
        return 1;
    }
    if (test_priority_and_validity() != 0) {
        return 1;
    }
    (void)printf("test_app_table OK\n");
    return 0;
}
