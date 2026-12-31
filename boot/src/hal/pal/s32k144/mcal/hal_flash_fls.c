/*
 * amboot (auto mcu bootloader) HAL - S32K144 P-Flash driver on the RTD FTFC backend (Ftfc_Fls_Ip).
 *
 * The RTD job API is asynchronous: SectorErase / Write start a FTFC command and
 * the *Status function must be polled.  This file provides the blocking
 * hal_flash_* contract on top of it.  Every wait is bounded by
 * AMBOOT_FLASH_TIMEOUT_LOOPS and reports an error instead of hanging.
 *
 * P-Flash only: 512 KB at 0x0000_0000, 4 KB erase sectors, 8-byte program
 * phrases.  Boot-table range checks are done by flash_engine; the bounds check
 * here only protects the driver.
 *
 * Erase and program run FTFC commands and must execute from RAM (SBL image).
 */
#include <stdbool.h>
#include <stdint.h>

#include "hal/hal_flash.h"
#include "amboot/ambootcfg.h"
#include "Ftfc_Fls_Ip.h"
#include "Ftfc_Fls_Ip_PBcfg.h"
#include "S32K144_FTFC.h"
#include "S32K144_MSCM.h"

#define HAL_FLASH_SECTOR_SIZE   AMBOOT_FLASH_SECTOR_SIZE
#define HAL_FLASH_PHRASE_SIZE   AMBOOT_FLASH_WRITE_ALIGN

/* OCM1 = 3 in MSCM OCMDR disables the flash prefetch buffer (value used by the
 * former register driver). */
#define HAL_FLASH_PREFETCH_OFF  MSCM_OCMDR_OCM1(3U)

typedef Ftfc_Fls_Ip_StatusType (*hal_flash_job_status_fn)(void);

static const hal_flash_info_t s_flash_info = {
    AMBOOT_FLASH_BASE,
    AMBOOT_FLASH_SIZE,
    AMBOOT_FLASH_SECTOR_SIZE,
    AMBOOT_FLASH_WRITE_ALIGN
};

static bool s_driver_initialized = false;

static bool flash_range_valid(uint32_t addr, uint32_t len)
{
    bool ok = false;
    /* 无符号减法：addr < base 时 offset 回绕为极大值，范围判断自然失败。
     * 避免 base 为 0 时 'addr >= base' 恒真触发 -Wtype-limits。 */
    uint32_t offset = addr - AMBOOT_FLASH_BASE;

    if ((len > 0U) && (offset < AMBOOT_FLASH_SIZE) &&
        (len <= (AMBOOT_FLASH_SIZE - offset))) {
        ok = true;
    }
    return ok;
}

/* Ftfc_Fls_Ip_Init must run before any job: the RTD flash-access callouts read
 * the configuration pointer it stores.  Idempotent, so every entry point calls
 * it and no caller ordering is required. */
static void flash_driver_init(void)
{
    if (!s_driver_initialized) {
        (void)Ftfc_Fls_Ip_Init(&FlsConfigSet_InitCfg);
        s_driver_initialized = true;
    }
}

/* Bounded wait for the command-complete flag (FSTAT.CCIF). */
static bool ftfc_wait_idle(void)
{
    uint32_t loops = 0U;
    bool idle = false;

    while (!idle && (loops < AMBOOT_FLASH_TIMEOUT_LOOPS)) {
        idle = ((IP_FTFC->FSTAT & FTFC_FSTAT_CCIF_MASK) != 0U);
        loops++;
    }
    return idle;
}

/* Precondition for starting a job.  A suspended erase (FCNFG.ERSSUSP) would send
 * the RTD into Ftfc_Fls_Ip_WaitForOperationFinish, which has no bound while
 * timeout supervision is disabled, so that state is refused here. */
static int ftfc_ready(void)
{
    int result = -1;

    if (ftfc_wait_idle() && ((IP_FTFC->FCNFG & FTFC_FCNFG_ERSSUSP_MASK) == 0U)) {
        result = 0;
    }
    return result;
}

/* Polls an RTD *Status function until the job leaves BUSY, bounded. */
static int ftfc_wait_job(hal_flash_job_status_fn poll)
{
    Ftfc_Fls_Ip_StatusType status = STATUS_FTFC_FLS_IP_BUSY;
    uint32_t loops = 0U;

    while ((status == STATUS_FTFC_FLS_IP_BUSY) && (loops < AMBOOT_FLASH_TIMEOUT_LOOPS)) {
        status = poll();
        loops++;
    }
    return (status == STATUS_FTFC_FLS_IP_SUCCESS) ? 0 : -1;
}

static int flash_erase_sector(uint32_t sector_addr)
{
    int result = -1;

    if ((ftfc_ready() == 0) &&
        (Ftfc_Fls_Ip_SectorErase(sector_addr) == STATUS_FTFC_FLS_IP_SUCCESS)) {
        result = ftfc_wait_job(Ftfc_Fls_Ip_SectorEraseStatus);
    }
    return result;
}

static int flash_program_phrase(uint32_t addr, const uint8_t *data)
{
    int result = -1;

    if ((ftfc_ready() == 0) &&
        (Ftfc_Fls_Ip_Write(addr, data, HAL_FLASH_PHRASE_SIZE) == STATUS_FTFC_FLS_IP_SUCCESS)) {
        result = ftfc_wait_job(Ftfc_Fls_Ip_WriteStatus);
    }
    return result;
}

int hal_flash_init(void)
{
    flash_driver_init();
    return (ftfc_ready() == 0) ? 0 : -1;
}

void hal_flash_prepare(void)
{
    uint32_t value;
    uint32_t i;

    /* OCMDR[0]: program flash, OCMDR[1]: data flash. */
    for (i = 0U; i < 2U; i++) {
        value = IP_MSCM->OCMDR[i];
        value = (value & ~MSCM_OCMDR_OCM1_MASK) | HAL_FLASH_PREFETCH_OFF;
        IP_MSCM->OCMDR[i] = value;
    }
}

const hal_flash_info_t *hal_flash_info(void)
{
    return &s_flash_info;
}

int hal_flash_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    int result = -1;

    if ((buf != 0) && flash_range_valid(addr, len)) {
        flash_driver_init();
        if (ftfc_wait_idle() &&
            (Ftfc_Fls_Ip_Read(addr, buf, len) == STATUS_FTFC_FLS_IP_SUCCESS)) {
            result = 0;
        }
    }
    return result;
}

int hal_flash_erase(uint32_t addr, uint32_t len)
{
    uint32_t offset;
    int result = 0;

    if (!flash_range_valid(addr, len) ||
        ((addr % HAL_FLASH_SECTOR_SIZE) != 0U) ||
        ((len % HAL_FLASH_SECTOR_SIZE) != 0U)) {
        return -1;
    }

    flash_driver_init();
    hal_flash_prepare();

    for (offset = 0U; (offset < len) && (result == 0); offset += HAL_FLASH_SECTOR_SIZE) {
        result = flash_erase_sector(addr + offset);
    }

    return result;
}

int hal_flash_program(uint32_t addr, const uint8_t *data, uint32_t len)
{
    uint32_t offset;
    int result = 0;

    if ((data == 0) || !flash_range_valid(addr, len) ||
        ((addr % HAL_FLASH_PHRASE_SIZE) != 0U) ||
        ((len % HAL_FLASH_PHRASE_SIZE) != 0U)) {
        return -1;
    }

    flash_driver_init();
    hal_flash_prepare();

    /* Ftfc_Fls_Ip_Write accepts exactly one phrase per job. */
    for (offset = 0U; (offset < len) && (result == 0); offset += HAL_FLASH_PHRASE_SIZE) {
        result = flash_program_phrase(addr + offset, &data[offset]);
    }

    return result;
}
