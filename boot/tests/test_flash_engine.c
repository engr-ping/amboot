/*
 * aboot - flash engine range, alignment, CRC and magic phrase tests.
 */
#include "test_common.h"
#include "aboot/boot_table.h"
#include "aboot/crc32.h"
#include "aboot/flash_engine.h"
#include "hal/hal_flash.h"

static void fill_flash(uint32_t addr, uint32_t len, uint8_t value)
{
    uint8_t chunk[64];
    uint32_t offset = 0U;
    uint32_t i;

    for (i = 0U; i < sizeof(chunk); i++) {
        chunk[i] = value;
    }
    while (offset < len) {
        uint32_t n = len - offset;

        if (n > sizeof(chunk)) {
            n = sizeof(chunk);
        }
        sim_flash_set(addr + offset, chunk, n);
        offset += n;
    }
}

static bool flash_is_value(uint32_t addr, uint32_t len, uint8_t value)
{
    const uint8_t *ptr = sim_flash_ptr(addr);
    uint32_t i;
    bool ok = true;

    if (ptr == 0) {
        return false;
    }
    for (i = 0U; i < len; i++) {
        if (ptr[i] != value) {
            ok = false;
            break;
        }
    }
    return ok;
}

int main(void)
{
    const BootTableEntry_t *app0;
    const BootTableEntry_t *app1;
    uint8_t data[16];
    uint8_t read_buf[16];
    uint32_t crc = 0U;
    uint32_t i;

    sim_reset_all();
    sim_flash_reset();
    TEST_CHECK(hal_flash_init() == 0);
    TEST_CHECK(boot_table_is_valid());
    app0 = boot_table_get(0U);
    app1 = boot_table_get(1U);
    TEST_CHECK(app0 != 0 && app1 != 0);

    for (i = 0U; i < sizeof(data); i++) {
        data[i] = (uint8_t)(0x10U + i);
    }

    /* Erase only the selected slot; PBL, other slots and persist untouched. */
    fill_flash(ABOOT_FLASH_BASE, ABOOT_FLASH_SIZE, 0xA5U);
    TEST_CHECK(flash_engine_erase_app(0U) == 0);
    TEST_CHECK(flash_is_value(app0->base_addr, app0->size, 0xFFU));
    TEST_CHECK(flash_is_value(ABOOT_PBL_BASE, ABOOT_PBL_SIZE, 0xA5U));
    TEST_CHECK(flash_is_value(app1->base_addr, app1->size, 0xA5U));
    TEST_CHECK(flash_is_value(ABOOT_PERSIST_ADDR, ABOOT_PERSIST_SIZE, 0xA5U));

    /* Protected regions are rejected. */
    TEST_CHECK(flash_engine_erase(ABOOT_PBL_BASE, ABOOT_FLASH_SECTOR_SIZE) != 0);
    TEST_CHECK(flash_engine_erase(ABOOT_PERSIST_ADDR,
                                  ABOOT_PERSIST_SIZE) != 0);
    TEST_CHECK(flash_engine_erase(app0->base_addr + app0->size -
                                  ABOOT_FLASH_SECTOR_SIZE,
                                  ABOOT_FLASH_SECTOR_SIZE * 2U) != 0);
    TEST_CHECK(flash_engine_erase(app0->base_addr, 0U) != 0);

    /* Partial erase rounds up/down within the slot. */
    fill_flash(app0->base_addr, app0->size, 0xA5U);
    TEST_CHECK(flash_engine_erase(app0->base_addr + 0x10U, 0x20U) == 0);
    TEST_CHECK(flash_is_value(app0->base_addr,
                              ABOOT_FLASH_SECTOR_SIZE, 0xFFU));
    TEST_CHECK(flash_is_value(app0->base_addr + ABOOT_FLASH_SECTOR_SIZE,
                              ABOOT_FLASH_SECTOR_SIZE, 0xA5U));

    /* Programming requires 8-byte alignment of address and length. */
    TEST_CHECK(flash_engine_erase_app(0U) == 0);
    TEST_CHECK(flash_engine_program(app0->base_addr + 1U, data, 8U) != 0);
    TEST_CHECK(flash_engine_program(app0->base_addr, data, 7U) != 0);
    TEST_CHECK(flash_engine_program(app0->base_addr, data, 12U) != 0);
    TEST_CHECK(flash_engine_program(ABOOT_PBL_BASE, data, 8U) != 0);
    TEST_CHECK(flash_engine_program(ABOOT_PERSIST_ADDR, data, 8U) != 0);
    TEST_CHECK(flash_engine_program(app0->base_addr + app0->size - 4U,
                                    data, 8U) != 0);
    TEST_CHECK(flash_engine_program(app0->base_addr, data, 16U) == 0);

    TEST_CHECK(flash_engine_read(app0->base_addr, read_buf, 16U) == 0);
    TEST_CHECK(memcmp(read_buf, data, 16U) == 0);
    TEST_CHECK(flash_engine_verify(app0->base_addr, data, 16U) == 0);
    data[3] ^= 0x01U;
    TEST_CHECK(flash_engine_verify(app0->base_addr, data, 16U) != 0);
    data[3] ^= 0x01U;

    TEST_CHECK(flash_engine_crc(app0->base_addr, 16U, &crc) == 0);
    TEST_CHECK(crc == crc32_compute(data, 16U));

    /* Valid magic phrase at slot_end-8: {0xFFFFFFFF, magic}. */
    TEST_CHECK(flash_engine_erase_app(0U) == 0);
    TEST_CHECK(flash_engine_mark_app_valid(0U) == 0);
    TEST_CHECK(flash_engine_read(app0->base_addr + app0->size - 8U,
                                 read_buf, 8U) == 0);
    TEST_CHECK(test_get_le32(&read_buf[0]) == 0xFFFFFFFFUL);
    TEST_CHECK(test_get_le32(&read_buf[4]) == ABOOT_APP_VALID_MAGIC);
    TEST_CHECK(test_app_signature_valid(0U));
    TEST_CHECK(!test_app_vector_valid(0U)); /* vectors not installed yet */
    test_install_app(0U);
    TEST_CHECK(test_app_signature_valid(0U));
    TEST_CHECK(test_app_vector_valid(0U));
    TEST_CHECK(flash_engine_mark_app_valid(ABOOT_BOOT_TABLE_MAX_ENTRIES) != 0);

    (void)printf("test_flash_engine OK\n");
    return 0;
}
