#include "Uds.h"
#include "amboot/amboot_app.h"
#include "hal/hal_system.h"
#ifdef AMBOOT_APP_POLLING
#include "hal/hal_comm.h"
#include "hal/hal_time.h"
#endif
#include <string.h>

/* ---- Module-local state ---- */

Uds_SessionType Uds_SessionState;
static Uds_StateType uds_state;

static uint8_t req_data[UDS_REQ_BUFFER_SIZE];
static uint8_t req_len;

static uint8_t resp_data[UDS_RESP_BUFFER_SIZE];
static uint8_t resp_len;
static bool    resp_pending;

/* ECU reset request flag — set by ECUReset handler, cleared by MainFunction */
bool Uds_ResetRequested = false;

/* Boot-jump pending flag — set by Uds_BootJump_Trigger, cleared after response sent */
static bool boot_jump_pending = false;

static uint32_t s3_last_ms;

static uint32_t Uds_NowMs(void)
{
#ifdef AMBOOT_APP_POLLING
    return hal_time_get_ms();
#else
    return Osal_GetTickMs();
#endif
}

static void Uds_CheckS3(void)
{
    if (Uds_NowMs() - s3_last_ms >= UDS_S3_TIMEOUT_MS) {
        Uds_SessionState = UDS_SESSION_DEFAULT;
    }
}

/* ---- Boot jump trigger (called from Uds_Routine.c) ---- */

void Uds_BootJump_Trigger(void)
{
    /* JumpToBoot has no deferred 0x11 response: clear any stale pending
     * response and set the upgrade request now. */
    amboot_app_request_upgrade();
    boot_jump_pending = true;
}

/* ---- Lifecycle -------------------------------------------------------- */

void Uds_Init(void)
{
    Uds_SessionState  = UDS_SESSION_DEFAULT;
    uds_state         = UDS_STATE_IDLE;
    req_len           = 0u;
    resp_len          = 0u;
    resp_pending      = false;
    Uds_ResetRequested = false;
    boot_jump_pending  = false;

    memset(req_data,  0, sizeof(req_data));
    memset(resp_data, 0, sizeof(resp_data));

    s3_last_ms = Uds_NowMs();
}

/* ---- Reception ------------------------------------------------------- */

void Uds_RxIndication(const Can_MessageType *msg)
{
    uint8_t sid;
    uint8_t len;

    if (msg == NULL) {
        return;
    }

    /* Support both amboot (auto mcu bootloader) ISO-TP single frames (classic CAN SF: PCI length
     * in the low nibble, payload follows) and direct raw UDS payloads used
     * by the host unit tests. */
    if (((msg->data[0] & 0xF0u) == 0x00u) &&
        ((msg->data[0] & 0x0Fu) > 0u) &&
        ((msg->data[0] & 0x0Fu) <= UDS_REQ_BUFFER_SIZE) &&
        ((uint8_t)((msg->data[0] & 0x0Fu) + 1u) <= msg->dlc)) {
        len = (uint8_t)(msg->data[0] & 0x0Fu);
        memcpy(req_data, &msg->data[1], len);
    } else {
        len = msg->dlc;
        if (len > UDS_REQ_BUFFER_SIZE) {
            len = UDS_REQ_BUFFER_SIZE;
        }
        memcpy(req_data, msg->data, len);
    }

    req_len   = len;
    uds_state = UDS_STATE_PROCESSING;

    if (len == 0u) {
        return;
    }

    Uds_CheckS3();
    sid = req_data[0];

    switch (sid)
    {
        case UDS_SID_DIAG_SESSION_CONTROL:
            Uds_HandleSessionControl(req_data, req_len);
            break;

        case UDS_SID_ECU_RESET:
            Uds_HandleEcuReset(req_data, req_len);
            break;

        case UDS_SID_READ_DATA_BY_ID:
            Uds_HandleReadDataById(req_data, req_len);
            break;

        case UDS_SID_ROUTINE_CONTROL:
            Uds_HandleRoutineControl(req_data, req_len);
            break;

        case UDS_SID_TESTER_PRESENT:
            Uds_HandleTesterPresent(req_data, req_len);
            break;

        default:
            Uds_SendNegativeResponse(sid, URC_SERVICE_NOT_SUPPORTED);
            break;
    }

    s3_last_ms = Uds_NowMs();

    if (!resp_pending) {
        uds_state = UDS_STATE_IDLE;
    } else {
        uds_state = UDS_STATE_RESP_PENDING;
    }
}

/* ---- Periodic processing --------------------------------------------- */

void Uds_MainFunction(void)
{
    Uds_CheckS3();
#ifdef AMBOOT_APP_POLLING
    Can_MessageType msg;
    bool extended;
    if (!resp_pending && !Uds_ResetRequested &&
        (hal_comm_recv_raw(&msg.id, &extended, msg.data, &msg.dlc, 0u) == 0) &&
        !extended && (msg.id == UDS_RX_CAN_ID_PHYS) && (msg.dlc > 1u) &&
        (msg.data[0] > 0u) && (msg.data[0] < msg.dlc)) {
        msg.isExtended = FALSE;
        msg.isCanFd = FALSE;
        Uds_RxIndication(&msg);
    }
#endif
    /* Send pending response */
    if (resp_pending) {
        Can_MessageType respMsg;

        respMsg.id         = UDS_TX_CAN_ID;
        respMsg.isExtended = FALSE;
        respMsg.isCanFd    = FALSE;

        /* amboot/tester uses ISO-TP single-frame responses. */
        if (resp_len <= 7u) {
            respMsg.dlc        = (uint8_t)(resp_len + 1u);
            memset(respMsg.data, 0, sizeof(respMsg.data));
            respMsg.data[0]    = (uint8_t)(resp_len & 0x0Fu);
            memcpy(&respMsg.data[1], resp_data, resp_len);
        } else {
            respMsg.dlc        = resp_len;
            memset(respMsg.data, 0, sizeof(respMsg.data));
            memcpy(respMsg.data, resp_data, resp_len);
        }

#ifdef AMBOOT_APP_POLLING
        if (hal_comm_send_raw(respMsg.id, false, respMsg.data, respMsg.dlc, UDS_P2_TIMEOUT_MS) == 0) {
#else
        if (CanIf_Transmit(CANIF_TX_PDU_UDS_RESP, &respMsg) == E_OK) {
#endif
            resp_pending = false;
            uds_state    = UDS_STATE_IDLE;

            /*
             * If JumpToBoot response was just sent, set the reset flag
             * so the next MainFunction cycle performs the deferred reset.
             */
            if (boot_jump_pending) {
                boot_jump_pending  = false;
                Uds_ResetRequested = true;
            }
        }
    }

    /* Service the reset request (deferred until after response is sent).
     * The BootManager request was already published by the handler or by
     * Uds_BootJump_Trigger(). */
    if (Uds_ResetRequested && !resp_pending) {
        Uds_ResetRequested = false;
        hal_retention_prepare();
        hal_system_reset();
    }
}

/* ---- Transmission ---------------------------------------------------- */

void Uds_TxResponse(const uint8_t *data, uint8_t len)
{
    if ((data == NULL) || (len == 0u) || (len > UDS_RESP_BUFFER_SIZE)) {
        return;
    }

    memcpy(resp_data, data, len);
    resp_len     = len;
    resp_pending = true;
    uds_state    = UDS_STATE_RESP_PENDING;
}

void Uds_SendNegativeResponse(uint8_t sid, uint8_t nrc)
{
    uint8_t nrc_resp[3];

    nrc_resp[0] = 0x7Fu;
    nrc_resp[1] = sid;
    nrc_resp[2] = nrc;

    Uds_TxResponse(nrc_resp, 3u);
}
