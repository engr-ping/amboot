#include "Com.h"
#include <string.h>

/*============================================================
 *  Static storage
 *============================================================*/

static const Com_ConfigType *Com_ConfigPtr = NULL;

#define COM_RX_PDU_COUNT 4u

typedef struct {
    uint8_t  data[64];
    uint8_t  dlc;
    bool     valid;
} Com_RxBufferType;

static Com_RxBufferType Com_RxBuffers[COM_RX_PDU_COUNT];
static Osal_MutexHandle Com_RxMutex;

/*============================================================
 *  Static TX CAN ID mapping table
 *============================================================*/

static const uint32_t Com_TxCanIdTable[] = {
    [COM_PDU_TEMP]  = 0x101u,
    [COM_PDU_SPEED] = 0x201u,
};

/*============================================================
 *  Com_Init
 *============================================================*/
void Com_Init(const Com_ConfigType *config)
{
    uint16_t i;

    Com_ConfigPtr = config;

    memset(Com_RxBuffers, 0, sizeof(Com_RxBuffers));
    for (i = 0u; i < COM_RX_PDU_COUNT; i++) {
        Com_RxBuffers[i].valid = false;
        Com_RxBuffers[i].dlc   = 0u;
    }

    Com_RxMutex = Osal_MutexCreate();
}

/*============================================================
 *  Com_RxIndication — called by CanIf
 *============================================================*/
void Com_RxIndication(uint16_t pduId, const Can_MessageType *pdu)
{
    if (pdu == NULL) {
        return;
    }

    if (pduId >= COM_RX_PDU_COUNT) {
        return;
    }

    (void)Osal_MutexTake(Com_RxMutex, 1000u);

    memcpy(Com_RxBuffers[pduId].data, pdu->data, pdu->dlc);
    Com_RxBuffers[pduId].dlc   = pdu->dlc;
    Com_RxBuffers[pduId].valid = true;

    (void)Osal_MutexGive(Com_RxMutex);
}

/*============================================================
 *  Com_Transmit
 *============================================================*/
Std_ReturnType Com_Transmit(uint16_t pduId, const uint8_t *data, uint8_t dlc)
{
    Can_MessageType msg;
    uint16_t        canifTxPduId;

    if (pduId >= COM_PDU_COUNT) {
        return E_NOT_OK;
    }

    if (data == NULL) {
        return E_NOT_OK;
    }

    if (dlc > 64u) {
        return E_NOT_OK;
    }

    /* Map Com TX PDU ID to CanIf TX PDU ID */
    switch (pduId) {
        case COM_PDU_TEMP:  canifTxPduId = CANIF_TX_PDU_TEMP;  break;
        case COM_PDU_SPEED: canifTxPduId = CANIF_TX_PDU_SPEED; break;
        default:            return E_NOT_OK;
    }

    memset(&msg, 0, sizeof(msg));
    msg.id         = Com_TxCanIdTable[pduId];
    msg.dlc        = dlc;
    msg.isExtended = FALSE;
    msg.isCanFd    = FALSE;
    memcpy(msg.data, data, dlc);

    return CanIf_Transmit(canifTxPduId, &msg);
}

/*============================================================
 *  Com_GetLatest — helper to retrieve stored RX data
 *============================================================*/
Std_ReturnType Com_GetLatest(uint16_t pduId, uint8_t *data, uint8_t *dlc)
{
    if (pduId >= COM_RX_PDU_COUNT) {
        return E_NOT_OK;
    }

    if ((data == NULL) || (dlc == NULL)) {
        return E_NOT_OK;
    }

    (void)Osal_MutexTake(Com_RxMutex, 1000u);

    if (Com_RxBuffers[pduId].valid) {
        memcpy(data, Com_RxBuffers[pduId].data, Com_RxBuffers[pduId].dlc);
        *dlc = Com_RxBuffers[pduId].dlc;
        (void)Osal_MutexGive(Com_RxMutex);
        return E_OK;
    }

    (void)Osal_MutexGive(Com_RxMutex);
    return E_NOT_OK;
}

/*============================================================
 *  Com_MainFunction — periodic processing (stub)
 *============================================================*/
void Com_MainFunction(void)
{
}
