/*
 * aboot - range-checked flash operations.
 */
#ifndef ABOOT_FLASH_ENGINE_H
#define ABOOT_FLASH_ENGINE_H

#include <stdint.h>

int flash_engine_erase(uint32_t addr, uint32_t len);
int flash_engine_program(uint32_t addr, const uint8_t *data, uint32_t len);
int flash_engine_read(uint32_t addr, uint8_t *buf, uint32_t len);
int flash_engine_verify(uint32_t addr, const uint8_t *data, uint32_t len);
int flash_engine_crc(uint32_t addr, uint32_t len, uint32_t *crc_out);

int flash_engine_erase_app(uint32_t index);
int flash_engine_mark_app_valid(uint32_t index);

#endif /* ABOOT_FLASH_ENGINE_H */
