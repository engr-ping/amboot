#ifndef UDS_TYPES_H
#define UDS_TYPES_H

#include "Platform.h"

/* UDS SID definitions */
#define UDS_SID_DIAG_SESSION_CONTROL  0x10u
#define UDS_SID_ECU_RESET             0x11u
#define UDS_SID_READ_DATA_BY_ID       0x22u
#define UDS_SID_ROUTINE_CONTROL       0x31u
#define UDS_SID_TESTER_PRESENT        0x3Eu

/* NRC codes */
#define URC_SERVICE_NOT_SUPPORTED      0x11u
#define URC_SUB_FUNCTION_NOT_SUPPORTED 0x12u
#define URC_INCORRECT_MSG_LENGTH       0x13u
#define URC_CONDITIONS_NOT_CORRECT     0x22u
#define URC_REQUEST_SEQUENCE_ERROR     0x24u
#define URC_REQUEST_OUT_OF_RANGE       0x31u
#define URC_SECURITY_ACCESS_DENIED     0x33u

/* Session types */
#define UDS_SUB_SESSION_DEFAULT       0x01u
#define UDS_SUB_SESSION_PROGRAMMING   0x02u
#define UDS_SUB_SESSION_EXTENDED      0x03u

/* RoutineControl sub-functions */
#define UDS_SUB_ROUTINE_START         0x01u
#define UDS_SUB_ROUTINE_STOP          0x02u
#define UDS_SUB_ROUTINE_RESULT        0x03u

/* ECUReset sub-functions */
#define UDS_SUB_RESET_HARD            0x01u
#define UDS_SUB_RESET_KEY_OFF_ON      0x02u
#define UDS_SUB_RESET_SOFT            0x03u

/* TesterPresent sub-functions */
#define UDS_SUB_TP_ZERO               0x00u

/* DID definitions */
#define UDS_DID_VERSION               0xF100u
#define UDS_DID_SERIAL_NUM            0xF101u

/* JumpToBoot routine ID */
#define UDS_JUMP_TO_BOOT_RID_HI       0x00u
#define UDS_JUMP_TO_BOOT_RID_LO       0x80u

/* Boot jump flag magic value */
#define UDS_BOOT_JUMP_FLAG_MAGIC      0xAAu

/* Session state machine */
typedef enum {
    UDS_SESSION_DEFAULT = 0,
    UDS_SESSION_PROGRAMMING,
    UDS_SESSION_EXTENDED,
} Uds_SessionType;

/* UDS processing state */
typedef enum {
    UDS_STATE_IDLE = 0,
    UDS_STATE_PROCESSING,
    UDS_STATE_RESP_PENDING,
} Uds_StateType;

#endif /* UDS_TYPES_H */
