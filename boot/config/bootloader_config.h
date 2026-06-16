#ifndef BOOTLOADER_CONFIG_H
#define BOOTLOADER_CONFIG_H

#include <stdint.h>

/* ── Auto-select chip config based on CHIP_ define ── */
#if defined(CHIP_S32K144)
#include "config/chip_S32K144.h"
#elif defined(CHIP_SIM)
#include "config/chip_sim.h"
#elif defined(CHIP_STM32)
/* TODO: create config/chip_STM32.h */
#error "STM32 chip config not yet defined — create config/chip_STM32.h"
#elif defined(CHIP_TC3XX)
/* TODO: create config/chip_TC3XX.h */
#error "TC3XX chip config not yet defined — create config/chip_TC3XX.h"
#elif defined(CHIP_S32G)
/* TODO: create config/chip_S32G.h */
#error "S32G chip config not yet defined — create config/chip_S32G.h"
#else
#error "Unknown CHIP — define via -DCHIP_xxx or add config/chip_xxx.h"
#endif

/* ── Derive bootloader config from chip definitions ── */
#define BL_FLASH_BASE            CHIP_FLASH_BASE
#define BL_FLASH_SIZE            CHIP_BL_SIZE
#define BL_APP_BASE              CHIP_APP_BASE
#define BL_APP_MAX_SIZE          CHIP_APP_MAX_SIZE
#define BL_BLOCK_SIZE            CHIP_SECTOR_SIZE
#define BL_TRANSFER_BLOCK_SIZE   CHIP_SECTOR_SIZE

/* ── App validity marker at last 4 bytes of app region ── */
#define BL_APP_MAGIC             0xDEADBEEFu
#define BL_APP_FLAG_ADDR         (BL_APP_BASE + BL_APP_MAX_SIZE - 4u)

/* ── CAN ID configuration ── */
#define BL_CAN_PHY_REQUEST_ID    0x7DFu
#define BL_CAN_FUNC_REQUEST_ID   0x7DFu
#define BL_CAN_RESPONSE_ID       0x7CFu
#define BL_CAN_ID_EXTENDED       0u       /* 0=11-bit std, 1=29-bit ext */

/* ── CAN-FD configuration ── */
#define BL_CANFD_BITRATE_SWITCH  1u       /* enable BRS */
#define BL_CANFD_MAX_DLC         64u
#define BL_CANFD_PADDING         0xFFu

/* ── ISO-TP timing (ms) ── */
#define BL_TP_N_AS_MS            1000u    /* sender frame timeout */
#define BL_TP_N_BS_MS            1000u    /* sender FC timeout */
#define BL_TP_N_CS_MS            1000u    /* sender CF timeout */
#define BL_TP_N_AR_MS            1000u    /* receiver FC timeout */
#define BL_TP_N_BR_MS            1000u    /* receiver CF timeout */
#define BL_TP_N_CR_MS            1000u    /* receiver CF timeout */
#define BL_TP_STMIN_MS           0u       /* min separation time */
#define BL_TP_BLOCKSIZE          0u       /* 0 = unlimited */

/* ── UDS session timing (ms) ── */
#define BL_S3SERVER_TIMEOUT_MS   5000u
#define BL_P2SERVER_TIMEOUT_MS   50u
#define BL_P2STAR_TIMEOUT_MS     5000u

#endif /* BOOTLOADER_CONFIG_H */
