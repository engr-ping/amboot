#ifndef CANIF_TYPES_H
#define CANIF_TYPES_H

#include "Platform.h"
#include "Platform_Cfg.h"

/*=========================================================
 * Controller modes (AUTOSAR CanIf_ControllerModeType)
 *=========================================================*/
typedef enum {
    CANIF_CS_UNINIT  = 0,
    CANIF_CS_STOPPED = 1,
    CANIF_CS_STARTED = 2,
    CANIF_CS_SLEEP   = 3
} CanIf_ControllerModeType;

/*=========================================================
 * PDU channel modes
 *=========================================================*/
typedef enum {
    CANIF_OFFLINE    = 0,
    CANIF_ONLINE     = 1,
    CANIF_TX_OFFLINE = 2
} CanIf_PduModeType;

/*=========================================================
 * Upper-layer target modules
 *=========================================================*/
#define CANIF_TARGET_UDS  (0x01u)
#define CANIF_TARGET_COM  (0x02u)

/*=========================================================
 * RX routing entry
 *=========================================================*/
typedef struct {
    uint32_t canId;
    uint32_t canIdMask;
    uint8_t  isExtended;
    uint8_t  targetModule;   /* CANIF_TARGET_UDS / CANIF_TARGET_COM */
    uint16_t targetPduId;
} CanIf_RxRoutingType;

/*=========================================================
 * TX PDU configuration entry
 *=========================================================*/
typedef struct {
    uint16_t txPduId;
    uint32_t canId;
    uint8_t  isExtended;
    uint8_t  isCanFd;
} CanIf_TxPduType;

/*=========================================================
 * Top-level configuration container
 *=========================================================*/
typedef struct {
    const CanIf_RxRoutingType *rxRouteTable;
    uint16_t                   rxRouteCount;

    const CanIf_TxPduType     *txPduTable;
    uint16_t                   txPduCount;

    uint8_t                    controllerCount;
} CanIf_ConfigType;

/*=========================================================
 * Forward-declared upper-layer RX indication callbacks
 * (implemented outside CanIf)
 *=========================================================*/
extern void Uds_RxIndication(const Can_MessageType *pdu);
extern void Com_RxIndication(uint16_t pduId, const Can_MessageType *pdu);

#endif /* CANIF_TYPES_H */
