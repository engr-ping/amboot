/*
 * aboot - compile-time configuration.
 *
 * Platform-specific memory layout and board options are selected by defining
 * one of ABOOT_PLATFORM_S32K144 or ABOOT_PLATFORM_SIM at build time.
 */
#ifndef ABOOT_CONFIG_H
#define ABOOT_CONFIG_H

#if defined(ABOOT_PLATFORM_S32K144)
#include "aboot_config_s32k144.h"
#elif defined(ABOOT_PLATFORM_SIM)
#include "aboot_config_sim.h"
#else
#error "Define ABOOT_PLATFORM_S32K144 or ABOOT_PLATFORM_SIM"
#endif

/* ------------------------------------------------------------------------- */
/* BootManager contract                                                      */
/* ------------------------------------------------------------------------- */
#define ABOOT_BOOT_MGR_STRUCT_MAGIC      0xA5A55A5AUL
#define ABOOT_BOOT_MGR_STRUCT_MAGIC_INV  (ABOOT_BOOT_MGR_STRUCT_MAGIC ^ 0xFFFFFFFFUL)

#define ABOOT_BOOT_REQ_NONE              0x00000000UL
#define ABOOT_BOOT_REQ_UPGRADE           0x5A5AA5A5UL
#define ABOOT_BOOT_REQ_UPGRADE_INV       (ABOOT_BOOT_REQ_UPGRADE ^ 0xFFFFFFFFUL)

/* Pending UDS 0x11 positive response that the PBL sends after resetting into
 * flash mode.  The values are the ECUReset sub-function bytes. */
#define ABOOT_BOOT_RESET_RSP_NONE        0x00000000UL
#define ABOOT_BOOT_RESET_RSP_HARD        0x00000001UL
#define ABOOT_BOOT_RESET_RSP_KEY_OFF_ON  0x00000002UL
#define ABOOT_BOOT_RESET_RSP_SOFT        0x00000003UL

#define ABOOT_BOOT_MAX_ATTEMPTS          3U

/* PBL start-up window: the upgrade flag is checked every 1 ms tick for this
 * many ticks before the normal boot decision.  The window uses only a busy
 * wait on the core cycle counter (no peripheral).  The clock at reset is
 * SIRC 8 MHz; it is used to convert 1 ms into cycles. */
#ifndef ABOOT_BOOT_WINDOW_MS
#define ABOOT_BOOT_WINDOW_MS             20U
#endif
#ifndef ABOOT_BOOT_RESET_CLOCK_HZ
#define ABOOT_BOOT_RESET_CLOCK_HZ        8000000UL
#endif
#define ABOOT_BOOT_MGR_INVALID_APP       0xFFFFFFFFUL
#define ABOOT_BOOT_MGR_SIZE              64U
#define ABOOT_MAX_APPS                   8U

/* ------------------------------------------------------------------------- */
/* Application image contract                                                */
/* ------------------------------------------------------------------------- */
#define ABOOT_APP_VALID_MAGIC            0x55AA55AAUL
#define ABOOT_APP_VECTOR_WORDS           2U

/* ------------------------------------------------------------------------- */
/* Optional persistent mirror                                                */
/* ------------------------------------------------------------------------- */
#define ABOOT_PERSIST_MAGIC              0x7E7E8181UL
#define ABOOT_PERSIST_MAGIC_INV          (ABOOT_PERSIST_MAGIC ^ 0xFFFFFFFFUL)
#ifndef ABOOT_PERSIST_ENABLED
#define ABOOT_PERSIST_ENABLED            0
#endif

/* ------------------------------------------------------------------------- */
/* Transport / protocol                                                      */
/* ------------------------------------------------------------------------- */
#ifndef ABOOT_TP_BUFFER_SIZE
#define ABOOT_TP_BUFFER_SIZE             4096U
#endif
#ifndef ABOOT_CAN_REQUEST_ID
#define ABOOT_CAN_REQUEST_ID             0x682UL
#endif
#ifndef ABOOT_CAN_RESPONSE_ID
#define ABOOT_CAN_RESPONSE_ID            0x602UL
#endif
#ifndef ABOOT_CAN_EXTENDED
#define ABOOT_CAN_EXTENDED               0U
#endif
#ifndef ABOOT_CAN_FD_ENABLED
#define ABOOT_CAN_FD_ENABLED             0U
#endif

#define ABOOT_UDS_S3_TIMEOUT_MS          5000UL
#define ABOOT_UDS_P2_TIMEOUT_MS          50UL
#define ABOOT_UDS_P2_STAR_TIMEOUT_MS     5000UL
#define ABOOT_UDS_MAX_BLOCK_LENGTH       1024U

/* Placeholder security algorithm.  Replace with a project-specific
 * seed/key implementation before production. */
#define ABOOT_SECURITY_SEED              0x12345678UL
#define ABOOT_SECURITY_KEY_MASK          0xA5A55A5AUL

/* TEST BUILDS ONLY: 1 = skip the SecurityAccess gate for RequestDownload (0x34),
 * TransferData (0x36), TransferExit (0x37) and RoutineControl (0x31).  Set by the
 * CMake option ABOOT_SKIP_SECURITY_TEST.  Must stay 0 for production images. */
#ifndef ABOOT_SKIP_SECURITY
#define ABOOT_SKIP_SECURITY              0
#endif

/* Require a CRC value in RequestTransferExit (0x37).  Disabled by default so
 * that simple testers can finish a download without a trailer. */
#ifndef ABOOT_REQUIRE_DOWNLOAD_CRC
#define ABOOT_REQUIRE_DOWNLOAD_CRC       0
#endif

/* Erase an application slot automatically on RequestDownload.  The reference
 * flow uses RoutineControl 0x31 0xFF00 instead. */
#ifndef ABOOT_AUTO_ERASE_ON_DOWNLOAD
#define ABOOT_AUTO_ERASE_ON_DOWNLOAD     1
#endif

/* ------------------------------------------------------------------------- */
/* Build target                                                              */
/* ------------------------------------------------------------------------- */
#if defined(ABOOT_TARGET_SBL)
#define ABOOT_IS_PBL                     0
#else
#define ABOOT_IS_PBL                     1
#endif

/* ------------------------------------------------------------------------- */
/* Platform hooks                                                            */
/* ------------------------------------------------------------------------- */
#ifndef ABOOT_FLASH_TIMEOUT_LOOPS
#define ABOOT_FLASH_TIMEOUT_LOOPS        2000000UL
#endif
#ifndef ABOOT_CAN_TIMEOUT_LOOPS
#define ABOOT_CAN_TIMEOUT_LOOPS          2000000UL
#endif
#ifndef ABOOT_WDOG_ENABLE
#define ABOOT_WDOG_ENABLE                0
#endif

#endif /* ABOOT_CONFIG_H */
