/*
 * amboot (auto mcu bootloader) - compile-time configuration.
 *
 * Platform-specific memory layout and board options are selected by defining
 * one of AMBOOT_PLATFORM_S32K144 or AMBOOT_PLATFORM_SIM at build time.
 */
#ifndef AMBOOT_CONFIG_H
#define AMBOOT_CONFIG_H

#if defined(AMBOOT_PLATFORM_S32K144)
#include "ambootcfg_s32k144.h"
#elif defined(AMBOOT_PLATFORM_SIM)
#include "ambootcfg_sim.h"
#else
#error "Define AMBOOT_PLATFORM_S32K144 or AMBOOT_PLATFORM_SIM"
#endif

/* ------------------------------------------------------------------------- */
/* PBL start-up window (boot only)                                           */
/* ------------------------------------------------------------------------- */
/* The upgrade flag is checked every 1 ms tick for this many ticks before the
 * normal boot decision.  The window uses only a busy wait on the core cycle
 * counter (no peripheral).  The clock at reset is SIRC 8 MHz. */
#ifndef AMBOOT_BOOT_WINDOW_MS
#define AMBOOT_BOOT_WINDOW_MS             20U
#endif
#ifndef AMBOOT_BOOT_RESET_CLOCK_HZ
#define AMBOOT_BOOT_RESET_CLOCK_HZ        8000000UL
#endif

/* ------------------------------------------------------------------------- */
/* Application image contract                                                */
/* ------------------------------------------------------------------------- */
#define AMBOOT_APP_VALID_MAGIC            0x55AA55AAUL
#define AMBOOT_APP_VECTOR_WORDS           2U
#define AMBOOT_FINGERPRINT_SIZE           30U
#define AMBOOT_FINGERPRINT_STORAGE_SIZE   32U

#if (AMBOOT_APP2_BASE + AMBOOT_APP2_SIZE > AMBOOT_FINGERPRINT_ADDR) || \
    (AMBOOT_FINGERPRINT_ADDR % AMBOOT_FLASH_SECTOR_SIZE != 0U) || \
    (AMBOOT_FINGERPRINT_ADDR + AMBOOT_FLASH_SECTOR_SIZE > AMBOOT_PERSIST_ADDR)
#error "Invalid F107 sector placement"
#endif

/* ------------------------------------------------------------------------- */
/* Optional persistent mirror                                                */
/* ------------------------------------------------------------------------- */
#define AMBOOT_PERSIST_MAGIC              0x7E7E8181UL
#define AMBOOT_PERSIST_MAGIC_INV          (AMBOOT_PERSIST_MAGIC ^ 0xFFFFFFFFUL)
#ifndef AMBOOT_PERSIST_ENABLED
#define AMBOOT_PERSIST_ENABLED            0
#endif

/* ------------------------------------------------------------------------- */
/* Transport / protocol                                                      */
/* ------------------------------------------------------------------------- */
#ifndef AMBOOT_TP_BUFFER_SIZE
#define AMBOOT_TP_BUFFER_SIZE             4096U
#endif
#ifndef AMBOOT_CAN_REQUEST_ID
#define AMBOOT_CAN_REQUEST_ID             0x682UL
#endif
#ifndef AMBOOT_CAN_RESPONSE_ID
#define AMBOOT_CAN_RESPONSE_ID            0x602UL
#endif
#ifndef AMBOOT_CAN_EXTENDED
#define AMBOOT_CAN_EXTENDED               0U
#endif
#ifndef AMBOOT_CAN_FD_ENABLED
#define AMBOOT_CAN_FD_ENABLED             0U
#endif

#define AMBOOT_UDS_S3_TIMEOUT_MS          5000UL
#define AMBOOT_UDS_P2_TIMEOUT_MS          50UL
#define AMBOOT_UDS_P2_STAR_TIMEOUT_MS     5000UL
#define AMBOOT_UDS_MAX_BLOCK_LENGTH       1024U

#define AMBOOT_SECURITY_REQUEST_SEED      0x07U
#define AMBOOT_SECURITY_SEND_KEY          0x08U
#define AMBOOT_SECURITY_SIZE              16U
#define AMBOOT_SECURITY_MAX_ATTEMPTS      3U
#define AMBOOT_SECURITY_DELAY_MS          10000UL

/* TEST BUILDS ONLY: 1 = skip the SecurityAccess gate for RequestDownload (0x34),
 * TransferData (0x36), TransferExit (0x37) and RoutineControl (0x31).  Set by the
 * CMake option AMBOOT_SKIP_SECURITY_TEST.  Must stay 0 for production images. */
#ifndef AMBOOT_SKIP_SECURITY
#define AMBOOT_SKIP_SECURITY              0
#endif

#define AMBOOT_AUTO_ERASE_ON_DOWNLOAD     0
#ifndef AMBOOT_CS_SIGNATURE_ENABLED
#define AMBOOT_CS_SIGNATURE_ENABLED       0
#endif
#if AMBOOT_CS_SIGNATURE_ENABLED
#error "CS signature validation must be implemented before enabling signed images"
#endif

/* ------------------------------------------------------------------------- */
/* Platform hooks                                                            */
/* ------------------------------------------------------------------------- */
#ifndef AMBOOT_FLASH_TIMEOUT_LOOPS
#define AMBOOT_FLASH_TIMEOUT_LOOPS        2000000UL
#endif
#ifndef AMBOOT_CAN_TIMEOUT_LOOPS
#define AMBOOT_CAN_TIMEOUT_LOOPS          2000000UL
#endif
#ifndef AMBOOT_WDOG_ENABLE
#define AMBOOT_WDOG_ENABLE                0
#endif

#endif /* AMBOOT_CONFIG_H */
