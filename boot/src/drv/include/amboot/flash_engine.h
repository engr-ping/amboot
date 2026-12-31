/*
 * amboot (auto mcu bootloader) - range-checked flash operations.
 */
#ifndef AMBOOT_FLASH_ENGINE_H
#define AMBOOT_FLASH_ENGINE_H

#include <stdint.h>

int flash_engine_erase(uint32_t addr, uint32_t len);
int flash_engine_program(uint32_t addr, const uint8_t *data, uint32_t len);
int flash_engine_read(uint32_t addr, uint8_t *buf, uint32_t len);
int flash_engine_verify(uint32_t addr, const uint8_t *data, uint32_t len);

int flash_engine_erase_app(uint32_t index);
int32_t flash_engine_erase_step(uint32_t index, uint32_t step);
int flash_engine_mark_app_valid(uint32_t index);

#endif /* AMBOOT_FLASH_ENGINE_H */
