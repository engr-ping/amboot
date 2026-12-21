#include "Uds.h"

void Uds_HandleTesterPresent(const uint8_t *data, uint8_t len)
{
    uint8_t sub;
    uint8_t suppress;

    /* Expect at least SID + sub-function */
    if (len < 2u)
    {
        Uds_SendNegativeResponse(UDS_SID_TESTER_PRESENT, URC_INCORRECT_MSG_LENGTH);
        return;
    }

    sub      = data[1] & 0x7Fu;
    suppress = data[1] & 0x80u;

    switch (sub)
    {
        case UDS_SUB_TP_ZERO:
            /*
             * TesterPresent always resets the S3 timer.
             * This is handled by Uds_RxIndication which calls
             * Uds_ResetS3Timer() after dispatch.
             */

            /* If suppressPosRsp bit is set, send no response */
            if (suppress != 0u)
            {
                return;
            }

            {
                uint8_t resp[2];
                resp[0] = 0x40u | UDS_SID_TESTER_PRESENT;   /* 0x7E */
                resp[1] = sub;
                Uds_TxResponse(resp, 2u);
            }
            break;

        default:
            Uds_SendNegativeResponse(UDS_SID_TESTER_PRESENT,
                                     URC_SUB_FUNCTION_NOT_SUPPORTED);
            break;
    }
}
