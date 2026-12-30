/*
 * amboot (auto mcu bootloader) - Ftfc_Fls_Ip post-build configuration for the S32K144 P-Flash.
 *
 * Hand-written equivalent of the RTD Fls module generate_PB output
 * (Ftfc_Fls_Ip_PBcfg.c).  No flash-access callouts: the SBL runs from RAM
 * and has no interrupt sources resident in P-Flash.
 */
#include "Ftfc_Fls_Ip_PBcfg.h"

const Ftfc_ConfigType FlsConfigSet_InitCfg =
{
    NULL_PTR,   /* startFlashAccessNotifPtr */
    NULL_PTR    /* finishedFlashAccessNotifPtr */
};
