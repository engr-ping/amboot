#include "hal/hal_memory.h"
#include "config/bootloader_config.h"

static const hal_memory_map_t s32k144_memory = {
    .flash_base      = BL_FLASH_BASE,
    .flash_size      = CHIP_FLASH_SIZE,
    .ram_base        = CHIP_RAM_BASE,
    .ram_size        = CHIP_RAM_SIZE,
    .sector_size     = CHIP_SECTOR_SIZE,
    .bootloader_size = CHIP_BL_SIZE,
    .app_base        = BL_APP_BASE,
    .app_max_size    = BL_APP_MAX_SIZE,
};

const hal_memory_map_t *hal_memory_get_map(void)
{
    return &s32k144_memory;
}
