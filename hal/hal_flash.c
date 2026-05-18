#include "hal/hal_flash.h"

__attribute__((weak)) int hal_flash_init(void)
{
    return 0;
}

__attribute__((weak)) int hal_flash_erase(uint32_t address, uint32_t size)
{
    (void)address;
    (void)size;
    return 0;
}

__attribute__((weak)) int hal_flash_write(uint32_t address, const uint8_t *data, uint32_t size)
{
    (void)address;
    (void)data;
    (void)size;
    return 0;
}

__attribute__((weak)) int hal_flash_read(uint32_t address, uint8_t *data, uint32_t size)
{
    (void)address;
    (void)data;
    (void)size;
    return 0;
}
