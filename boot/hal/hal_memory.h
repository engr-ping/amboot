/*
 * amboot (auto mcu bootloader) HAL - RAM access used by the SBL loader and vector validation.
 */
#ifndef HAL_MEMORY_H
#define HAL_MEMORY_H

#include <stdint.h>
#include <stdbool.h>

int hal_ram_write(uint32_t addr, const uint8_t *data, uint32_t len);
int hal_ram_read(uint32_t addr, uint8_t *buf, uint32_t len);
bool hal_ram_range_valid(uint32_t addr, uint32_t len);

#endif /* HAL_MEMORY_H */
