#ifndef COM_H
#define COM_H

#include "Platform.h"
#include "Platform_Cfg.h"
#include "CanIf.h"
#include "Osal.h"

/*============================================================
 *  Type definitions
 *============================================================*/

typedef uint16_t Com_SignalIdType;

typedef struct {
    /* Placeholder — extend with signal descriptions,
     * routing tables, etc. as the module grows. */
    uint32_t dummy;
} Com_ConfigType;

/* TX PDU identifiers (must match CANIF_TX_PDU_* in CanIf_Cfg.h) */
typedef enum {
    COM_PDU_TEMP  = 1u,  /* CANIF_TX_PDU_TEMP  */
    COM_PDU_SPEED = 2u,  /* CANIF_TX_PDU_SPEED */
    COM_PDU_COUNT = 3u   /* Number of TX PDUs (0 is UDS_RESP, not in COM) */
} Com_TxPduIdType;


/*============================================================
 *  API declarations
 *============================================================*/

void              Com_Init(const Com_ConfigType *config);
void              Com_RxIndication(uint16_t pduId, const Can_MessageType *pdu);
Std_ReturnType    Com_Transmit(uint16_t pduId, const uint8_t *data, uint8_t dlc);
void              Com_MainFunction(void);

/* Helper: retrieve the latest received data for a given PDU */
Std_ReturnType    Com_GetLatest(uint16_t pduId, uint8_t *data, uint8_t *dlc);

#endif /* COM_H */
