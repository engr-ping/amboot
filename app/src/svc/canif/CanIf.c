#include "CanIf.h"
#include "Uds_Cfg.h"
#include <string.h>

/*=========================================================
 * Static configuration & state
 *=========================================================*/

/** Static TX-PDU table */
static const CanIf_TxPduType CanIf_TxPduTable[] = {
    { CANIF_TX_PDU_UDS_RESP, UDS_TX_CAN_ID, FALSE, FALSE },
    { CANIF_TX_PDU_TEMP,     0x101u,         FALSE, FALSE },
    { CANIF_TX_PDU_SPEED,    0x201u,         FALSE, FALSE },
};

#define CANIF_TX_PDU_COUNT  (sizeof(CanIf_TxPduTable) / sizeof(CanIf_TxPduTable[0]))

/** Static RX routing table */
static const CanIf_RxRoutingType CanIf_RxRouteTable[] = {
    { CANIF_RX_ID_UDS_PHYS, 0x7FFu, FALSE, CANIF_TARGET_UDS, CANIF_RX_PDU_UDS_REQ },
    { CANIF_RX_ID_UDS_FUNC, 0x7FFu, FALSE, CANIF_TARGET_UDS, CANIF_RX_PDU_UDS_REQ },
    { CANIF_RX_ID_TEMP,     0x7FFu, FALSE, CANIF_TARGET_COM, CANIF_RX_PDU_TEMP     },
    { CANIF_RX_ID_SPEED,    0x7FFu, FALSE, CANIF_TARGET_COM, CANIF_RX_PDU_SPEED    },
};

#define CANIF_RX_ROUTE_COUNT  (sizeof(CanIf_RxRouteTable) / sizeof(CanIf_RxRouteTable[0]))

/** Pointer to active configuration */
static const CanIf_ConfigType *CanIf_ConfigPtr = NULL;

/** Per-controller state */
#define CANIF_MAX_CONTROLLERS  4
static CanIf_ControllerModeType CanIf_ControllerMode[CANIF_MAX_CONTROLLERS];

/** Per-PDU mode */
static CanIf_PduModeType CanIf_PduMode[CANIF_TX_PDU_COUNT];

/** TX queues */
static Osal_QueueHandle CanIf_TxQueue[CANIF_TX_PDU_COUNT];

/** Shared-state mutex */
static Osal_MutexHandle CanIf_Mutex;

/*-------------------------------------------------------
 * Internal: look up TX PDU config by txPduId
 *-------------------------------------------------------*/
static const CanIf_TxPduType *CanIf_LookupTxPdu(uint16_t txPduId)
{
    uint16_t i;
    for (i = 0u; i < CANIF_TX_PDU_COUNT; i++) {
        if (CanIf_TxPduTable[i].txPduId == txPduId) {
            return &CanIf_TxPduTable[i];
        }
    }
    return NULL;
}

/*=========================================================
 * Internal VHAL RX callback
 *=========================================================*/
static void CanIf_VhalRxCallback(uint8_t channel, const Can_MessageType *msg)
{
    uint16_t i;

    (void)channel;

    if (msg == NULL) {
        return;
    }

    for (i = 0u; i < CANIF_RX_ROUTE_COUNT; i++) {
        const CanIf_RxRoutingType *entry = &CanIf_RxRouteTable[i];

        if ((msg->id & entry->canIdMask) == (entry->canId & entry->canIdMask)) {
            if (entry->isExtended && !msg->isExtended) {
                continue;
            }

            if (entry->targetModule == CANIF_TARGET_UDS) {
                Uds_RxIndication(msg);
            } else if (entry->targetModule == CANIF_TARGET_COM) {
                Com_RxIndication(entry->targetPduId, msg);
            }
        }
    }
}

/*-------------------------------------------------------
 * Public API
 *-------------------------------------------------------*/

void CanIf_Init(const CanIf_ConfigType *config)
{
    uint8_t ch;

    CanIf_ConfigPtr = config;

    for (ch = 0u; ch < CANIF_MAX_CONTROLLERS; ch++) {
        CanIf_ControllerMode[ch] = CANIF_CS_STOPPED;
    }

    for (ch = 0u; ch < (uint8_t)CANIF_TX_PDU_COUNT; ch++) {
        CanIf_PduMode[ch] = CANIF_ONLINE;
        CanIf_TxQueue[ch] = Osal_QueueCreate(CANIF_TX_QUEUE_DEPTH, sizeof(Can_MessageType));
    }

    CanIf_Mutex = Osal_MutexCreate();

    for (ch = 0u; ch < CANIF_MAX_CONTROLLERS && ch < CAN_CHANNEL_COUNT; ch++) {
        Vhal_Can_RegisterRxCallback(ch, CanIf_VhalRxCallback);
        CanIf_ControllerMode[ch] = CANIF_CS_STARTED;
    }
}

void CanIf_RxIndication(uint8_t channel, const Can_MessageType *msg)
{
    CanIf_VhalRxCallback(channel, msg);
}

Std_ReturnType CanIf_Transmit(uint16_t txPduId, const Can_MessageType *msg)
{
    const CanIf_TxPduType *pduCfg;
    Std_ReturnType         ret = E_NOT_OK;
    Can_MessageType        vhalMsg;

    pduCfg = CanIf_LookupTxPdu(txPduId);
    if (pduCfg == NULL) {
        return E_NOT_OK;
    }

    if (msg == NULL) {
        return E_NOT_OK;
    }

    Osal_MutexTake(CanIf_Mutex, 1000u);
    if (CanIf_PduMode[txPduId] != CANIF_ONLINE) {
        Osal_MutexGive(CanIf_Mutex);
        return E_NOT_OK;
    }
    Osal_MutexGive(CanIf_Mutex);

    vhalMsg.id         = pduCfg->canId;
    vhalMsg.isExtended = pduCfg->isExtended;
    vhalMsg.isCanFd    = pduCfg->isCanFd;
    vhalMsg.dlc        = msg->dlc;
    memcpy(vhalMsg.data, msg->data, msg->dlc);

    if (Vhal_Can_Transmit(0u, &vhalMsg) == VH_OK) {
        ret = E_OK;
    }

    return ret;
}

void CanIf_TxConfirmation(uint16_t txPduId)
{
    (void)txPduId;
}

void CanIf_SetControllerMode(uint8_t channel, CanIf_ControllerModeType mode)
{
    if (channel >= CANIF_MAX_CONTROLLERS) {
        return;
    }

    Osal_MutexTake(CanIf_Mutex, 1000u);
    CanIf_ControllerMode[channel] = mode;
    Osal_MutexGive(CanIf_Mutex);
}

void CanIf_SetPduMode(uint16_t pduId, CanIf_PduModeType mode)
{
    Osal_MutexTake(CanIf_Mutex, 1000u);
    CanIf_PduMode[pduId] = mode;
    Osal_MutexGive(CanIf_Mutex);
}
