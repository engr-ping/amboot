#include "Uds.h"

/*
 * boot_jump_pending is defined in Uds.c (static).
 * Uds_BootJump_SetFlag/GetFlag remain the public flag interface.
 * Uds_BootJump_Trigger() publishes the BootManager upgrade request, and
 * Uds_MainFunction performs the deferred reset after the response is sent.
 */

static uint8_t boot_jump_flag = 0x00u;

void Uds_BootJump_SetFlag(void)
{
    boot_jump_flag = (uint8_t)UDS_BOOT_JUMP_FLAG_MAGIC;
}

uint8_t Uds_BootJump_GetFlag(void)
{
    return boot_jump_flag;
}

/* ---- RoutineControl handler ------------------------------------------ */

void Uds_HandleRoutineControl(const uint8_t *data, uint8_t len)
{
    uint8_t  sub;
    uint8_t  suppress;
    uint16_t rid;

    /* Expect at least SID + sub-function + RID_Hi + RID_Lo */
    if (len < 4u)
    {
        Uds_SendNegativeResponse(UDS_SID_ROUTINE_CONTROL, URC_INCORRECT_MSG_LENGTH);
        return;
    }

    sub      = data[1] & 0x7Fu;
    suppress = data[1] & 0x80u;
    rid      = (uint16_t)((uint16_t)data[2] << 8u) | (uint16_t)data[3];

    switch (sub)
    {
        case UDS_SUB_ROUTINE_START:
        {
            uint16_t jump_rid;

            jump_rid  = (uint16_t)((uint16_t)UDS_JUMP_TO_BOOT_RID_HI << 8u);
            jump_rid |= (uint16_t)UDS_JUMP_TO_BOOT_RID_LO;

            if (rid == jump_rid)
            {
                /* Set the boot-jump flag and schedule deferred reset */
                Uds_BootJump_SetFlag();
                Uds_BootJump_Trigger();

                if (suppress == 0u)
                {
                    uint8_t resp[4];
                    resp[0] = 0x40u | UDS_SID_ROUTINE_CONTROL;   /* 0x71 */
                    resp[1] = sub;
                    resp[2] = data[2];  /* RID_Hi */
                    resp[3] = data[3];  /* RID_Lo */
                    Uds_TxResponse(resp, 4u);
                }
            }
            else
            {
                Uds_SendNegativeResponse(UDS_SID_ROUTINE_CONTROL,
                                         URC_REQUEST_OUT_OF_RANGE);
            }
            break;
        }

        case UDS_SUB_ROUTINE_STOP:
        case UDS_SUB_ROUTINE_RESULT:
            /* Stop / Result not supported for JumpToBoot routine */
            Uds_SendNegativeResponse(UDS_SID_ROUTINE_CONTROL,
                                     URC_REQUEST_OUT_OF_RANGE);
            break;

        default:
            Uds_SendNegativeResponse(UDS_SID_ROUTINE_CONTROL,
                                     URC_SUB_FUNCTION_NOT_SUPPORTED);
            break;
    }
}
