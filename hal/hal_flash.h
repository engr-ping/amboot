#ifndef HAL_FLASH_H
#define HAL_FLASH_H

#include <stdint.h>

int hal_flash_init(void);
int hal_flash_erase(uint32_t address, uint32_t size);
int hal_flash_write(uint32_t address, const uint8_t *data, uint32_t size);
int hal_flash_read(uint32_t address, uint8_t *data, uint32_t size);

#endif /* HAL_FLASH_H */
