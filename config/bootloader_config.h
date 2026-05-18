#ifndef BOOTLOADER_CONFIG_H
#define BOOTLOADER_CONFIG_H

#include <stdint.h>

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

/* ── Flash layout ── */
#define BL_FLASH_BASE            0x08000000u
#define BL_FLASH_SIZE            0x00008000u   /* 32 KB bootloader */
#define BL_APP_BASE              (BL_FLASH_BASE + BL_FLASH_SIZE)
#define BL_APP_MAX_SIZE          0x00078000u   /* 480 KB app */
#define BL_BLOCK_SIZE            4096u
#define BL_TRANSFER_BLOCK_SIZE   4096u

/* ── UDS session timing (ms) ── */
#define BL_S3SERVER_TIMEOUT_MS   5000u
#define BL_P2SERVER_TIMEOUT_MS   50u
#define BL_P2STAR_TIMEOUT_MS     5000u

/* ── App validity ── */
#define BL_APP_MAGIC             0xDEADBEEFu
#define BL_APP_FLAG_ADDR         (BL_APP_BASE + BL_APP_MAX_SIZE - 4u)

#endif /* BOOTLOADER_CONFIG_H */
