#ifndef UDS_H
#define UDS_H

#include "Platform.h"
#include "Platform_Cfg.h"
#include "CanIf.h"
#include "Osal.h"
#include "Uds_Types.h"
#include "Uds_Cfg.h"

/*
 * UDS module public API.
 *
 * This is a minimal UDS server for APP side only:
 *   - Supports: DiagnosticSessionControl, ECUReset, TesterPresent,
 *               ReadDataByIdentifier, RoutineControl (JumpToBoot)
 *   - NOT supported: SecurityAccess, DTC, FlashWrite, IOControl, etc.
 */

/* ---- Lifecycle ---- */

void Uds_Init(void);


/* ---- Reception (called by CanIf) ---- */

void Uds_RxIndication(const Can_MessageType *msg);


/* ---- Periodic processing ---- */

void Uds_MainFunction(void);


/* ---- Transmission ---- */

void Uds_TxResponse(const uint8_t *data, uint8_t len);

void Uds_SendNegativeResponse(uint8_t sid, uint8_t nrc);


/* ---- Service handlers (non-static: declared in Uds.h, defined in respective .c) ---- */

void Uds_HandleSessionControl(const uint8_t *data, uint8_t len);
void Uds_HandleEcuReset(const uint8_t *data, uint8_t len);
void Uds_HandleTesterPresent(const uint8_t *data, uint8_t len);
void Uds_HandleReadDataById(const uint8_t *data, uint8_t len);
void Uds_HandleRoutineControl(const uint8_t *data, uint8_t len);


/* ---- Boot jump interface ---- */

void    Uds_BootJump_SetFlag(void);
uint8_t Uds_BootJump_GetFlag(void);
void    Uds_BootJump_Trigger(void);  /* call from RoutineControl handler */


/*
 * Module-internal session state — exposed as extern so that service
 * handler translation units (e.g. Uds_Session.c) can update it directly.
 */
extern Uds_SessionType Uds_SessionState;

/*
 * Module-internal reset-request flag — exposed so test code can verify it.
 * Set by Uds_HandleEcuReset or by Uds_MainFunction (after JumpToBoot response sent),
 * cleared by Uds_MainFunction.
 */
extern bool Uds_ResetRequested;


#endif /* UDS_H */
