#ifndef CANIF_H
#define CANIF_H

#include "Platform.h"
#include "Platform_Cfg.h"
#include "Vhal_Can.h"
#include "CanIf_Types.h"
#include "CanIf_Cfg.h"
#include "Osal.h"

/*-------------------------------------------------------
 * Initialise CanIf module.  Stores the configuration
 * pointer, initialises controller state and TX queues,
 * then registers the internal RX callback with VHAL.
 *-------------------------------------------------------*/
void CanIf_Init(const CanIf_ConfigType *config);

/*-------------------------------------------------------
 * RX indication — called by VHAL CAN RX interrupt / task.
 * Routes the received frame to the upper layer (UDS or
 * Com) according to the static RX routing table.
 *-------------------------------------------------------*/
void CanIf_RxIndication(uint8_t channel, const Can_MessageType *msg);

/*-------------------------------------------------------
 * Transmit request — upper layer calls this to send a
 * CAN frame.  Looks up the TX PDU config, fills the
 * message descriptor and hands it to VHAL.
 *
 * Returns: E_OK  – frame accepted
 *          E_NOT_OK – invalid PDU or VHAL failure
 *-------------------------------------------------------*/
Std_ReturnType CanIf_Transmit(uint16_t txPduId, const Can_MessageType *msg);

/*-------------------------------------------------------
 * TX confirmation — called by VHAL when a frame has been
 * successfully sent on the bus.  (Stub — can be extended
 * to notify upper layers.)
 *-------------------------------------------------------*/
void CanIf_TxConfirmation(uint16_t txPduId);

/*-------------------------------------------------------
 * Controller mode control (STARTED / STOPPED / SLEEP).
 * Updates the internal state array; the actual hardware
 * transition is handled by VHAL.
 *-------------------------------------------------------*/
void CanIf_SetControllerMode(uint8_t channel, CanIf_ControllerModeType mode);

/*-------------------------------------------------------
 * PDU mode control for a given TX PDU (ONLINE / OFFLINE
 * / TX_OFFLINE).  PDUs in OFFLINE are silently dropped
 * at transmit time.
 *-------------------------------------------------------*/
void CanIf_SetPduMode(uint16_t pduId, CanIf_PduModeType mode);

#endif /* CANIF_H */
