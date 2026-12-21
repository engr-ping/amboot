#include "Uds.h"

/* Firmware version: 1.0.0 */
#define UDS_FW_VERSION_MAJOR  1u
#define UDS_FW_VERSION_MINOR  0u
#define UDS_FW_VERSION_PATCH  0u

/* Serial number storage (hardcoded for stub) */
static const uint8_t serial_num[4] = { 0x00u, 0x00u, 0x00u, 0x01u };

void Uds_HandleReadDataById(const uint8_t *data, uint8_t len)
{
    uint16_t did;

    /* Expect at least SID + DID_Hi + DID_Lo */
    if (len < 3u)
    {
        Uds_SendNegativeResponse(UDS_SID_READ_DATA_BY_ID, URC_INCORRECT_MSG_LENGTH);
        return;
    }

    did = (uint16_t)((uint16_t)data[1] << 8u) | (uint16_t)data[2];

    switch (did)
    {
        case UDS_DID_VERSION:
        {
            uint8_t resp[6];
            resp[0] = 0x40u | UDS_SID_READ_DATA_BY_ID;   /* 0x62 */
            resp[1] = data[1];  /* DID_Hi */
            resp[2] = data[2];  /* DID_Lo */
            resp[3] = UDS_FW_VERSION_MAJOR;
            resp[4] = UDS_FW_VERSION_MINOR;
            resp[5] = UDS_FW_VERSION_PATCH;
            Uds_TxResponse(resp, 6u);
            break;
        }

        case UDS_DID_SERIAL_NUM:
        {
            uint8_t resp[7];
            uint8_t i;
            resp[0] = 0x40u | UDS_SID_READ_DATA_BY_ID;   /* 0x62 */
            resp[1] = data[1];  /* DID_Hi */
            resp[2] = data[2];  /* DID_Lo */
            for (i = 0u; i < 4u; i++)
            {
                resp[3u + i] = serial_num[i];
            }
            Uds_TxResponse(resp, 7u);
            break;
        }

        default:
            Uds_SendNegativeResponse(UDS_SID_READ_DATA_BY_ID,
                                     URC_REQUEST_OUT_OF_RANGE);
            break;
    }
}
