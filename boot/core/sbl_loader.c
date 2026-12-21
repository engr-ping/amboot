/*
 * aboot - RAM SBL loader.
 *
 * The PBL receives the SBL image over UDS and writes it directly into the
 * SRAM_L execution window.  No flash staging is used.  The image is linked
 * at ABOOT_SBL_BASE and starts with a Cortex-M vector table.
 */
#include "aboot/sbl_loader.h"
#include "aboot/aboot_config.h"
#include "aboot/crc32.h"
#include "hal/hal_memory.h"
#include "hal/hal_system.h"

typedef struct {
    uint32_t base;
    uint32_t size;
    uint32_t received;
    uint32_t crc;
    sbl_loader_state_t state;
} sbl_loader_context_t;

static sbl_loader_context_t s_loader;

int sbl_loader_begin(uint32_t size)
{
    int result = -1;

    if ((size >= 8U) && (size <= ABOOT_SBL_SIZE)) {
        s_loader.base = ABOOT_SBL_BASE;
        s_loader.size = size;
        s_loader.received = 0U;
        s_loader.crc = ABOOT_CRC32_INIT;
        s_loader.state = SBL_LOADER_RECEIVING;
        result = 0;
    }

    return result;
}

int sbl_loader_write(uint32_t offset, const uint8_t *data, uint32_t len)
{
    int result = -1;

    if ((s_loader.state == SBL_LOADER_RECEIVING) &&
        (data != 0) &&
        (len > 0U) &&
        (offset == s_loader.received) &&
        (offset < s_loader.size) &&
        (len <= (s_loader.size - offset))) {
        if (hal_ram_write(s_loader.base + offset, data, len) == 0) {
            s_loader.crc = crc32_update(s_loader.crc, data, len);
            s_loader.received += len;
            if (s_loader.received == s_loader.size) {
                s_loader.state = SBL_LOADER_READY;
            }
            result = 0;
        }
    }

    return result;
}

int sbl_loader_validate(uint32_t expected_crc, bool has_crc)
{
    uint32_t vectors[2];
    uint32_t msp;
    uint32_t pc;
    uint32_t pc_address;
    uint32_t sbl_end;
    int result = -1;

    if ((s_loader.state != SBL_LOADER_READY) ||
        (s_loader.received != s_loader.size)) {
        return -1;
    }

    if (has_crc && (crc32_final(s_loader.crc) != expected_crc)) {
        return -2;
    }

    if (hal_ram_read(s_loader.base, (uint8_t *)vectors, sizeof(vectors)) != 0) {
        return -1;
    }

    msp = vectors[0];
    pc = vectors[1];

    if ((msp < 4U) || ((msp & 7UL) != 0UL)) {
        return -1;
    }
    if (!hal_ram_range_valid(msp - 4U, 4U)) {
        return -1;
    }

    if ((pc & 1UL) == 0UL) {
        return -1;
    }

    pc_address = pc & ~1UL;
    sbl_end = s_loader.base + s_loader.size;
    if ((pc_address < s_loader.base) || (pc_address >= sbl_end)) {
        return -1;
    }

    result = 0;
    return result;
}

void sbl_loader_jump(void)
{
    uint32_t vectors[2];
    uint32_t msp;
    uint32_t pc;

    if (s_loader.state != SBL_LOADER_READY) {
        return;
    }

    if (hal_ram_read(s_loader.base, (uint8_t *)vectors, sizeof(vectors)) != 0) {
        return;
    }

    msp = vectors[0];
    pc = vectors[1];

    if ((msp < 4U) || ((msp & 7UL) != 0UL) || ((pc & 1UL) == 0UL)) {
        return;
    }
    if (!hal_ram_range_valid(msp - 4U, 4U)) {
        return;
    }

    hal_disable_irq();
    hal_set_vtor(s_loader.base);
    hal_dmb();
    hal_isb();
    hal_set_msp(msp);
    hal_branch_to(pc);
}

void sbl_loader_abort(void)
{
    s_loader.state = SBL_LOADER_IDLE;
    s_loader.received = 0U;
    s_loader.crc = ABOOT_CRC32_INIT;
}

sbl_loader_state_t sbl_loader_get_state(void)
{
    return s_loader.state;
}

uint32_t sbl_loader_get_received(void)
{
    return s_loader.received;
}
