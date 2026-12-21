/*
 * aboot - S32K144 RAM access and range validation.
 */
#include "hal/hal_memory.h"
#include "aboot/aboot_config.h"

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

bool hal_ram_range_valid(uint32_t addr, uint32_t len)
{
    bool ok;

    /* SRAM_L and SRAM_U are distinct physical blocks; reject a range that
     * crosses the boundary. */
    ok = s32k144_region_valid(addr, len,
                              ABOOT_RAM_L_BASE, ABOOT_RAM_L_SIZE);
    if (!ok) {
        ok = s32k144_region_valid(addr, len,
                                  ABOOT_RAM_U_BASE, ABOOT_RAM_U_SIZE);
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
