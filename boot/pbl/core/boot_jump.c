/*
 * amboot (auto mcu bootloader) - application jump.
 *
 * No peripheral is touched here.  Only core registers (IRQ mask, VTOR, MSP)
 * are modified, as required by the zero-peripheral normal boot path.
 */
#include "amboot/boot_jump.h"
#include "amboot/ambootcfg.h"
#include "amboot/app_table.h"
#include "hal/hal_flash.h"
#include "hal/hal_memory.h"
#include "hal/hal_system.h"

int boot_jump_to_app(uint32_t app_index)
{
    const AppDescriptor_t *desc = app_table_get(app_index);
    uint32_t vectors[AMBOOT_APP_VECTOR_WORDS];
    uint32_t msp;
    uint32_t pc;
    uint32_t pc_address;
    uint32_t app_end;

    if (desc == 0) {
        return -1;
    }

    if (hal_flash_read(desc->base_addr, (uint8_t *)vectors, sizeof(vectors)) != 0) {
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
    app_end = desc->base_addr + desc->size;
    if ((pc_address < desc->base_addr) || (pc_address >= app_end)) {
        return -1;
    }

    hal_disable_irq();
    hal_set_vtor(desc->base_addr);
    hal_dmb();
    hal_isb();
    hal_set_msp(msp);
    hal_branch_to(pc);

    /* hal_branch_to() does not return. */
    return -1;
}
