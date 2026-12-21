/*
 * aboot - RAM SBL loader tests.
 */
#include "test_common.h"
#include <setjmp.h>
#include "aboot/crc32.h"
#include "aboot/sbl_loader.h"
#include "hal/hal_memory.h"

static jmp_buf s_jmp;
static uint32_t s_hook_pc;
static bool s_hook_reset;

static void control_hook(uint32_t pc, bool reset)
{
    s_hook_pc = pc;
    s_hook_reset = reset;
    (void)longjmp(s_jmp, 1);
}

static void make_image(uint8_t *image, uint32_t len, uint32_t msp, uint32_t pc)
{
    uint32_t i;

    test_put_le32(&image[0], msp);
    test_put_le32(&image[4], pc);
    for (i = 8U; i < len; i++) {
        image[i] = (uint8_t)((i * 7U) ^ 0x5AU);
    }
}

static int load_image(const uint8_t *image, uint32_t len)
{
    TEST_CHECK(sbl_loader_begin(len) == 0);
    TEST_CHECK(sbl_loader_write(0U, image, 16U) == 0);
    TEST_CHECK(sbl_loader_write(16U, &image[16], len - 16U) == 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_READY);
    TEST_CHECK(sbl_loader_get_received() == len);
    return 0;
}

int main(void)
{
    uint8_t image[64];
    uint8_t ram_buf[64];
    uint32_t crc;

    sim_reset_all();
    sim_set_control_hook(control_hook);
    make_image(image, sizeof(image), 0x20008000UL, ABOOT_SBL_BASE + 0x21UL);
    crc = crc32_compute(image, sizeof(image));

    /* Begin argument checks. */
    TEST_CHECK(sbl_loader_begin(0U) != 0);
    TEST_CHECK(sbl_loader_begin(7U) != 0);
    TEST_CHECK(sbl_loader_begin(ABOOT_SBL_SIZE + 1U) != 0);

    /* Sequential write enforcement. */
    TEST_CHECK(sbl_loader_begin(sizeof(image)) == 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_RECEIVING);
    TEST_CHECK(sbl_loader_write(1U, image, 8U) != 0);
    TEST_CHECK(sbl_loader_write(0U, image, sizeof(image) + 1U) != 0);
    TEST_CHECK(sbl_loader_write(0U, image, 16U) == 0);
    TEST_CHECK(sbl_loader_write(8U, &image[8], 8U) != 0);
    TEST_CHECK(sbl_loader_validate(crc, true) != 0);
    TEST_CHECK(sbl_loader_write(16U, &image[16], sizeof(image) - 16U) == 0);
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_READY);

    TEST_CHECK(hal_ram_read(ABOOT_SBL_BASE, ram_buf, sizeof(image)) == 0);
    TEST_CHECK(memcmp(ram_buf, image, sizeof(image)) == 0);

    /* CRC and vector validation. */
    TEST_CHECK(sbl_loader_validate(crc ^ 1U, true) < 0);
    TEST_CHECK(sbl_loader_validate(crc, true) == 0);
    TEST_CHECK(sbl_loader_validate(0U, false) == 0);

    /* Jump uses VTOR/MSB/pc from the image and masks interrupts. */
    {
        uint32_t irq_before = sim_get_irq_disable_count();

        s_hook_pc = 0U;
        s_hook_reset = true;
        if (setjmp(s_jmp) == 0) {
            sbl_loader_jump();
            TEST_CHECK(0);
        }
        TEST_CHECK(!s_hook_reset);
        TEST_CHECK(s_hook_pc == ABOOT_SBL_BASE + 0x21UL);
        TEST_CHECK(sim_get_last_vtor() == ABOOT_SBL_BASE);
        TEST_CHECK(sim_get_last_msp() == 0x20008000UL);
        TEST_CHECK(sim_get_irq_disable_count() == irq_before + 1U);
    }

    /* Bad vector table variants. */
    {
        uint32_t bad[4][2] = {
            { 0x20008004UL, ABOOT_SBL_BASE + 0x21UL }, /* unaligned MSP */
            { 0x00008000UL, ABOOT_SBL_BASE + 0x21UL }, /* outside RAM */
            { 0x20008000UL, ABOOT_SBL_BASE + 0x100UL }, /* even PC */
            { 0x20008000UL, ABOOT_SBL_BASE + ABOOT_SBL_SIZE }
        };
        uint32_t t;

        for (t = 0U; t < 4U; t++) {
            make_image(image, sizeof(image), bad[t][0], bad[t][1]);
            TEST_CHECK(load_image(image, sizeof(image)) == 0);
            TEST_CHECK(sbl_loader_validate(0U, false) != 0);
        }
    }

    /* Abort returns to idle and clears the received count. */
    sbl_loader_abort();
    TEST_CHECK(sbl_loader_get_state() == SBL_LOADER_IDLE);
    TEST_CHECK(sbl_loader_get_received() == 0U);
    TEST_CHECK(sbl_loader_write(0U, image, 8U) != 0);

    /* RAM window checks: SRAM_L and SRAM_U validated separately. */
    TEST_CHECK(hal_ram_range_valid(0x1FFFFFFCUL, 4U));
    TEST_CHECK(!hal_ram_range_valid(0x1FFFFFFCUL, 8U));
    TEST_CHECK(hal_ram_range_valid(0x20000000UL, 4U));
    TEST_CHECK(!hal_ram_range_valid(0x20007FFCUL, 8U));
    TEST_CHECK(!hal_ram_range_valid(0x1FFF8000UL, 0U));
    TEST_CHECK(!hal_ram_range_valid(0x1FFF7FFCUL, 4U));

    (void)printf("test_sbl_loader OK\n");
    return 0;
}
