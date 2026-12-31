/*
 * amboot (auto mcu bootloader) - simulated RAM window.
 */
#include "hal/hal_memory.h"
#include "amboot/ambootcfg.h"
#include "sim_board.h"

#define SIM_RAM_BASE  AMBOOT_RAM_L_BASE
#define SIM_RAM_SIZE  (AMBOOT_RAM_L_SIZE + AMBOOT_RAM_U_SIZE)

static uint8_t g_ram[SIM_RAM_SIZE];

static bool sim_ram_range_check(uint32_t addr, uint32_t len)
{
    bool ok = false;

    if (len > 0U) {
        if ((addr >= AMBOOT_RAM_L_BASE) &&
            (addr < (AMBOOT_RAM_L_BASE + AMBOOT_RAM_L_SIZE)) &&
            (len <= ((AMBOOT_RAM_L_BASE + AMBOOT_RAM_L_SIZE) - addr))) {
            ok = true;
        } else if ((addr >= AMBOOT_RAM_U_BASE) &&
                   (addr < (AMBOOT_RAM_U_BASE + AMBOOT_RAM_U_SIZE)) &&
                   (len <= ((AMBOOT_RAM_U_BASE + AMBOOT_RAM_U_SIZE) - addr))) {
            ok = true;
        } else {
            /* Range outside RAM or crossing the SRAM_L/SRAM_U boundary. */
        }
    }

    return ok;
}

static bool sim_ram_range(uint32_t addr, uint32_t len)
{
    bool ok = false;

    if (sim_ram_range_check(addr, len) && (addr >= SIM_RAM_BASE)) {
        uint32_t offset = addr - SIM_RAM_BASE;
        if ((offset < SIM_RAM_SIZE) && (len <= (SIM_RAM_SIZE - offset))) {
            ok = true;
        }
    }

    return ok;
}

int hal_ram_write(uint32_t addr, const uint8_t *data, uint32_t len)
{
    uint32_t i;

    if ((data == 0) || !sim_ram_range(addr, len)) {
        return -1;
    }

    for (i = 0U; i < len; i++) {
        g_ram[(addr - SIM_RAM_BASE) + i] = data[i];
    }

    return 0;
}

int hal_ram_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint32_t i;

    if ((buf == 0) || !sim_ram_range(addr, len)) {
        return -1;
    }

    for (i = 0U; i < len; i++) {
        buf[i] = g_ram[(addr - SIM_RAM_BASE) + i];
    }

    return 0;
}

bool hal_ram_range_valid(uint32_t addr, uint32_t len)
{
    return sim_ram_range(addr, len);
}

void sim_ram_reset(void)
{
    uint32_t i;

    for (i = 0U; i < SIM_RAM_SIZE; i++) {
        g_ram[i] = 0U;
    }
}

void sim_ram_set(uint32_t addr, const uint8_t *data, uint32_t len)
{
    (void)hal_ram_write(addr, data, len);
}

const uint8_t *sim_ram_ptr(uint32_t addr)
{
    const uint8_t *ptr = 0;

    if (addr >= SIM_RAM_BASE) {
        uint32_t offset = addr - SIM_RAM_BASE;
        if (offset < SIM_RAM_SIZE) {
            ptr = &g_ram[offset];
        }
    }

    return ptr;
}
