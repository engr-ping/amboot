/*
 * amboot (auto mcu bootloader) - S32K144 RAM access and range validation.
 */
#include "hal/hal_memory.h"
#include "hal/hal_flash.h"
#include "amboot/ambootcfg.h"

static bool s32k144_region_valid(uint32_t addr,
                                 uint32_t len,
                                 uint32_t base,
                                 uint32_t size)
{
    bool ok = false;

    if ((len > 0U) && (addr >= base) && (addr < (base + size)) &&
        (len <= ((base + size) - addr))) {
        ok = true;
    }
    return ok;
}

/* Read-only PBL path. The FTFC driver is linked only into the RAM SBL. */
const hal_flash_info_t *hal_flash_info(void)
{
    static const hal_flash_info_t info = {
        AMBOOT_FLASH_BASE, AMBOOT_FLASH_SIZE, AMBOOT_FLASH_SECTOR_SIZE, AMBOOT_FLASH_WRITE_ALIGN
    };
    return &info;
}

int hal_flash_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    const volatile uint8_t *src = (const volatile uint8_t *)(uintptr_t)addr;
    uint32_t i;
    if ((buf == 0) || !s32k144_region_valid(addr, len, AMBOOT_FLASH_BASE, AMBOOT_FLASH_SIZE)) {
        return -1;
    }
    for (i = 0U; i < len; i++) {
        buf[i] = src[i];
    }
    return 0;
}

bool hal_ram_range_valid(uint32_t addr, uint32_t len)
{
    bool ok;

    /* SRAM_L and SRAM_U are distinct physical blocks; reject a range that
     * crosses the boundary. */
    ok = s32k144_region_valid(addr, len,
                              AMBOOT_RAM_L_BASE, AMBOOT_RAM_L_SIZE);
    if (!ok) {
        ok = s32k144_region_valid(addr, len,
                                  AMBOOT_RAM_U_BASE, AMBOOT_RAM_U_SIZE);
    }
    return ok;
}

int hal_ram_write(uint32_t addr, const uint8_t *data, uint32_t len)
{
    volatile uint8_t *dst;
    uint32_t i;
    int result = -1;

    if ((data != 0) && hal_ram_range_valid(addr, len)) {
        dst = (volatile uint8_t *)(uintptr_t)addr;
        for (i = 0U; i < len; i++) {
            dst[i] = data[i];
        }
        result = 0;
    }
    return result;
}

int hal_ram_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    const volatile uint8_t *src;
    uint32_t i;
    int result = -1;

    if ((buf != 0) && hal_ram_range_valid(addr, len)) {
        src = (const volatile uint8_t *)(uintptr_t)addr;
        for (i = 0U; i < len; i++) {
            buf[i] = src[i];
        }
        result = 0;
    }
    return result;
}
