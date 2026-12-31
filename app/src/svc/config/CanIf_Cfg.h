#ifndef CANIF_CFG_H
#define CANIF_CFG_H

#include "Platform.h"
#include "Uds_Cfg.h"

/*============================================================
 *  CANIF configuration
 *  Note: CANIF_TARGET_UDS/COM are defined in CanIf_Types.h
 *        to avoid duplication.
 *============================================================*/

/* UDS CAN IDs */
#define CANIF_RX_ID_UDS_PHYS  UDS_RX_CAN_ID_PHYS
#define CANIF_RX_ID_UDS_FUNC  UDS_RX_CAN_ID_FUNC

/* COM application message CAN IDs */
#define CANIF_RX_ID_TEMP      (0x100u)
#define CANIF_RX_ID_SPEED     (0x200u)

/* TX PDU IDs */
#define CANIF_TX_PDU_UDS_RESP (0u)
#define CANIF_TX_PDU_TEMP     (1u)
#define CANIF_TX_PDU_SPEED    (2u)

/* RX PDU IDs (for upper layer) */
#define CANIF_RX_PDU_UDS_REQ  (0u)
#define CANIF_RX_PDU_TEMP     (1u)
#define CANIF_RX_PDU_SPEED    (2u)

#endif /* CANIF_CFG_H */
