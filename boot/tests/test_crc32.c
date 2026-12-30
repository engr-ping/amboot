/*
 * amboot (auto mcu bootloader) - CRC32 tests.
 */
#include "test_common.h"
#include "amboot/crc32.h"

static int test_known_vector(void)
{
    static const uint8_t data[] = "123456789";

    TEST_CHECK(crc32_compute(data, 9U) == 0xCBF43926UL);
    TEST_CHECK(crc32_compute(data, 0U) == 0x00000000UL);
    return 0;
}

static int test_incremental(void)
{
    static const uint8_t data[] = "123456789";
    uint32_t crc = AMBOOT_CRC32_INIT;

    crc = crc32_update(crc, &data[0], 4U);
    crc = crc32_update(crc, &data[4], 5U);
    TEST_CHECK(crc32_final(crc) == 0xCBF43926UL);
    return 0;
}

int main(void)
{
    if (test_known_vector() != 0) {
        return 1;
    }
    if (test_incremental() != 0) {
        return 1;
    }
    (void)printf("test_crc32 OK\n");
    return 0;
}
