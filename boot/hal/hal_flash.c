#include "hal/hal_flash.h"

/* Stub — overridden by port implementation */
__attribute__((weak)) int hal_flash_init(void) { return 0; }
__attribute__((weak)) int hal_flash_deinit(void) { return 0; }
__attribute__((weak)) int hal_flash_unlock(void) { return 0; }
__attribute__((weak)) int hal_flash_lock(void) { return 0; }
__attribute__((weak)) int hal_flash_erase(uint32_t address, uint32_t size) { (void)address; (void)size; return 0; }
__attribute__((weak)) int hal_flash_write(uint32_t address, const uint8_t *data, uint32_t size) { (void)address; (void)data; (void)size; return 0; }
__attribute__((weak)) int hal_flash_read(uint32_t address, uint8_t *data, uint32_t size) { (void)address; (void)data; (void)size; return 0; }
__attribute__((weak)) uint32_t hal_flash_get_sector_size(void) { return 4096u; }
__attribute__((weak)) void hal_flash_get_info(uint32_t *base, uint32_t *size, uint32_t *sector_size)
{ if (base) *base = 0x00000000u; if (size) *size = 0x00080000u; if (sector_size) *sector_size = 4096u; }
