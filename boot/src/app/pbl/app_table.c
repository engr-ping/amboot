/*
 * amboot (auto mcu bootloader) - application descriptor table.
 *
 * The table is ordered by priority.  A slot is a candidate only when it is
 * enabled, its signature word is valid, its vector table is sane, and it has
 * not been marked exhausted in this power cycle.
 */
#include "amboot/app_table.h"
#include "amboot/ambootcfg.h"
#include "amboot/boot_manager.h"
#include "hal/hal_flash.h"
#include "hal/hal_memory.h"

#if AMBOOT_APP_COUNT == 0U
#error "AMBOOT_APP_COUNT must be at least 1"
#endif

static const AppDescriptor_t g_app_table[AMBOOT_APP_COUNT] = {
#if AMBOOT_APP_COUNT > 0U
    { AMBOOT_APP0_BASE, AMBOOT_APP0_SIZE, AMBOOT_APP_VALID_MAGIC, AMBOOT_APP0_ENABLED },
#endif
#if AMBOOT_APP_COUNT > 1U
    { AMBOOT_APP1_BASE, AMBOOT_APP1_SIZE, AMBOOT_APP_VALID_MAGIC, AMBOOT_APP1_ENABLED },
#endif
#if AMBOOT_APP_COUNT > 2U
    { AMBOOT_APP2_BASE, AMBOOT_APP2_SIZE, AMBOOT_APP_VALID_MAGIC, AMBOOT_APP2_ENABLED },
#endif
#if AMBOOT_APP_COUNT > 3U
#error "Update g_app_table for more than three application slots"
#endif
};

static uint8_t g_exhausted[AMBOOT_APP_COUNT];
static bool s_table_checked;
static bool s_table_ok;

static bool app_range_valid(const AppDescriptor_t *desc)
{
    const hal_flash_info_t *info;
    uint32_t flash_end;
    uint32_t pbl_end;
    uint32_t app_end;

    if (desc == 0) {
        return false;
    }

    info = hal_flash_info();
    if ((info == 0) || (info->sector_size == 0U)) {
        return false;
    }

    if ((desc->size == 0U) ||
        ((desc->base_addr % info->sector_size) != 0U) ||
        ((desc->size % info->sector_size) != 0U)) {
        return false;
    }

    flash_end = info->base + info->size;
    if ((desc->base_addr < info->base) ||
        (desc->base_addr > flash_end) ||
        (desc->size > (flash_end - desc->base_addr))) {
        return false;
    }

    pbl_end = AMBOOT_PBL_BASE + AMBOOT_PBL_SIZE;
    if (desc->base_addr < pbl_end) {
        return false;
    }

    app_end = desc->base_addr + desc->size;
    if ((desc->base_addr < (AMBOOT_PERSIST_ADDR + AMBOOT_PERSIST_SIZE)) &&
        (app_end > AMBOOT_FINGERPRINT_ADDR)) {
        return false;
    }

    return true;
}

static bool app_ranges_overlap(const AppDescriptor_t *a,
                               const AppDescriptor_t *b)
{
    uint32_t a_end;
    uint32_t b_end;

    if ((a == 0) || (b == 0)) {
        return false;
    }

    a_end = a->base_addr + a->size;
    b_end = b->base_addr + b->size;

    return ((a->base_addr < b_end) && (b->base_addr < a_end));
}

bool app_table_init(void)
{
    uint32_t i;
    uint32_t j;

    if (s_table_checked) {
        return s_table_ok;
    }

    s_table_checked = true;
    s_table_ok = false;

    if (AMBOOT_APP_COUNT > AMBOOT_MAX_APPS) {
        return false;
    }

    for (i = 0U; i < AMBOOT_APP_COUNT; i++) {
        if (g_app_table[i].enabled == 0U) {
            continue;
        }

        if (g_app_table[i].valid_magic != AMBOOT_APP_VALID_MAGIC) {
            return false;
        }

        if (!app_range_valid(&g_app_table[i])) {
            return false;
        }

        for (j = 0U; j < i; j++) {
            if ((g_app_table[j].enabled != 0U) &&
                app_ranges_overlap(&g_app_table[i], &g_app_table[j])) {
                return false;
            }
        }
    }

    s_table_ok = true;
    return true;
}

uint32_t app_table_count(void)
{
    return AMBOOT_APP_COUNT;
}

const AppDescriptor_t *app_table_get(uint32_t index)
{
    const AppDescriptor_t *desc = 0;

    if (index < AMBOOT_APP_COUNT) {
        desc = &g_app_table[index];
    }

    return desc;
}

bool app_signature_valid(uint32_t index)
{
    const AppDescriptor_t *desc;
    uint32_t magic = 0U;
    uint32_t address;

    desc = app_table_get(index);
    if ((desc == 0) || (desc->size < 4U)) {
        return false;
    }

    address = desc->base_addr + desc->size - 4U;
    if (hal_flash_read(address, (uint8_t *)&magic, 4U) != 0) {
        return false;
    }

    return (magic == desc->valid_magic);
}

bool app_image_vector_valid(uint32_t index, uint32_t image_size)
{
    const AppDescriptor_t *desc;
    uint32_t vectors[AMBOOT_APP_VECTOR_WORDS];
    uint32_t msp;
    uint32_t pc;
    uint32_t pc_address;
    uint32_t app_end;

    desc = app_table_get(index);
    if ((desc == 0) || (image_size < sizeof(vectors)) ||
        (image_size > desc->size - AMBOOT_FLASH_WRITE_ALIGN)) {
        return false;
    }

    if (hal_flash_read(desc->base_addr, (uint8_t *)vectors, sizeof(vectors)) != 0) {
        return false;
    }

    msp = vectors[0];
    pc = vectors[1];

    if ((msp < 4U) || ((msp & 7UL) != 0UL)) {
        return false;
    }

    if (!hal_ram_range_valid(msp - 4U, 4U)) {
        return false;
    }
    if ((msp > AMBOOT_BM_ADDR) &&
        (msp <= (AMBOOT_BM_ADDR + AMBOOT_BM_SIZE))) {
        return false;
    }

    if ((pc & 1UL) == 0UL) {
        return false;
    }

    pc_address = pc & ~1UL;
    app_end = desc->base_addr + image_size;

    return ((pc_address >= desc->base_addr + sizeof(vectors)) && (pc_address <= app_end - 2U));
}

bool app_vector_valid(uint32_t index)
{
    const AppDescriptor_t *desc = app_table_get(index);
    return (desc != 0) && app_image_vector_valid(index, desc->size - AMBOOT_FLASH_WRITE_ALIGN);
}

bool app_is_valid(uint32_t index)
{
    const AppDescriptor_t *desc = app_table_get(index);

    if ((desc == 0) || (desc->enabled == 0U)) {
        return false;
    }

    return (app_signature_valid(index) && app_vector_valid(index));
}

int32_t app_select_candidate(uint32_t *index, uint32_t *attempt_count)
{
    uint32_t i;
    uint32_t active = AMBOOT_BM_INVALID_APP;
    uint32_t stored_count = 0U;
    bool active_valid;
    bool count_valid;
    int32_t selected = -1;

    if ((index == 0) || (attempt_count == 0)) {
        return -1;
    }

    active_valid = app_state_get_active_app(&active);
    count_valid = app_state_get_attempt_count(&stored_count);

    for (i = 0U; i < AMBOOT_APP_COUNT; i++) {
        if (g_app_table[i].enabled == 0U) {
            continue;
        }
        if (g_exhausted[i] != 0U) {
            continue;
        }
        if (!app_is_valid(i)) {
            continue;
        }

        *index = i;
        if (active_valid && (active == i) && count_valid) {
            *attempt_count = stored_count;
        } else {
            *attempt_count = 0U;
        }
        selected = (int32_t)i;
        break;
    }

    return selected;
}

void app_mark_exhausted(uint32_t index)
{
    if (index < AMBOOT_APP_COUNT) {
        g_exhausted[index] = 1U;
    }
}

void app_clear_exhausted(uint32_t index)
{
    if (index < AMBOOT_APP_COUNT) {
        g_exhausted[index] = 0U;
    }
}

bool app_is_exhausted(uint32_t index)
{
    bool exhausted = false;

    if (index < AMBOOT_APP_COUNT) {
        exhausted = (g_exhausted[index] != 0U);
    }

    return exhausted;
}

void app_table_reset_exhausted(void)
{
    uint32_t i;

    for (i = 0U; i < AMBOOT_APP_COUNT; i++) {
        g_exhausted[i] = 0U;
    }
}

bool app_state_get_active_app(uint32_t *index)
{
    return bm_read_pair(&g_bm.active_app_index,
                              &g_bm.active_app_index_inv,
                              index);
}

bool app_state_set_active_app(uint32_t index)
{
    bool ok = false;

    if ((index == AMBOOT_BM_INVALID_APP) || (index < AMBOOT_MAX_APPS)) {
        bm_write_pair(&g_bm.active_app_index,
                            &g_bm.active_app_index_inv,
                            index);
        ok = true;
    }

    return ok;
}

bool app_state_get_attempt_count(uint32_t *count)
{
    return bm_read_pair(&g_bm.attempt_count,
                              &g_bm.attempt_count_inv,
                              count);
}

bool app_state_set_attempt_count(uint32_t count)
{
    bool ok = false;

    if (count <= AMBOOT_BOOT_MAX_ATTEMPTS) {
        bm_write_pair(&g_bm.attempt_count,
                            &g_bm.attempt_count_inv,
                            count);
        ok = true;
    }

    return ok;
}

void app_state_reset_attempts(void)
{
    (void)app_state_set_attempt_count(0U);
}

void app_state_repair(void)
{
    uint32_t value = 0U;

    if (!bm_is_valid()) {
        bm_init();
        return;
    }

    if (!bm_read_pair(&g_bm.active_app_index,
                            &g_bm.active_app_index_inv,
                            &value)) {
        bm_write_pair(&g_bm.active_app_index,
                            &g_bm.active_app_index_inv,
                            AMBOOT_BM_INVALID_APP);
    } else if ((value != AMBOOT_BM_INVALID_APP) &&
               (value >= AMBOOT_MAX_APPS)) {
        bm_write_pair(&g_bm.active_app_index,
                            &g_bm.active_app_index_inv,
                            AMBOOT_BM_INVALID_APP);
    } else {
        /* Value is acceptable. */
    }

    if (!bm_read_pair(&g_bm.attempt_count,
                            &g_bm.attempt_count_inv,
                            &value)) {
        bm_write_pair(&g_bm.attempt_count,
                            &g_bm.attempt_count_inv,
                            0U);
    } else if (value > AMBOOT_BOOT_MAX_ATTEMPTS) {
        bm_write_pair(&g_bm.attempt_count,
                            &g_bm.attempt_count_inv,
                            0U);
    } else {
        /* Value is acceptable. */
    }
}

bool app_find_by_address(uint32_t addr, uint32_t len, uint32_t *index)
{
    uint32_t i;
    bool found = false;

    if ((index == 0) || (len == 0U)) {
        return false;
    }

    for (i = 0U; i < AMBOOT_APP_COUNT; i++) {
        const AppDescriptor_t *desc = &g_app_table[i];
        uint32_t offset;

        if ((desc->enabled == 0U) || (addr < desc->base_addr)) {
            continue;
        }

        offset = addr - desc->base_addr;
        if ((offset < desc->size) && (len <= (desc->size - offset))) {
            *index = i;
            found = true;
            break;
        }
    }

    return found;
}
