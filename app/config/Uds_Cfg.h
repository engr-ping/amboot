#ifndef UDS_CFG_H
#define UDS_CFG_H

#include "Platform.h"

/*============================================================
 *  UDS configuration
 *============================================================*/

/* CAN IDs (fixed; aligned with aboot default functional request/response) */
#define UDS_RX_CAN_ID_PHYS     (0x732u)   /* Physical request */
#define UDS_RX_CAN_ID_FUNC     (0x7DFu)   /* Functional request  */
#define UDS_TX_CAN_ID          (0x7CFu)   /* Response (aboot default) */

/* ECUReset (0x11) positive response location:
 *   1 = defer 0x51 <sub> to the PBL after the reset into flash mode (default)
 *   0 = App sends 0x51 <sub> itself before resetting */
#ifndef UDS_RESET_RESPONSE_IN_BOOT
#define UDS_RESET_RESPONSE_IN_BOOT (1u)
#endif

/* Timeouts (ms) — ISO 14229 defaults */
#define UDS_P2_TIMEOUT_MS      (50u)      /* P2: server response time */
#define UDS_P2STAR_TIMEOUT_MS  (5000u)    /* P2*: extended response  */
#define UDS_S3_TIMEOUT_MS      (5000u)    /* S3: session timeout   */

/* Session timing response bytes (big-endian, 1 ms/bit) */
#define UDS_P2_HI              ((uint8_t)((UDS_P2_TIMEOUT_MS >> 8) & 0xFFu))
#define UDS_P2_LO              ((uint8_t)((UDS_P2_TIMEOUT_MS >> 0) & 0xFFu))
#define UDS_P2STAR_HI          ((uint8_t)((UDS_P2STAR_TIMEOUT_MS >> 8) & 0xFFu))
#define UDS_P2STAR_LO          ((uint8_t)((UDS_P2STAR_TIMEOUT_MS >> 0) & 0xFFu))

/* UDS buffers (single-frame max = 7 data bytes for classic CAN) */
#define UDS_REQ_BUFFER_SIZE    (8u)
#define UDS_RESP_BUFFER_SIZE   (8u)

#endif /* UDS_CFG_H */
