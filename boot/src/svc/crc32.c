/*
 * amboot (auto mcu bootloader) - software CRC32.
 *
 * Bitwise implementation: small code size, no 1 KB lookup table.  The
 * polynomial is the reflected IEEE 802.3 polynomial 0xEDB88320.
 */
#include "amboot/crc32.h"

#define CRC32_POLY_REFLECTED  0xEDB88320UL
#define CRC32_BITS_PER_BYTE   8U

uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len)
{
    uint32_t work = crc;
    uint32_t i;
    uint32_t bit;

    if (data == 0) {
        return work;
    }

    for (i = 0U; i < len; i++) {
        work ^= (uint32_t)data[i];
        for (bit = 0U; bit < CRC32_BITS_PER_BYTE; bit++) {
            if ((work & 1UL) != 0UL) {
                work = (work >> 1U) ^ CRC32_POLY_REFLECTED;
            } else {
                work = work >> 1U;
            }
        }
    }

    return work;
}

uint32_t crc32_final(uint32_t crc)
{
    return crc ^ 0xFFFFFFFFUL;
}

uint32_t crc32_compute(const uint8_t *data, uint32_t len)
{
    return crc32_final(crc32_update(AMBOOT_CRC32_INIT, data, len));
}
