#ifndef HAL_MEMORY_H
#define HAL_MEMORY_H

#include <stdint.h>

typedef struct {
    uint32_t flash_base;
    uint32_t flash_size;
    uint32_t ram_base;
    uint32_t ram_size;
    uint32_t sector_size;
    uint32_t bootloader_size;
    uint32_t app_base;
    uint32_t app_max_size;
} hal_memory_map_t;

const hal_memory_map_t *hal_memory_get_map(void);

#endif /* HAL_MEMORY_H */
