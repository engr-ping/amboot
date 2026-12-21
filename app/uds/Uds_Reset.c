#include "Uds.h"

void Uds_HandleEcuReset(const uint8_t *data, uint8_t len)
{
    uint8_t sub;

    if (len < 2u) {
        Uds_SendNegativeResponse(UDS_SID_ECU_RESET, URC_INCORRECT_MSG_LENGTH);
        return;
    }

    sub = data[1] & 0x7Fu;

    switch (sub) {
        case UDS_SUB_RESET_HARD:
        {
            uint8_t resp[2];
            resp[0] = 0x40u | UDS_SID_ECU_RESET;   /* 0x51 */
            resp[1] = sub;
            Uds_TxResponse(resp, 2u);
            /*
             * Set the reset flag AFTER TxResponse.
             * Since resp_pending is now true, Uds_MainFunction will
             * not clear it until after the response is successfully sent.
             */
            Uds_ResetRequested = true;
            break;
        }

        default:
            Uds_SendNegativeResponse(UDS_SID_ECU_RESET,
                                     URC_SUB_FUNCTION_NOT_SUPPORTED);
            break;
    }
}
