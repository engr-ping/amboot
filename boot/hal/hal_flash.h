#ifndef HAL_FLASH_H
#define HAL_FLASH_H

#include <stdint.h>

int hal_flash_init(void);
int hal_flash_deinit(void);
int hal_flash_unlock(void);
int hal_flash_lock(void);
int hal_flash_erase(uint32_t address, uint32_t size);
int hal_flash_write(uint32_t address, const uint8_t *data, uint32_t size);
int hal_flash_read(uint32_t address, uint8_t *data, uint32_t size);
uint32_t hal_flash_get_sector_size(void);
void hal_flash_get_info(uint32_t *base, uint32_t *size, uint32_t *sector_size);

#endif /* HAL_FLASH_H */
