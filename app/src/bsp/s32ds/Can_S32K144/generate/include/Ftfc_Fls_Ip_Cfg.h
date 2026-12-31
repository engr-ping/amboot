/*
 * amboot (auto mcu bootloader) - Ftfc_Fls_Ip (S32K144 FTFC flash driver) pre-compile configuration.
 *
 * Hand-written equivalent of the RTD Fls module generate_PC output
 * (Ftfc_Fls_Ip_Cfg.h).  Consumed by the RTD driver
 * <SDK>/Fls_TS_T40D2M30I0R0/src/Ftfc_Fls_Ip.c; the driver source is not
 * copied into this repository.
 *
 * Geometry follows the SDK S32K144 resource description
 * (Resource_TS_T40D2M30I0R0/resource/CORTEXM_S32K14X_s32k144_lqfp100.properties).
 * amboot (auto mcu bootloader) uses the P-Flash only; the data-flash region is declared because the
 * driver requires a valid size from its switch table, and the hal layer never
 * addresses it.
 *
 * Feature set: synchronous-status polling by the caller (hal_flash_fls.c),
 * no timeout supervision (no OsIf timer in SBL), erase and program
 * verification on, no ECC, no cache, no user mode, no DevAssert.
 */
#ifndef FTFC_FLS_IP_CFG_H
#define FTFC_FLS_IP_CFG_H

#include "OsIf.h"
#include "S32K144_FTFC.h"
#include "S32K144_MSCM.h"
#include "S32K144_SIM.h"

/* Version identification checked by Ftfc_Fls_Ip.h against Ftfc_Fls_Ip_Types.h. */
#define FTFC_FLS_IP_VENDOR_ID_CFG                    43
#define FTFC_FLS_IP_AR_RELEASE_MAJOR_VERSION_CFG     4
#define FTFC_FLS_IP_AR_RELEASE_MINOR_VERSION_CFG     4
#define FTFC_FLS_IP_AR_RELEASE_REVISION_VERSION_CFG  0
#define FTFC_FLS_IP_SW_MAJOR_VERSION_CFG             3
#define FTFC_FLS_IP_SW_MINOR_VERSION_CFG             0
#define FTFC_FLS_IP_SW_PATCH_VERSION_CFG             0

/* Register-level naming used by Ftfc_Fls_Ip.c. */
#define FTFx_HARDWARE_TYPE                 FTFC_Type
#define FTFx_HARDWARE_UNIT                 IP_FTFC
#define FTFx_FPROT_COUNT                   FTFC_FPROT_COUNT
#define FTFx_FSTAT_CCIF_MASK               FTFC_FSTAT_CCIF_MASK
#define FTFx_FSTAT_ACCERR_MASK             FTFC_FSTAT_ACCERR_MASK
#define FTFx_FSTAT_FPVIOL_MASK             FTFC_FSTAT_FPVIOL_MASK
#define FTFx_FSTAT_MGSTAT0_MASK            FTFC_FSTAT_MGSTAT0_MASK
#define FTFx_FSTAT_RDCOLERR_MASK           FTFC_FSTAT_RDCOLERR_MASK
#define FTFx_FERSTAT_DFDIF_MASK            FTFC_FERSTAT_DFDIF_MASK
#define FTFx_FCNFG_ERSSUSP_MASK            FTFC_FCNFG_ERSSUSP_MASK
#define FTFx_ERR_FLAGS_MASK                (FTFx_FSTAT_RDCOLERR_MASK | \
                                            FTFx_FSTAT_ACCERR_MASK   | \
                                            FTFx_FSTAT_FPVIOL_MASK   | \
                                            FTFx_FSTAT_MGSTAT0_MASK)

#define FTFC_FLS_IP_INVALID_PREBUF_FROM_RAM  STD_OFF   /* SBL is fully RAM-resident */
#define FTFC_FLS_IP_SYNCRONIZE_CACHE         STD_OFF   /* S32K144 has no cache */
#define FTFC_IP_ENABLE_USER_MODE_SUPPORT     STD_OFF
#define FTFC_TIMEOUT_SUPERVISION_ENABLED     STD_OFF   /* polling bound lives in hal_flash_fls.c */
#define FTFC_ERASE_VERIFICATION_ENABLED      STD_ON    /* blank check after erase, before program */
#define FTFC_PROGRAM_VERIFICATION_ENABLED    STD_ON    /* read-back compare after each phrase */
#define FTFC_ERASED_VALUE                    0xFFU
#define FTFC_ECC_CHECK                       STD_OFF
#define FTFC_ECC_CHECK_BY_AUTOSAR_OS         STD_OFF
#define FTFC_FLS_IP_DEV_ERROR_DETECT         STD_OFF

/* P-Flash: 512 KB at 0x0000_0000, 4 KB erase sectors. */
#define FTFC_P_FLASH_BASE_ADDR               0x00000000UL
#define FTFC_P_FLASH_SIZE                    0x00080000UL
#define FTFC_P_FLASH_SECTOR_SIZE             0x00001000UL
/* Flash block size used by Ftfc_Fls_Ip_GetBlockNumberFromAddress (SDK Fls.Blocksize). */
#define FLS_P_BLOCK_SIZE                     0x00080000U

/* Data flash (FlexNVM) as reported by the SDK resource; not used by amboot (auto mcu bootloader).
 * Size must be one of the driver's switch-table values (0x80000, 0x10000, 0x8000). */
#define FTFC_D_FLASH_BASE_ADDR               0x10000000UL
#define FTFC_D_FLASH_SIZE                    0x00010000UL
#define FTFC_D_FLASH_SECTOR_SIZE             0x00000800UL

#define FTFC_ADDRESS_VALID_P_FLASH(addr)     ( (addr) < (FTFC_P_FLASH_BASE_ADDR + FTFC_P_FLASH_SIZE) )
#define FTFC_ADDRESS_VALID_D_FLASH(addr)     ( (FTFC_D_FLASH_BASE_ADDR <= (addr)) && \
                                               ((addr) < (FTFC_D_FLASH_BASE_ADDR + FTFC_D_FLASH_SIZE)) )
#define FTFC_ADDRESS_VALID(addr)             ( FTFC_ADDRESS_VALID_P_FLASH(addr) || FTFC_ADDRESS_VALID_D_FLASH(addr) )
#define FTFC_SECTOR_ALIGNED(addr)            ( ((addr) & (FTFC_P_FLASH_SECTOR_SIZE - 1UL)) == 0UL || \
                                               ((addr) & (FTFC_D_FLASH_SECTOR_SIZE - 1UL)) == 0UL )

/* FlexNVM partition codes (FTFC_D_FLASH_SIZE == 0x10000 switch branch). */
#define FLASH_FLEXNVM_DFLASH_EEPROM_DEFAULT    (0x0FU)  /* all data flash, no EEPROM backup */
#define FLASH_FLEXNVM_DFLASH_EEPROM_64_0_V1    (0x00U)
#define FLASH_FLEXNVM_DFLASH_EEPROM_64_0_V2    (0x0CU)
#define FLASH_FLEXNVM_DFLASH_EEPROM_32_32_V1   (0x03U)
#define FLASH_FLEXNVM_DFLASH_EEPROM_32_32_V2   (0x0BU)
#define FLASH_FLEXNVM_DFLASH_EEPROM_16_48_V1   (0x0AU)

#endif /* FTFC_FLS_IP_CFG_H */
