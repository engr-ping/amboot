#ifndef CAN_CFG_H
#define CAN_CFG_H

#include "Platform.h"
#include "Platform_Cfg.h"

/*============================================================
 *  CAN hardware channel configuration
 *============================================================*/

/* Nominal bit rate (arbitration phase) for each channel */
#define CAN_CH0_BAUDRATE       (500000u)   /* 500 kbps */
#define CAN_CH1_BAUDRATE       (500000u)   /* 500 kbps */

/* Data bit rate (CAN FD data phase) for each channel */
#define CAN_CH0_FD_BAUDRATE    (2000000u)  /* 2 Mbps */
#define CAN_CH1_FD_BAUDRATE    (2000000u)  /* 2 Mbps */

/* Sample point (nominal) — 0..1000 = 0..100.0%, 875 = 87.5% */
#define CAN_CH0_NOMINAL_SP     (875u)
#define CAN_CH1_NOMINAL_SP     (875u)

/* Sample point (FD data phase) */
#define CAN_CH0_FD_SP          (875u)
#define CAN_CH1_FD_SP          (875u)

#endif /* CAN_CFG_H */
