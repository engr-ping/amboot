/*
 * amboot (auto mcu bootloader) - RAM SBL loader tests.
 */
#include "test_common.h"
#include "amboot/crc32.h"
#include "amboot/sbl_api.h"
#include "amboot/sbl_loader.h"
#include "hal/hal_memory.h"

#define IMG_LEN 64U
#define FN_THUMB(off) (AMBOOT_SBL_BASE + (off) + 1UL)

static void set_word(uint8_t *image, uint32_t idx, uint32_t value)
{
    test_put_le32(&image[idx * 4U], value);
}

/* Payload pattern followed by a valid SBL function table header. */
static void make_image(uint8_t *image, uint32_t len)
{
    uint32_t i;

    for (i = AMBOOT_SBL_API_WORDS * 4U; i < len; i++) {
        image[i] = (uint8_t)((i * 7U) ^ 0x5AU);
    }
    set_word(image, 0U, AMBOOT_SBL_API_MAGIC);
    set_word(image, 1U, AMBOOT_SBL_API_VERSION);
    set_word(image, 2U, len);
    set_word(image, 3U, 0U);
    for (i = SBL_API_IDX_INIT; i < AMBOOT_SBL_API_WORDS; i++) {
        set_word(image, i, FN_THUMB(0x30U));
    }
    set_word(image, SBL_API_IDX_PERSIST_SAVE, 0U);
    set_word(image, SBL_API_IDX_PERSIST_ERASE, 0U);
    set_word(image, SBL_API_IDX_CRC, crc32_compute(image, len));
}

static int load_image(const uint8_t *image, uint32_t len)
{
    TEST_CHECK(sbl_loader_begin(len) == 0);
    TEST_CHECK(sbl_loader_write(0U, image, 16U) == 0);
    TEST_CHECK(sbl_loader_write(16U, &image[16], len - 16U) == 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_READY);
    TEST_CHECK(sbl_loader_get_received() == len);
    return 0;
}

int main(void)
{
    uint8_t image[IMG_LEN];
    uint8_t ram_buf[IMG_LEN];
    uint32_t crc;

    sim_reset_all();
    make_image(image, sizeof(image));
    crc = crc32_compute(image, sizeof(image));

    /* Begin argument checks. */
    TEST_CHECK(sbl_loader_begin(0U) != 0);
    TEST_CHECK(sbl_loader_begin(7U) != 0);
    TEST_CHECK(sbl_loader_begin(AMBOOT_SBL_SIZE + 1U) != 0);

    /* Sequential write enforcement. */
    TEST_CHECK(sbl_loader_begin(sizeof(image)) == 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_RECEIVING);
    TEST_CHECK(sbl_loader_write(1U, image, 8U) != 0);
    TEST_CHECK(sbl_loader_write(0U, image, sizeof(image) + 1U) != 0);
    TEST_CHECK(sbl_loader_write(0U, image, 16U) == 0);
    TEST_CHECK(sbl_loader_write(8U, &image[8], 8U) != 0);
    TEST_CHECK(sbl_loader_validate(crc, true) != 0);
    TEST_CHECK(sbl_loader_write(16U, &image[16], sizeof(image) - 16U) == 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_READY);

    TEST_CHECK(hal_ram_read(AMBOOT_SBL_BASE, ram_buf, sizeof(image)) == 0);
    TEST_CHECK(memcmp(ram_buf, image, sizeof(image)) == 0);

    /* CRC and table validation.  LOADED is idempotent. */
    TEST_CHECK(sbl_loader_validate(crc ^ 1U, true) < 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_READY);
    TEST_CHECK(sbl_loader_validate(crc, true) == 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_LOADED);
    TEST_CHECK(sbl_loader_validate(0U, false) == 0);

    /* Writes are refused once the image is loaded. */
    TEST_CHECK(sbl_loader_write(0U, image, 8U) != 0);

    /* Bad table variants: each must fail validation. */
    {
        struct {
            uint32_t idx;
            uint32_t value;
        } bad[] = {
            { 0U, 0xDEADBEEFUL },                              /* magic */
            { 1U, AMBOOT_SBL_API_VERSION + 1U },                /* version */
            { 2U, IMG_LEN - 4U },                              /* image_size */
            { 4U, AMBOOT_SBL_BASE + 0x30UL },                   /* init: not Thumb */
            { 4U, FN_THUMB(0x20U) },                             /* inside header */
            { 11U, 0U },                                        /* missing F107 writer */
            { 5U, FN_THUMB(AMBOOT_SBL_SIZE) },                  /* erase: outside image */
            { 6U, 0U },                                        /* program: NULL required */
            { 8U, FN_THUMB(0x30U) + 0x10000UL },               /* mark: outside RAM window */
        };
        uint32_t t;

        for (t = 0U; t < sizeof(bad) / sizeof(bad[0]); t++) {
            make_image(image, sizeof(image));
            set_word(image, bad[t].idx, bad[t].value);
            set_word(image, SBL_API_IDX_CRC, 0U);
            set_word(image, SBL_API_IDX_CRC, crc32_compute(image, sizeof(image)));
            load_image(image, sizeof(image));
            TEST_CHECK(sbl_loader_validate(0U, false) != 0);
        }
    }

    /* Optional persistence entries may be NULL. */
    make_image(image, sizeof(image));
    load_image(image, sizeof(image));
    TEST_CHECK(sbl_loader_validate(0U, false) == 0);

    TEST_CHECK(sbl_loader_api() == &g_sbl_api);

    /* Init cannot be called before the image is validated. */
    sbl_loader_abort();
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_IDLE);
    TEST_CHECK(sbl_loader_get_received() == 0U);
    TEST_CHECK(sbl_loader_call_init() != 0);
    TEST_CHECK(sbl_loader_write(0U, image, 8U) != 0);

    /* RAM window checks: SRAM_L and SRAM_U validated separately. */
    TEST_CHECK(hal_ram_range_valid(0x1FFFFFFCUL, 4U));
    TEST_CHECK(!hal_ram_range_valid(0x1FFFFFFCUL, 8U));
    TEST_CHECK(hal_ram_range_valid(0x20000000UL, 4U));
    TEST_CHECK(!hal_ram_range_valid(0x20007FFCUL, 8U));
    TEST_CHECK(!hal_ram_range_valid(0x1FFF8000UL, 0U));
    TEST_CHECK(!hal_ram_range_valid(0x1FFF7FFCUL, 4U));

    (void)printf("test_sbl_loader OK\n");
    return 0;
}
