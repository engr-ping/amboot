/*
 * amboot (auto mcu bootloader) PAL - S32K144 CAN diagnostic transport on the AUTOSAR MCAL stack
 * (RTD 3.0.0): CanIf static PDUs over Can_43_FLEXCAN0, polled, no interrupts.
 *
 * Request  AMBOOT_CAN_REQUEST_ID  (standard): exact match by the hardware
 *          filter of HOH0 (RX, polled).
 * Response AMBOOT_CAN_RESPONSE_ID (standard): TX PDU on HTH1 (TX, polled).
 *
 * CanIf_RxIndication() does not pass the CAN identifier to the upper layer.
 * Frames reach the RX queue only through the HOH0 hardware filter, so every
 * queued frame is tagged with AMBOOT_CAN_REQUEST_ID.
 *
 * The CanIf/Can configuration is generated in
 * boot/hal/s32ds/Can_S32K144/generate (CanIf_PBcfg.c, Can_43_FLEXCAN_PBcfg.c).
 */
#include <stdbool.h>
#include "hal/hal_comm.h"
#include "hal/hal_time.h"
#include "amboot/ambootcfg.h"
#include "Can_43_FLEXCAN.h"
#include "CanIf.h"

/* Static PDU ids; must match CanIf_PBcfg.c. */
#define AMBOOT_CANIF_RX_PDU_ID            0U
#define AMBOOT_CANIF_TX_PDU_ID            0U

/* Frames held between hal_comm_recv() calls. */
#define AMBOOT_CAN_RX_QUEUE_DEPTH         8U

/* Classic CAN payload limit. */
#define AMBOOT_CAN_CLASSIC_DLC_MAX        8U

/*
 * Not declared by the RTD public headers; defined in Can_43_FLEXCAN.c for
 * CAN_43_FLEXCAN_MAINFUNCTION_MULTIPLE_READ/WRITE == STD_OFF.
 */
extern void Can_43_FLEXCAN_MainFunction_Read(void);
extern void Can_43_FLEXCAN_MainFunction_Write(void);

/*
 * Generated CanIf_Cfg.h defines CANIF_CONFIG_EXT empty, so the extern
 * declaration is provided here.  Defined in CanIf_PBcfg.c.
 */
extern const CanIf_ConfigType CanIf_Config;

static hal_comm_frame_t rx_queue[AMBOOT_CAN_RX_QUEUE_DEPTH];
static uint8_t rx_head = 0U;
static uint8_t rx_count = 0U;
static bool tx_confirmed = false;

static bool rx_queue_pop(hal_comm_frame_t *frame)
{
    uint8_t i;

    if (rx_count == 0U) {
        return false;
    }
    /* Field copy: a struct assignment would call memcpy, which is not linked
     * into the image.  Classic CAN frames use the first 8 data bytes only. */
    frame->id = rx_queue[rx_head].id;
    frame->dlc = rx_queue[rx_head].dlc;
    frame->extended = rx_queue[rx_head].extended;
    frame->fd = rx_queue[rx_head].fd;
    for (i = 0U; i < AMBOOT_CAN_CLASSIC_DLC_MAX; i++) {
        frame->data[i] = rx_queue[rx_head].data[i];
    }
    rx_head = (uint8_t)((rx_head + 1U) % AMBOOT_CAN_RX_QUEUE_DEPTH);
    rx_count--;
    return true;
}

/* Upper-layer callbacks referenced by CanIf_PBcfg.c. */

void amboot_canif_rx_indication(PduIdType RxPduId,
                               const PduInfoType *PduInfoPtr)
{
    hal_comm_frame_t *slot;
    uint8_t i;

    if ((RxPduId != AMBOOT_CANIF_RX_PDU_ID) || (PduInfoPtr == NULL_PTR) ||
        (PduInfoPtr->SduLength > AMBOOT_CAN_CLASSIC_DLC_MAX)) {
        return;
    }
    /* Queue full: the newest frame is dropped. */
    if (rx_count >= AMBOOT_CAN_RX_QUEUE_DEPTH) {
        return;
    }

    slot = &rx_queue[(uint8_t)((rx_head + rx_count) % AMBOOT_CAN_RX_QUEUE_DEPTH)];
    slot->id = (uint32_t)AMBOOT_CAN_REQUEST_ID;
    slot->dlc = (uint8_t)PduInfoPtr->SduLength;
    slot->extended = false;
    slot->fd = false;
    for (i = 0U; i < slot->dlc; i++) {
        slot->data[i] = PduInfoPtr->SduDataPtr[i];
    }
    rx_count++;
}

void amboot_canif_tx_confirmation(PduIdType TxPduId, Std_ReturnType result)
{
    if ((TxPduId == AMBOOT_CANIF_TX_PDU_ID) && (result == E_OK)) {
        tx_confirmed = true;
    }
}

int hal_comm_init(void)
{
    Std_ReturnType status;

    rx_head = 0U;
    rx_count = 0U;
    tx_confirmed = false;

    Can_43_FLEXCAN_Init(&Can_43_FLEXCAN_Config);
    CanIf_Init(&CanIf_Config);

    status = Can_43_FLEXCAN_SetControllerMode(
                 Can_43_FLEXCANConf_CanController_CanController_0,
                 CAN_CS_STARTED);
    return (status == E_OK) ? 0 : -1;
}

int hal_comm_send(const hal_comm_frame_t *frame, uint32_t timeout_ms)
{
    uint8_t payload[AMBOOT_CAN_CLASSIC_DLC_MAX];
    PduInfoType pdu_info;
    Std_ReturnType status;
    uint32_t loops = 0U;
    uint8_t index;

    /*
     * timeout_ms is not used: the wait is bounded by AMBOOT_CAN_TIMEOUT_LOOPS,
     * as in the previous polling driver.
     */
    (void)timeout_ms;

    if ((frame == NULL_PTR) || frame->fd || frame->extended ||
        (frame->id != (uint32_t)AMBOOT_CAN_RESPONSE_ID) ||
        (frame->dlc > AMBOOT_CAN_CLASSIC_DLC_MAX)) {
        return -1;
    }

    for (index = 0U; index < frame->dlc; index++) {
        payload[index] = frame->data[index];
    }
    pdu_info.SduDataPtr = payload;
    pdu_info.MetaDataPtr = NULL_PTR;
    pdu_info.SduLength = frame->dlc;

    status = CanIf_Transmit(AMBOOT_CANIF_TX_PDU_ID, &pdu_info);
    while ((status == CAN_BUSY) && (loops < AMBOOT_CAN_TIMEOUT_LOOPS)) {
        /* Progress the driver so the previous frame can be confirmed. */
        Can_43_FLEXCAN_MainFunction_Write();
        status = CanIf_Transmit(AMBOOT_CANIF_TX_PDU_ID, &pdu_info);
        loops++;
    }
    if (status != E_OK) {
        return -1;
    }

    /* Discard confirmations of earlier frames; wait for this one. */
    tx_confirmed = false;
    loops = 0U;
    while ((!tx_confirmed) && (loops < AMBOOT_CAN_TIMEOUT_LOOPS)) {
        Can_43_FLEXCAN_MainFunction_Write();
        loops++;
    }
    return tx_confirmed ? 0 : -1;
}

int hal_comm_recv(hal_comm_frame_t *frame, uint32_t timeout_ms)
{
    uint32_t start;
    uint32_t loops = 0U;

    if (frame == NULL_PTR) {
        return -1;
    }

    Can_43_FLEXCAN_MainFunction_Read();
    if (rx_queue_pop(frame)) {
        return 0;
    }
    if (timeout_ms == 0U) {
        return -1;
    }

    start = hal_time_get_ms();
    while (((hal_time_get_ms() - start) < timeout_ms) &&
           (loops < AMBOOT_CAN_TIMEOUT_LOOPS)) {
        Can_43_FLEXCAN_MainFunction_Read();
        if (rx_queue_pop(frame)) {
            return 0;
        }
        loops++;
    }
    return -1;
}
