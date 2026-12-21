/*
 * aboot - S32K144 FTFC flash driver.
 *
 * P-Flash: 512 KB at 0x0000_0000, 4 KB erase sectors, 8-byte program
 * phrases.  This driver only executes from RAM (SBL) in normal operation.
 */
#include <stdbool.h>
#include "hal/hal_flash.h"
#include "aboot/aboot_config.h"
#include "s32k144_regs.h"

#define S32K144_FLASH_SECTOR_SIZE  ABOOT_FLASH_SECTOR_SIZE
#define S32K144_FLASH_PHRASE_SIZE  8U

static const hal_flash_info_t s_flash_info = {
    ABOOT_FLASH_BASE,
    ABOOT_FLASH_SIZE,
    ABOOT_FLASH_SECTOR_SIZE,
    ABOOT_FLASH_WRITE_ALIGN
};

static bool flash_range_valid(uint32_t addr, uint32_t len)
{
    bool ok = false;
    /* 无符号减法：addr < base 时 offset 回绕为极大值，范围判断自然失败。
     * 避免 base 为 0 时 'addr >= base' 恒真触发 -Wtype-limits。 */
    uint32_t offset = addr - ABOOT_FLASH_BASE;

    if ((len > 0U) && (offset < ABOOT_FLASH_SIZE) &&
        (len <= (ABOOT_FLASH_SIZE - offset))) {
        ok = true;
    }
    return ok;
}

static int ftfc_wait_ccif(void)
{
    uint32_t loops = 0U;
    int result = -1;

    while (loops < ABOOT_FLASH_TIMEOUT_LOOPS) {
        if ((S32K144_FTFC->FSTAT & S32K144_FTFC_FSTAT_CCIF_MASK) != 0U) {
            result = 0;
            break;
        }
        loops++;
    }
    return result;
}

static int ftfc_begin_command(void)
{
    int result = ftfc_wait_ccif();

    if (result == 0) {
        S32K144_FTFC->FSTAT = (uint8_t)(S32K144_FTFC_FSTAT_ACCERR_MASK |
                                        S32K144_FTFC_FSTAT_FPVIOL_MASK |
                                        S32K144_FTFC_FSTAT_RDCOLERR_MASK);
    }
    return result;
}

static int ftfc_launch(void)
{
    int result;
    uint8_t status;

    S32K144_FTFC->FSTAT = S32K144_FTFC_FSTAT_CCIF_MASK;
    result = ftfc_wait_ccif();
    if (result == 0) {
        status = S32K144_FTFC->FSTAT;
        if ((status & S32K144_FTFC_FSTAT_ERROR_MASK) != 0U) {
            S32K144_FTFC->FSTAT =
                (uint8_t)(S32K144_FTFC_FSTAT_ACCERR_MASK |
                          S32K144_FTFC_FSTAT_FPVIOL_MASK |
                          S32K144_FTFC_FSTAT_RDCOLERR_MASK);
            result = -1;
        }
    }
    return result;
}

static void ftfc_set_address(uint32_t addr)
{
    S32K144_FTFC->FCCOB[1] = (uint8_t)((addr >> 16U) & 0xFFU);
    S32K144_FTFC->FCCOB[2] = (uint8_t)((addr >> 8U) & 0xFFU);
    S32K144_FTFC->FCCOB[3] = (uint8_t)(addr & 0xFFU);
}

int hal_flash_init(void)
{
    if (ftfc_wait_ccif() == 0) {
        S32K144_FTFC->FSTAT = (uint8_t)(S32K144_FTFC_FSTAT_ACCERR_MASK |
                                        S32K144_FTFC_FSTAT_FPVIOL_MASK |
                                        S32K144_FTFC_FSTAT_RDCOLERR_MASK);
    }
    return 0;
}

void hal_flash_prepare(void)
{
    uint32_t value;

    value = S32K144_MSCM->OCMDR[0];
    value &= ~S32K144_OCMDR_OCM1_MASK;
    value |= S32K144_OCMDR_OCM1_OFF;
    S32K144_MSCM->OCMDR[0] = value;

    value = S32K144_MSCM->OCMDR[1];
    value &= ~S32K144_OCMDR_OCM1_MASK;
    value |= S32K144_OCMDR_OCM1_OFF;
    S32K144_MSCM->OCMDR[1] = value;
}

const hal_flash_info_t *hal_flash_info(void)
{
    return &s_flash_info;
}

int hal_flash_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    const volatile uint8_t *src;
    uint32_t i;
    int result = -1;

    if ((buf != 0) && flash_range_valid(addr, len)) {
        src = (const volatile uint8_t *)(uintptr_t)addr;
        for (i = 0U; i < len; i++) {
            buf[i] = src[i];
        }
        result = 0;
    }
    return result;
}

int hal_flash_erase(uint32_t addr, uint32_t len)
{
    uint32_t offset;
    int result = 0;

    if (!flash_range_valid(addr, len) ||
        ((addr % S32K144_FLASH_SECTOR_SIZE) != 0U) ||
        ((len % S32K144_FLASH_SECTOR_SIZE) != 0U)) {
        return -1;
    }

    hal_flash_prepare();

    for (offset = 0U; (offset < len) && (result == 0);
         offset += S32K144_FLASH_SECTOR_SIZE) {
        uint32_t current = addr + offset;

        result = ftfc_begin_command();
        if (result == 0) {
            S32K144_FTFC->FCCOB[0] = S32K144_FTFC_CMD_ERASE_SECTOR;
            ftfc_set_address(current);
            result = ftfc_launch();
        }
    }

    return result;
}

int hal_flash_program(uint32_t addr, const uint8_t *data, uint32_t len)
{
    uint32_t offset;
    uint32_t i;
    int result = 0;

    if ((data == 0) || !flash_range_valid(addr, len) ||
        ((addr % S32K144_FLASH_PHRASE_SIZE) != 0U) ||
        ((len % S32K144_FLASH_PHRASE_SIZE) != 0U)) {
        return -1;
    }

    hal_flash_prepare();

    for (offset = 0U; (offset < len) && (result == 0);
         offset += S32K144_FLASH_PHRASE_SIZE) {
        uint32_t current = addr + offset;

        result = ftfc_begin_command();
        if (result == 0) {
            S32K144_FTFC->FCCOB[0] = S32K144_FTFC_CMD_PROGRAM_PHRASE;
            ftfc_set_address(current);
            for (i = 0U; i < S32K144_FLASH_PHRASE_SIZE; i++) {
                S32K144_FTFC->FCCOB[4U + i] = data[offset + i];
            }
            result = ftfc_launch();
        }
    }

    return result;
}
