/*
 * amboot (auto mcu bootloader) - software CRC32 (IEEE 802.3).
 */
#ifndef AMBOOT_CRC32_H
#define AMBOOT_CRC32_H

#include <stdint.h>

#define AMBOOT_CRC32_INIT  0xFFFFFFFFUL

uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len);
uint32_t crc32_final(uint32_t crc);
uint32_t crc32_compute(const uint8_t *data, uint32_t len);

#endif /* AMBOOT_CRC32_H */
