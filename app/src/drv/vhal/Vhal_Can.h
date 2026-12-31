#ifndef VHAL_CAN_H
#define VHAL_CAN_H

#include "Platform.h"
#include "Platform_Cfg.h"

/*============================================================
 *  VHAL CAN status codes
 *============================================================*/
typedef enum {
    VH_OK     = 0,
    VH_NOT_OK = 1,
    VH_BUSY   = 2
} Vhal_StatusType;

/*============================================================
 *  CAN message descriptor
 *  Defined at VHAL level (lowest hardware abstraction) so
 *  that all upper layers (CanIf, Com, UDS) can use it without
 *  circular include dependencies.
 *============================================================*/
typedef struct {
    uint32_t id;
    uint8_t  isExtended;
    uint8_t  isCanFd;
    uint8_t  dlc;
    uint8_t  data[64];
} Can_MessageType;

/*============================================================
 *  VHAL CAN channel configuration
 *============================================================*/
typedef struct {
    uint8_t  channel;
    uint32_t baudrate;
    uint32_t fdBaudrate;
    uint8_t  isCanFd;
} Vhal_CanConfigType;

/*============================================================
 *  RX callback type
 *============================================================*/
typedef void (*Vhal_RxCallbackType)(uint8_t channel, const Can_MessageType *msg);

/*============================================================
 *  TX completion callback type
 *============================================================*/
typedef void (*Vhal_TxCallbackType)(uint8_t channel, uint16_t txPduId);

/*============================================================
 *
 *  VHAL CAN public API
 *
 *  This is a software-only CAN abstraction for PC-side
 *  testing.  All "bus I/O" is performed through ring buffers
 *  guarded by OSAL mutexes so the module is safe for use in
 *  multi-threaded environments.
 *
 *============================================================*/

/*-------------------------------------------------------
 * Initialise the VHAL CAN module.
 * Allocates and initialises ring buffers and mutexes for
 * every channel listed in the configuration array.
 *
 * config  — pointer to an array of channel configs; the
 *           array is terminated by an entry with channel ==
 *           0xFF (VHAL_CHANNEL_END_MARKER).
 *-------------------------------------------------------*/
void Vhal_Can_Init(const Vhal_CanConfigType *config);

/*-------------------------------------------------------
 * De-initialise a single channel.
 * Frees ring-buffer storage and destroys the mutex.
 *
 * channel  — zero-based channel index
 *-------------------------------------------------------*/
void Vhal_Can_DeInit(uint8_t channel);

/*-------------------------------------------------------
 * Transmit a CAN frame (non-blocking).
 * The message is pushed into the TX ring buffer of the
 * given channel.  If the buffer is full VH_BUSY is returned.
 * On success the message will be confirmed via the
 * TX-completion callback registered with
 * Vhal_Can_RegisterTxCallback().
 *
 * channel  — zero-based channel index
 * msg      — pointer to the message to send
 *
 * Returns: VH_OK     — message queued
 *          VH_BUSY   — TX ring buffer full
 *          VH_NOT_OK — invalid argument
 *-------------------------------------------------------*/
Vhal_StatusType Vhal_Can_Transmit(uint8_t channel, const Can_MessageType *msg);

/*-------------------------------------------------------
 * Register an RX indication callback for a channel.
 * The callback is invoked by Vhal_Can_Poll() each time a
 * message is present in the RX ring buffer.
 *
 * channel  — zero-based channel index
 * cb       — callback function pointer; NULL to unregister
 *-------------------------------------------------------*/
void Vhal_Can_RegisterRxCallback(uint8_t channel, Vhal_RxCallbackType cb);

/*-------------------------------------------------------
 * Register a TX completion callback for a channel.
 *
 * channel  — zero-based channel index
 * cb       — callback function pointer; NULL to unregister
 *-------------------------------------------------------*/
void Vhal_Can_RegisterTxCallback(uint8_t channel, Vhal_TxCallbackType cb);

/*-------------------------------------------------------
 * Poll function — simulates interrupt / driven reception.
 *
 * Iterates over every initialised channel:
 *   1. Drains the RX ring buffer and delivers each message
 *      through the registered RX callback.
 *   2. Drains the TX ring buffer and notifies the upper
 *      layer via the TX-completion callback so it can free
 *      bookkeeping (e.g. CanIf's pending-TX flags).
 *
 * This function is non-blocking and safe to call from any
 * thread that holds no VHAL mutex.  In a PC-side test
 * harness it is typically called from the main loop or a
 * dedicated CAN "driver" thread.
 *-------------------------------------------------------*/
void Vhal_Can_Poll(void);

/*============================================================
 *  Inject a received message into the RX ring buffer.
 *  For use by test harnesses to simulate incoming CAN frames.
 *
 *  Returns VH_OK on success, VH_BUSY if the RX ring is full,
 *  VH_NOT_OK on invalid arguments.
 *============================================================*/
Vhal_StatusType Vhal_Can_InjectRx(uint8_t channel, const Can_MessageType *msg);

#endif /* VHAL_CAN_H */
