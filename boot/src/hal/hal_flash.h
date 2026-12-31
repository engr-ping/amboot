/*
 * amboot (auto mcu bootloader) HAL - non-volatile memory.
 */
#ifndef HAL_FLASH_H
#define HAL_FLASH_H

#include <stdint.h>

typedef struct {
    uint32_t base;
    uint32_t size;
    uint32_t sector_size;
    uint32_t write_align;
} hal_flash_info_t;

int hal_flash_init(void);
int hal_flash_erase(uint32_t addr, uint32_t len);
int hal_flash_program(uint32_t addr, const uint8_t *data, uint32_t len);
int hal_flash_read(uint32_t addr, uint8_t *buf, uint32_t len);
const hal_flash_info_t *hal_flash_info(void);

/* Optional platform hook invoked immediately before an erase/program
 * operation.  S32K144 uses it to disable flash prefetch. */
void hal_flash_prepare(void);

#endif /* HAL_FLASH_H */
