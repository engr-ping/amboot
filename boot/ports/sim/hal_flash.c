#include "hal/hal_flash.h"
#include <string.h>
#include <stdlib.h>

#define SIM_FLASH_SIZE  0x00080000u   /* 512 KB simulated flash */

static uint8_t sim_flash[SIM_FLASH_SIZE];
static int sim_flash_inited = 0;

int hal_flash_init(void)
{
    if (!sim_flash_inited) {
        memset(sim_flash, 0xFFu, sizeof(sim_flash));
        sim_flash_inited = 1;
    }
    return 0;
}

int hal_flash_deinit(void)
{
    return 0;
}

int hal_flash_unlock(void)
{
    return 0;
}

int hal_flash_lock(void)
{
    return 0;
}

int hal_flash_erase(uint32_t address, uint32_t size)
{
    if (address + size > SIM_FLASH_SIZE) return -1;
    memset(&sim_flash[address], 0xFFu, size);
    return 0;
}

int hal_flash_write(uint32_t address, const uint8_t *data, uint32_t size)
{
    if (address + size > SIM_FLASH_SIZE) return -1;
    for (uint32_t i = 0; i < size; i++) {
        sim_flash[address + i] &= data[i];
    }
    return 0;
}

int hal_flash_read(uint32_t address, uint8_t *data, uint32_t size)
{
    if (address + size > SIM_FLASH_SIZE) return -1;
    memcpy(data, &sim_flash[address], size);
    return 0;
}

uint32_t hal_flash_get_sector_size(void)
{
    return 4096u;
}

void hal_flash_get_info(uint32_t *base, uint32_t *size, uint32_t *sector_size)
{
    if (base)        *base        = 0x00000000u;
    if (size)        *size        = SIM_FLASH_SIZE;
    if (sector_size) *sector_size = 4096u;
}
