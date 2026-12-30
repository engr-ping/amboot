/*
 * amboot (auto mcu bootloader) HAL - CRC32 (IEEE 802.3, reflected, polynomial 0xEDB88320).
 */
#ifndef HAL_CRC_H
#define HAL_CRC_H

#include <stdint.h>

uint32_t hal_crc32(const uint8_t *data, uint32_t len);

#endif /* HAL_CRC_H */
