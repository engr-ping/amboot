#include "hal/hal_flash.h"
#include <stdint.h>
#include <string.h>

/*============================================================
 *  S32K144 FTFC Flash HAL for bootloader
 *
 *  S32K144 program flash: 512 KB, 4 KB sectors
 *  FTFC controller @ 0x40020000
 *
 *  Flash write: 8-byte (double-word) aligned writes
 *  Flash erase: 4 KB sector erase
 *============================================================*/

#define REG32(addr) (*(volatile uint32_t *)(addr))

/* FTFC registers */
#define FTFC_BASE               (0x40020000UL)
#define FTFC_FSTAT              REG32(FTFC_BASE + 0x001UL)
#define FTFC_FCNFG              REG32(FTFC_BASE + 0x002UL)
#define FTFC_FSEC               REG32(FTFC_BASE + 0x003UL)
#define FTFC_FOPT               REG32(FTFC_BASE + 0x004UL)
#define FTFC_FCCOB3             REG32(FTFC_BASE + 0x005UL)
#define FTFC_FCCOB2             REG32(FTFC_BASE + 0x006UL)
#define FTFC_FCCOB1             REG32(FTFC_BASE + 0x007UL)
#define FTFC_FCCOB0             REG32(FTFC_BASE + 0x008UL)
#define FTFC_FCCOB7             REG32(FTFC_BASE + 0x009UL)
#define FTFC_FCCOB6             REG32(FTFC_BASE + 0x00AUL)
#define FTFC_FCCOB5             REG32(FTFC_BASE + 0x00BUL)
#define FTFC_FCCOB4             REG32(FTFC_BASE + 0x00CUL)
#define FTFC_FCCOBB             REG32(FTFC_BASE + 0x00DUL)
#define FTFC_FCCOBA             REG32(FTFC_BASE + 0x00EUL)
#define FTFC_FCCOB9             REG32(FTFC_BASE + 0x00FUL)
#define FTFC_FCCOB8             REG32(FTFC_BASE + 0x010UL)

/* FSTAT bits */
#define FSTAT_CCIF              (1UL << 7)   /* Command Complete Interrupt Flag */
#define FSTAT_RDCOLERR          (1UL << 6)   /* Read Collision Error */
#define FSTAT_ACCERR            (1UL << 5)   /* Access Error */
#define FSTAT_FPVIOL            (1UL << 4)   /* Flash Protection Violation */
#define FSTAT_MGSTAT0           (1UL << 0)   /* Memory Controller Command Status */

/* FCCOB commands */
#define FTFC_CMD_ERASE_SECTOR   (0x09u)      /* Erase Flash Sector */
#define FTFC_CMD_PROGRAM_PHRASE (0x07u)      /* Program Phrase (8 bytes) */

/* PCC for FTFC */
#define PCC_FTFC_ADDR           (0x40065008UL)
#define PCC_CGC                 (1UL << 31UL)
#define PCC_FTFC                REG32(PCC_FTFC_ADDR)

static uint8_t s_flash_init = 0U;

/* Execute a flash command via FCCOB */
static int ftfc_exec_command(void)
{
    /* Wait for previous command to complete */
    while (!(FTFC_FSTAT & FSTAT_CCIF)) { }

    /* Clear error flags */
    FTFC_FSTAT = FSTAT_ACCERR | FSTAT_FPVIOL | FSTAT_RDCOLERR;

    /* Clear CCIF to start command */
    FTFC_FSTAT = FSTAT_CCIF;

    /* Wait for completion */
    while (!(FTFC_FSTAT & FSTAT_CCIF)) { }

    /* Check for errors */
    if (FTFC_FSTAT & (FSTAT_ACCERR | FSTAT_FPVIOL | FSTAT_MGSTAT0)) {
        return -1;
    }
    return 0;
}

int hal_flash_init(void)
{
    /* Enable clock to FTFC */
    PCC_FTFC |= PCC_CGC;
    s_flash_init = 1;
    return 0;
}

int hal_flash_erase(uint32_t address, uint32_t size)
{
    uint32_t addr;
    (void)size;

    if (!s_flash_init) return -1;

    /* Erase sectors: S32K144 has 4 KB sectors */
    for (addr = address; addr < address + size; addr += 4096U) {
        /* Wait for any previous command */
        while (!(FTFC_FSTAT & FSTAT_CCIF)) { }

        /* Clear errors */
        FTFC_FSTAT = FSTAT_ACCERR | FSTAT_FPVIOL | FSTAT_RDCOLERR;

        /* Load FCCOB with Erase Sector command */
        FTFC_FCCOB0 = FTFC_CMD_ERASE_SECTOR;
        FTFC_FCCOB1 = (uint8_t)((addr >> 16) & 0xFFU);
        FTFC_FCCOB2 = (uint8_t)((addr >>  8) & 0xFFU);
        FTFC_FCCOB3 = (uint8_t)((addr >>  0) & 0xFFU);

        /* Execute */
        if (ftfc_exec_command() != 0) return -1;
    }
    return 0;
}

int hal_flash_write(uint32_t address, const uint8_t *data, uint32_t size)
{
    uint32_t offset = 0U;

    if (!s_flash_init || !data) return -1;

    /* Write in 8-byte (phrase) chunks */
    while (offset < size) {
        uint32_t chunk = size - offset;
        if (chunk > 8U) chunk = 8U;

        /* Wait for previous command */
        while (!(FTFC_FSTAT & FSTAT_CCIF)) { }

        /* Clear errors */
        FTFC_FSTAT = FSTAT_ACCERR | FSTAT_FPVIOL | FSTAT_RDCOLERR;

        /* Load FCCOB with Program Phrase command */
        FTFC_FCCOB0 = FTFC_CMD_PROGRAM_PHRASE;
        FTFC_FCCOB1 = (uint8_t)(((address + offset) >> 16) & 0xFFU);
        FTFC_FCCOB2 = (uint8_t)(((address + offset) >>  8) & 0xFFU);
        FTFC_FCCOB3 = (uint8_t)(((address + offset) >>  0) & 0xFFU);

        /* Load 8 data bytes into FCCOB4..FCCOB11 */
        FTFC_FCCOB4 = (chunk > 0U) ? data[offset + 0U] : 0xFFU;
        FTFC_FCCOB5 = (chunk > 1U) ? data[offset + 1U] : 0xFFU;
        FTFC_FCCOB6 = (chunk > 2U) ? data[offset + 2U] : 0xFFU;
        FTFC_FCCOB7 = (chunk > 3U) ? data[offset + 3U] : 0xFFU;
        FTFC_FCCOB8 = (chunk > 4U) ? data[offset + 4U] : 0xFFU;
        FTFC_FCCOB9 = (chunk > 5U) ? data[offset + 5U] : 0xFFU;
        FTFC_FCCOBA = (chunk > 6U) ? data[offset + 6U] : 0xFFU;
        FTFC_FCCOBB = (chunk > 7U) ? data[offset + 7U] : 0xFFU;

        /* Execute */
        if (ftfc_exec_command() != 0) return -1;

        offset += chunk;
    }
    return 0;
}

int hal_flash_read(uint32_t address, uint8_t *data, uint32_t size)
{
    if (!s_flash_init || !data) return -1;
    /* Flash is memory-mapped at the same address — just memcpy */
    memcpy(data, (const void *)(uintptr_t)address, size);
    return 0;
}

int hal_flash_deinit(void)
{
    s_flash_init = 0;
    return 0;
}

int hal_flash_unlock(void)
{
    /* S32K144 has no P-Flash locking mechanism via FTFC.
     * Flash protection is managed by FPROT which we keep unlocked (0xFFFF).
     * This is a no-op on S32K144. */
    return 0;
}

int hal_flash_lock(void)
{
    return 0;
}

uint32_t hal_flash_get_sector_size(void)
{
    return 4096u;
}

void hal_flash_get_info(uint32_t *base, uint32_t *size, uint32_t *sector_size)
{
    if (base)        *base        = 0x00000000u;
    if (size)        *size        = 0x00080000u;
    if (sector_size) *sector_size = 4096u;
}
