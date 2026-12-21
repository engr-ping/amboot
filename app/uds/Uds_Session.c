#include "Uds.h"

void Uds_HandleSessionControl(const uint8_t *data, uint8_t len)
{
    uint8_t sub;
    uint8_t suppress;
    uint8_t resp[6];

    /* Expect at least SID + sub-function */
    if (len < 2u)
    {
        Uds_SendNegativeResponse(UDS_SID_DIAG_SESSION_CONTROL, URC_INCORRECT_MSG_LENGTH);
        return;
    }

    sub      = data[1] & 0x7Fu;
    suppress = data[1] & 0x80u;

    /* Update the session state before building the response */
    switch (sub)
    {
        case UDS_SUB_SESSION_DEFAULT:
            Uds_SessionState = UDS_SESSION_DEFAULT;
            break;

        case UDS_SUB_SESSION_PROGRAMMING:
            Uds_SessionState = UDS_SESSION_PROGRAMMING;
            break;

        case UDS_SUB_SESSION_EXTENDED:
            Uds_SessionState = UDS_SESSION_EXTENDED;
            break;

        default:
            Uds_SendNegativeResponse(UDS_SID_DIAG_SESSION_CONTROL,
                                     URC_SUB_FUNCTION_NOT_SUPPORTED);
            return;
    }

    /* If suppressPosRsp bit is set, do not send the positive response */
    if (suppress != 0u)
    {
        return;
    }

    /* Positive response: 0x50, sub, P2_Hi, P2_Lo, P2Star_Hi, P2Star_Lo */
    resp[0] = 0x40u | UDS_SID_DIAG_SESSION_CONTROL;   /* 0x50 */
    resp[1] = sub;
    resp[2] = UDS_P2_HI;
    resp[3] = UDS_P2_LO;
    resp[4] = UDS_P2STAR_HI;
    resp[5] = UDS_P2STAR_LO;

    Uds_TxResponse(resp, 6u);
}
