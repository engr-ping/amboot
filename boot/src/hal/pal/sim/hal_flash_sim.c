/*
 * amboot (auto mcu bootloader) - simulated flash.
 */
#include "hal/hal_flash.h"
#include "amboot/ambootcfg.h"
#include "sim_board.h"

static uint8_t g_flash[AMBOOT_FLASH_SIZE];
static bool s_initialized;
static uint32_t s_read_delay_ms;

static const hal_flash_info_t s_info = {
    AMBOOT_FLASH_BASE,
    AMBOOT_FLASH_SIZE,
    AMBOOT_FLASH_SECTOR_SIZE,
    AMBOOT_FLASH_WRITE_ALIGN
};

static bool sim_flash_range(uint32_t addr, uint32_t len)
{
    bool ok = false;

    if ((len > 0U) && ((addr - AMBOOT_FLASH_BASE) < AMBOOT_FLASH_SIZE)) {
        uint32_t offset = addr - AMBOOT_FLASH_BASE;
        if ((offset < AMBOOT_FLASH_SIZE) &&
            (len <= (AMBOOT_FLASH_SIZE - offset))) {
            ok = true;
        }
    }

    return ok;
}

int hal_flash_init(void)
{
    s_initialized = true;
    return 0;
}

int hal_flash_erase(uint32_t addr, uint32_t len)
{
    uint32_t i;

    if (!s_initialized || !sim_flash_range(addr, len)) {
        return -1;
    }

    for (i = 0U; i < len; i++) {
        g_flash[(addr - AMBOOT_FLASH_BASE) + i] = 0xFFU;
    }

    return 0;
}

int hal_flash_program(uint32_t addr, const uint8_t *data, uint32_t len)
{
    uint32_t i;

    if (!s_initialized || (data == 0) || !sim_flash_range(addr, len)) {
        return -1;
    }

    /* Flash can only clear bits (1 -> 0). */
    for (i = 0U; i < len; i++) {
        uint32_t offset = (addr - AMBOOT_FLASH_BASE) + i;
        g_flash[offset] &= data[i];
    }

    return 0;
}

int hal_flash_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint32_t i;

    if ((buf == 0) || !sim_flash_range(addr, len)) {
        return -1;
    }

    sim_time_advance(s_read_delay_ms);
    for (i = 0U; i < len; i++) {
        buf[i] = g_flash[(addr - AMBOOT_FLASH_BASE) + i];
    }

    return 0;
}

const hal_flash_info_t *hal_flash_info(void)
{
    return &s_info;
}

void hal_flash_prepare(void)
{
}

void sim_flash_reset(void)
{
    uint32_t i;

    for (i = 0U; i < AMBOOT_FLASH_SIZE; i++) {
        g_flash[i] = 0xFFU;
    }
    s_initialized = false;
    s_read_delay_ms = 0U;
}

void sim_flash_set_read_delay(uint32_t ms)
{
    s_read_delay_ms = ms;
}

void sim_flash_set(uint32_t addr, const uint8_t *data, uint32_t len)
{
    uint32_t i;

    if ((data != 0) && sim_flash_range(addr, len)) {
        for (i = 0U; i < len; i++) {
            g_flash[(addr - AMBOOT_FLASH_BASE) + i] = data[i];
        }
    }
}

const uint8_t *sim_flash_ptr(uint32_t addr)
{
    const uint8_t *ptr = 0;

    if ((addr - AMBOOT_FLASH_BASE) < AMBOOT_FLASH_SIZE) {
        ptr = &g_flash[addr - AMBOOT_FLASH_BASE];
    }

    return ptr;
}
