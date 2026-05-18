#ifndef CRC_H
#define CRC_H

#include <stdint.h>

uint32_t crc32(const uint8_t *data, uint32_t length);
uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t length);

#endif /* CRC_H */
