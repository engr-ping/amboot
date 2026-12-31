/*
 * amboot (auto mcu bootloader) - software CRC32 HAL implementation shared by all platforms.
 */
#include "hal/hal_crc.h"
#include "amboot/crc32.h"

uint32_t hal_crc32(const uint8_t *data, uint32_t len)
{
    return crc32_compute(data, len);
}
