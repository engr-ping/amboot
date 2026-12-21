/*==================================================================================================
*   Project              : RTD AUTOSAR 4.4
*   Platform             : CORTEXM
*   Peripheral           : FTFC_FLS_IP IPV_QSPI
*   Dependencies         : none
*
*   Autosar Version      : 4.4.0
*   Autosar Revision     : ASR_REL_4_4_REV_0000
*   Autosar Conf.Variant :
*   SW Version           : 3.0.0
*   Build Version        : S32K1_RTD_3_0_0_QLP08_D2612_ASR_REL_4_4_REV_0000_20261216
*
*   Copyright 2020-2026 NXP
*
*   NXP Confidential and Proprietary. This software is owned or controlled by NXP and may only be
*   used strictly in accordance with the applicable license terms. By expressly
*   accepting such terms or by downloading, installing, activating and/or otherwise
*   using the software, you are agreeing that you have read, and that you agree to
*   comply with and are bound by, such license terms. If you do not agree to be
*   bound by the applicable license terms, then you may not retain, install,
*   activate or otherwise use the software.
==================================================================================================*/

/**
 *   @file       Fls_PBcfg.c
 *
 *   @addtogroup FLS
 *   @implements Fls_PBcfg.c_Artifact
 *   @{
 */

#ifdef __cplusplus
extern "C"{
#endif

/*==================================================================================================
*                                        INCLUDE FILES
* 1) system and project includes
* 2) needed interfaces from external units
* 3) internal and external interfaces from this unit
==================================================================================================*/
#include "Fls.h"
#include "Qspi_Ip_Features.h"
#include "Qspi_Ip_Cfg.h"

/*==================================================================================================
*                              SOURCE FILE VERSION INFORMATION
==================================================================================================*/
#define FLS_PBCFG_VENDOR_ID_CFG_C                      43
#define FLS_PBCFG_AR_RELEASE_MAJOR_VERSION_CFG_C       4
#define FLS_PBCFG_AR_RELEASE_MINOR_VERSION_CFG_C       4
#define FLS_PBCFG_AR_RELEASE_REVISION_VERSION_CFG_C    0
#define FLS_PBCFG_SW_MAJOR_VERSION_CFG_C               3
#define FLS_PBCFG_SW_MINOR_VERSION_CFG_C               0
#define FLS_PBCFG_SW_PATCH_VERSION_CFG_C               0

/*==================================================================================================
*                                     FILE VERSION CHECKS
==================================================================================================*/
/* Check if current file and Fls header file are of the same vendor */
#if (FLS_PBCFG_VENDOR_ID_CFG_C != FLS_VENDOR_ID)
    #error "Fls_PBcfg.c and Fls.h have different vendor ids"
#endif
/* Check if current file and Fls header file are of the same Autosar version */
#if ((FLS_PBCFG_AR_RELEASE_MAJOR_VERSION_CFG_C    != FLS_AR_RELEASE_MAJOR_VERSION) || \
     (FLS_PBCFG_AR_RELEASE_MINOR_VERSION_CFG_C    != FLS_AR_RELEASE_MINOR_VERSION) || \
     (FLS_PBCFG_AR_RELEASE_REVISION_VERSION_CFG_C != FLS_AR_RELEASE_REVISION_VERSION) \
    )
    #error "AutoSar Version Numbers of Fls_PBcfg.c and Fls.h are different"
#endif
/* Check if current file and Fls header file are of the same Software version */
#if ((FLS_PBCFG_SW_MAJOR_VERSION_CFG_C != FLS_SW_MAJOR_VERSION) || \
     (FLS_PBCFG_SW_MINOR_VERSION_CFG_C != FLS_SW_MINOR_VERSION) || \
     (FLS_PBCFG_SW_PATCH_VERSION_CFG_C != FLS_SW_PATCH_VERSION) \
    )
    #error "Software Version Numbers of Fls_PBcfg.c and Fls.h are different"
#endif

/* Check if current file and Qspi_Ip_Features header file are of the same vendor */
#if (FLS_PBCFG_VENDOR_ID_CFG_C != QSPI_IP_FEATURES_VENDOR_ID_CFG)
    #error "Fls_PBcfg.c and Qspi_Ip_Features.h have different vendor ids"
#endif
/* Check if current file and Qspi_Ip_Features header file are of the same Autosar version */
#if ((FLS_PBCFG_AR_RELEASE_MAJOR_VERSION_CFG_C    != QSPI_IP_FEATURES_AR_RELEASE_MAJOR_VERSION_CFG) || \
     (FLS_PBCFG_AR_RELEASE_MINOR_VERSION_CFG_C    != QSPI_IP_FEATURES_AR_RELEASE_MINOR_VERSION_CFG) || \
     (FLS_PBCFG_AR_RELEASE_REVISION_VERSION_CFG_C != QSPI_IP_FEATURES_AR_RELEASE_REVISION_VERSION_CFG) \
    )
    #error "AutoSar Version Numbers of Fls_PBcfg.c and Qspi_Ip_Features.h are different"
#endif
/* Check if current file and Qspi_Ip_Features header file are of the same Software version */
#if ((FLS_PBCFG_SW_MAJOR_VERSION_CFG_C != QSPI_IP_FEATURES_SW_MAJOR_VERSION_CFG) || \
     (FLS_PBCFG_SW_MINOR_VERSION_CFG_C != QSPI_IP_FEATURES_SW_MINOR_VERSION_CFG) || \
     (FLS_PBCFG_SW_PATCH_VERSION_CFG_C != QSPI_IP_FEATURES_SW_PATCH_VERSION_CFG) \
    )
    #error "Software Version Numbers of Fls_PBcfg.c and Qspi_Ip_Features.h are different"
#endif

/* Check if current file and Qspi_Ip_Cfg header file are of the same vendor */
#if (FLS_PBCFG_VENDOR_ID_CFG_C != QSPI_IP_VENDOR_ID_CFG)
    #error "Fls_PBcfg.c and Qspi_Ip_Cfg.h have different vendor ids"
#endif
/* Check if current file and Qspi_Ip_Cfg header file are of the same Autosar version */
#if ((FLS_PBCFG_AR_RELEASE_MAJOR_VERSION_CFG_C    != QSPI_IP_AR_RELEASE_MAJOR_VERSION_CFG) || \
     (FLS_PBCFG_AR_RELEASE_MINOR_VERSION_CFG_C    != QSPI_IP_AR_RELEASE_MINOR_VERSION_CFG) || \
     (FLS_PBCFG_AR_RELEASE_REVISION_VERSION_CFG_C != QSPI_IP_AR_RELEASE_REVISION_VERSION_CFG) \
    )
    #error "AutoSar Version Numbers of Fls_PBcfg.c and Qspi_Ip_Cfg.h are different"
#endif
/* Check if current file and Qspi_Ip_Cfg header file are of the same Software version */
#if ((FLS_PBCFG_SW_MAJOR_VERSION_CFG_C != QSPI_IP_SW_MAJOR_VERSION_CFG) || \
     (FLS_PBCFG_SW_MINOR_VERSION_CFG_C != QSPI_IP_SW_MINOR_VERSION_CFG) || \
     (FLS_PBCFG_SW_PATCH_VERSION_CFG_C != QSPI_IP_SW_PATCH_VERSION_CFG) \
    )
    #error "Software Version Numbers of Fls_PBcfg.c and Qspi_Ip_Cfg.h are different"
#endif

/*==================================================================================================
*                                    FUNCTION PROTOTYPES
==================================================================================================*/

/*==================================================================================================
*                                         CONSTANTS
==================================================================================================*/
#define FLS_START_SEC_CODE
#include "Fls_MemMap.h"

/* Declaration of Fls Access Code Pointer (_ERASE_FUNC_ADDRESS_)*/
extern void _ERASE_FUNC_ADDRESS_(void);


/* Declaration of Fls Access Code Pointer (_WRITE_FUNC_ADDRESS_)*/
extern void _WRITE_FUNC_ADDRESS_(void);

#define FLS_STOP_SEC_CODE
#include "Fls_MemMap.h"

#define FLS_START_SEC_CONFIG_DATA_8
#include "Fls_MemMap.h"

/* aFlsSectorFlags */
static const uint8 FlsConfigSet_aFlsSectorFlags[2U] =
{
    0U,  /* FlsSector_0 */
    0U   /* FlsSector_1 */
};

#define FLS_STOP_SEC_CONFIG_DATA_8
#include "Fls_MemMap.h"



#define FLS_START_SEC_CONFIG_DATA_UNSPECIFIED
#include "Fls_MemMap.h"

/* aFlsSectorEndAddr */
static const Fls_AddressType FlsConfigSet_aFlsSectorEndAddr[2U] =
{
    (Fls_AddressType)2047U,  /* FlsSector_0 */
    (Fls_AddressType)4095U   /* FlsSector_1 */
};

/* paSectorSize */
static const Fls_LengthType FlsConfigSet_aFlsSectorSize[2U] =
{
    (Fls_LengthType)2048U,  /* FlsSector_0 */
    (Fls_LengthType)2048U   /* FlsSector_1 */
};

/* paSectorPageSize */
static const Fls_LengthType FlsConfigSet_aFlsSectorPageSize[2U] =
{
    (Fls_LengthType)8U,  /* FlsSector_0 */
    (Fls_LengthType)8U   /* FlsSector_1 */
};

/* Info structure (reg prot, ecc trigger, etc) for each internal flash sector. */
static const Fls_Flash_InternalSectorInfoType FlsSector_0_FlsConfigSet_sInternalSectorInfo =
{
    (FLS_DATA_FLASH_BASE_ADDR + 0x000000UL),                         /* pSectorStartAddressPtr */
    0U                                                               /* Sector location to calculate cfgCRC */
};

static const Fls_Flash_InternalSectorInfoType FlsSector_1_FlsConfigSet_sInternalSectorInfo =
{
    (FLS_DATA_FLASH_BASE_ADDR + 0x000800UL),                         /* pSectorStartAddressPtr */
    1U                                                               /* Sector location to calculate cfgCRC */
};


/* FLASH physical sectorization description */
static const Fls_Flash_InternalSectorInfoType * const FlsConfigSet_aSectorList[2U] =
{
    &FlsSector_0_FlsConfigSet_sInternalSectorInfo,  /* FLS_DATA_ARRAY_0_BLOCK_1_S000 */
    &FlsSector_1_FlsConfigSet_sInternalSectorInfo   /* FLS_DATA_ARRAY_0_BLOCK_1_S001 */
};

/* paHwCh */
static const Fls_HwChType FlsConfigSet_paHwCh[2U] =
{
    FLS_CH_INTERN,  /* FlsSector_0 */
    FLS_CH_INTERN   /* FlsSector_1 */
};

/* paSectorHwAddress */
static const Fls_AddressType FlsConfigSet_paSectorHwAddress[2U] =
{
    (Fls_AddressType)0U,  /* FlsSector_0 */
    (Fls_AddressType)0U   /* FlsSector_1 */
};



/**
* @brief        Structure used to set function pointers notification, working mode
*/
/* Fls module initialization data (FlsConfigSet)*/
const Fls_ConfigType Fls_Config =
{
#if (STD_ON == FLS_AC_LOAD_ON_JOB_START)
    (Fls_AcErasePtrType)&_ERASE_FUNC_ADDRESS_,                       /* FlsAcErase */
    (Fls_AcWritePtrType)&_WRITE_FUNC_ADDRESS_,                       /* FlsAcWrite */
#endif
    NULL_PTR,                                                        /* FlsACCallback */
    NULL_PTR,                                                        /* FlsJobEndNotification */
    NULL_PTR,                                                        /* FlsJobErrorNotification */
#if (STD_ON == FLS_ECC_CHECK_BY_AUTOSAR_OS)
    NULL_PTR,                                                        /* FlsReadFunctionCallout */
#endif
    MEMIF_MODE_SLOW,                                                 /* FlsDefaultMode */
    1024U,                                                           /* FlsMaxReadFastMode */
    512U,                                                            /* FlsMaxReadNormalMode */
    256U,                                                            /* FlsMaxWriteFastMode */
    8U,                                                              /* FlsMaxWriteNormalMode */
    2U,                                                              /* FlsSectorCount */
    &FlsConfigSet_aFlsSectorEndAddr,                                 /* (*paSectorEndAddr)[] */
    &FlsConfigSet_aFlsSectorSize,                                    /* (*paSectorSize)[] */
    &FlsConfigSet_aSectorList,                                       /* (*pSectorList)[] */
    &FlsConfigSet_aFlsSectorFlags,                                   /* (*paSectorFlags)[] */
    &FlsConfigSet_aFlsSectorPageSize,                                /* (*paSectorPageSize)[] */
    &FlsConfigSet_paHwCh,                                            /* (*paHwCh)[] */
    &FlsConfigSet_paSectorHwAddress,                                 /* (*paSectorHwAddress)[] */
    NULL_PTR,                                                        /* FlsQspiConfig */
    &FlsConfigSet_InitCfg,                                           /* FlsInternalConfig */
#if (STD_ON == FLS_CHECK_CFG_CRC)
    47700U                                                           /* configCrc */
#endif
};


#define FLS_STOP_SEC_CONFIG_DATA_UNSPECIFIED
#include "Fls_MemMap.h"


#ifdef __cplusplus
}
#endif

/** @}*/

