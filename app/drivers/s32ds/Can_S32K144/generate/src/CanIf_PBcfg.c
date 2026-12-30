/*==================================================================================================
*   Project              : RTD AUTOSAR 4.7
*   Platform             : CORTEXM
*   Peripheral           : generic
*   Dependencies         : 
*
*   Autosar Version      : 4.7.0
*   Autosar Revision     : ASR_REL_4_7_REV_0000
*   Autosar Conf.Variant :
*   SW Version           : 3.0.0
*   Build Version        : S32K1_RTD_3_0_0_QLP08_D2612_ASR_REL_4_7_REV_0000_20261216
*
*   Copyright 2020-2026 NXP
*
*   NXP Confidential. This software is owned or controlled by NXP and may only be
*   used strictly in accordance with the applicable license terms. By expressly
*   accepting such terms or by downloading, installing, activating and/or otherwise
*   using the software, you are agreeing that you have read, and that you agree to
*   comply with and are bound by, such license terms. If you do not agree to be
*   bound by the applicable license terms, then you may not retain, install,
*   activate or otherwise use the software.
==================================================================================================*/
/**
*   @file    CanIf_PBcfg.c
*   @version 3.0.0
*
*   @brief   AUTOSAR CanIf - module interface
*   @details Configuration Structures for PostBuild
*
*   @addtogroup CANIF_DRIVER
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
#include "CanIf.h"
/*==================================================================================================
*                              SOURCE FILE VERSION INFORMATION
==================================================================================================*/
#define CANIF_VENDOR_ID_PBCFG_C                      43
#define CANIF_AR_RELEASE_MAJOR_VERSION_PBCFG_C       4
#define CANIF_AR_RELEASE_MINOR_VERSION_PBCFG_C       7
#define CANIF_AR_RELEASE_REVISION_VERSION_PBCFG_C    0
#define CANIF_SW_MAJOR_VERSION_PBCFG_C               3
#define CANIF_SW_MINOR_VERSION_PBCFG_C               0
#define CANIF_SW_PATCH_VERSION_PBCFG_C               0
/*==================================================================================================
*                                     FILE VERSION CHECKS
==================================================================================================*/

/*==================================================================================================
*                                      GLOBAL VARIABLES
==================================================================================================*/

/*==================================================================================================
*                                   GLOBAL FUNCTION PROTOTYPES
==================================================================================================*/

/*==================================================================================================
*                          LOCAL TYPEDEFS (STRUCTURES, UNIONS, ENUMS)
==================================================================================================*/

/*==================================================================================================
*                                      LOCAL CONSTANTS
==================================================================================================*/

#define CANIF_START_SEC_CONFIG_DATA_UNSPECIFIED
#include "CanIf_MemMap.h"



/* Upper-layer callbacks, defined in hal/pal/s32k144/mcal/hal_comm_mcal.c. */
extern void amboot_canif_rx_indication(PduIdType RxPduId, const PduInfoType *PduInfoPtr);
extern void amboot_canif_tx_confirmation(PduIdType TxPduId, Std_ReturnType result);

/* RX PDU 0: request frame 0x682, received through HOH 0 (exact hardware filter). */
static const CanIf_RxPduType CanIf_aRxPdu[1U] =
{
    {
        /* .PduId */            (PduIdType)0U,
        /* .PduLengthCheck */   (boolean)TRUE,
        /* .PduLength */        (uint16)8U,
        /* .CanIfCtrlId */      (uint8)0U,
        /* .UserRxIndication */ amboot_canif_rx_indication
    }
};

/* TX PDU 0: response frame 0x602, sent through HOH 1 (Can_43 TX mailbox). */
static const CanIf_TxPduType CanIf_aTxPdu[1U] =
{
    {
        /* .PduId */                (PduIdType)0U,
        /* .CanId */                (Can_IdType)0x602U,
        /* .CanFrameType */         CANIF_STANDARD_CAN,
        /* .CanHth */               (Can_HwHandleType)1U,
        /* .CanIfCtrlId */          (uint8)0U,
        /* .UserTxConfirmation */   amboot_canif_tx_confirmation
    }
};

/* Here is the configuration related to Can_43_FLEXCAN Driver */
static const CanIf_RxPduType * const CanIf_Can_43_FLEXCAN_HohToRxPduMapping[2U] =
{
    &CanIf_aRxPdu[0U],
    NULL_PTR
};
static const CanIf_CanDrvConfigType CanIf_Can_43_FLEXCAN_DrvConfig = 
{
    /* .HohToRxPduMappingPtr */
    CanIf_Can_43_FLEXCAN_HohToRxPduMapping
};

static const CanIf_CanDrvConfigType * const CanIf_CanDrvConfig[1U] =
{
    &CanIf_Can_43_FLEXCAN_DrvConfig
};

const CanIf_ConfigType CanIf_Config =
{
    /* .NumRxPdu */
    (uint8)1U,
    /* .NumTxPdu */
    (uint8)1U,
    CanIf_CanDrvConfig,
    /* .CanIf_RxPduConfigPtr */
    CanIf_aRxPdu,
    /* .CanIf_TxPduConfigPtr */
    CanIf_aTxPdu
};

#define CANIF_STOP_SEC_CONFIG_DATA_UNSPECIFIED
#include "CanIf_MemMap.h"

#ifdef __cplusplus
}
#endif

/** @} */

