#include "Uds.h"
#include "amboot/amboot_app.h"

void Uds_HandleEcuReset(const uint8_t *data, uint8_t len)
{
    uint8_t raw;
    uint8_t sub;
    uint8_t suppress;

    if (len != 2u) {
        Uds_SendNegativeResponse(UDS_SID_ECU_RESET, URC_INCORRECT_MSG_LENGTH);
        return;
    }

    raw      = data[1];
    sub      = raw & 0x7Fu;
    suppress = raw & 0x80u;

    switch (sub) {
        case UDS_SUB_RESET_HARD:
        case UDS_SUB_RESET_KEY_OFF_ON:
        case UDS_SUB_RESET_SOFT:
        {
            if (((sub == UDS_SUB_RESET_KEY_OFF_ON)||(sub == UDS_SUB_RESET_SOFT)) || 
            (UDS_RESET_RESPONSE_IN_BOOT != 0u) && (suppress == 0u)) {
                /* Let the PBL send 0x51 <sub> after the reset. */
                amboot_app_request_reset_to_boot((uint32_t)sub);
                Uds_ResetRequested = true;
            } else {
                /* App owns the positive response (or it is suppressed). */
                amboot_app_request_upgrade();
                if (suppress == 0u) {
                    uint8_t resp[2];
                    resp[0] = 0x40u | UDS_SID_ECU_RESET;   /* 0x51 */
                    resp[1] = sub;
                    Uds_TxResponse(resp, 2u);
                }
                /*
                 * Set the reset flag AFTER TxResponse.
                 * Since resp_pending is now true, Uds_MainFunction will
                 * not clear it until after the response is successfully sent.
                 */
                Uds_ResetRequested = true;
            }
            break;
        }

        default:
            Uds_SendNegativeResponse(UDS_SID_ECU_RESET,
                                     URC_SUB_FUNCTION_NOT_SUPPORTED);
            break;
    }
}
