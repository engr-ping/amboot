#ifndef FLASH_ENGINE_H
#define FLASH_ENGINE_H

#include <stdint.h>

int flash_engine_erase(uint32_t address, uint32_t size);
int flash_engine_write(uint32_t address, const uint8_t *data, uint32_t size);
int flash_engine_verify(uint32_t address, const uint8_t *data, uint32_t size);

#endif /* FLASH_ENGINE_H */
