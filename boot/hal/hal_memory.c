#include "hal/hal_memory.h"

static const hal_memory_map_t weak_memory = {
    .flash_base      = 0x00000000u,
    .flash_size      = 0x00080000u,
    .ram_base        = 0x1FFF0000u,
    .ram_size        = 0x00010000u,
    .sector_size     = 4096u,
    .bootloader_size = 0x00008000u,
    .app_base        = 0x00008000u,
    .app_max_size    = 0x00078000u,
};

__attribute__((weak))
const hal_memory_map_t *hal_memory_get_map(void)
{
    return &weak_memory;
}
