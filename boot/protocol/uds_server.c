/*
 * aboot - UDS diagnostic server.
 *
 * Supported services:
 *   0x10 DiagnosticSessionControl
 *   0x11 ECUReset
 *   0x22 ReadDataByIdentifier
 *   0x27 SecurityAccess
 *   0x31 RoutineControl (0xFF00 erase, 0xFF01 finalize/check, 0xFF02 erase app)
 *   0x34 RequestDownload
 *   0x36 TransferData
 *   0x37 RequestTransferExit
 *   0x3E TesterPresent
 */
#include "protocol/uds_server.h"
#include "protocol/isotp.h"
#include "protocol/flash_service.h"
#include "aboot/aboot_config.h"
#include "aboot/boot_table.h"
#include "aboot/boot_manager.h"
#include "aboot/boot_persist.h"
#include "aboot/sbl_loader.h"
#include "hal/hal_system.h"
#include "hal/hal_time.h"

#define UDS_SID_SESSION           0x10U
#define UDS_SID_RESET             0x11U
#define UDS_SID_READ_DID          0x22U
#define UDS_SID_SECURITY          0x27U
#define UDS_SID_ROUTINE           0x31U
#define UDS_SID_REQUEST_DOWNLOAD  0x34U
#define UDS_SID_TRANSFER_DATA     0x36U
#define UDS_SID_TRANSFER_EXIT     0x37U
#define UDS_SID_TESTER_PRESENT    0x3EU

#define UDS_SF_DEFAULT            0x01U
#define UDS_SF_PROGRAMMING        0x02U
#define UDS_SF_EXTENDED           0x03U

#define UDS_RESET_HARD            0x01U
#define UDS_RESET_KEY_OFF_ON      0x02U
#define UDS_RESET_SOFT            0x03U

#define UDS_ROUTINE_ERASE         0xFF00U
#define UDS_ROUTINE_CHECK         0xFF01U
#define UDS_ROUTINE_ERASE_APP     0xFF02U
#define UDS_ROUTINE_PRECHECK      0x0203U   /* CheckProgrammingPreConditions */

#define UDS_SUPPRESS_POSITIVE     0x80U

#define UDS_NRC_SERVICE_NOT_SUPPORTED       0x11U
#define UDS_NRC_SUBFUNCTION_NOT_SUPPORTED   0x12U
#define UDS_NRC_INCORRECT_LENGTH            0x13U
#define UDS_NRC_CONDITIONS_NOT_CORRECT      0x22U
#define UDS_NRC_REQUEST_SEQUENCE_ERROR      0x24U
#define UDS_NRC_REQUEST_OUT_OF_RANGE        0x31U
#define UDS_NRC_SECURITY_ACCESS_DENIED      0x33U
#define UDS_NRC_INVALID_KEY                 0x35U
#define UDS_NRC_TRANSFER_DATA_SUSPENDED     0x71U
#define UDS_NRC_GENERAL_PROGRAMMING_FAILURE 0x72U
#define UDS_NRC_WRONG_BLOCK_SEQUENCE        0x73U
#define UDS_NRC_RESPONSE_PENDING            0x78U
#define UDS_NRC_SERVICE_NOT_IN_SESSION      0x7FU

#define UDS_RESPONSE_BUFFER_SIZE            128U

typedef enum {
    UDS_ACTION_NONE = 0,
    UDS_ACTION_RESET
} uds_deferred_action_t;

static isotp_channel_t s_channel;
static uint8_t s_session = UDS_SF_DEFAULT;
static bool s_security_unlocked;
static uint32_t s_s3_last_ms;
static uint8_t s_deferred_action = (uint8_t)UDS_ACTION_NONE;

static uint32_t uds_be32(const uint8_t *data)
{
    return ((uint32_t)data[0] << 24U) |
           ((uint32_t)data[1] << 16U) |
           ((uint32_t)data[2] << 8U) |
           (uint32_t)data[3];
}

static uint32_t uds_be_n(const uint8_t *data, uint32_t n)
{
    uint32_t value = 0U;
    uint32_t i;

    for (i = 0U; i < n; i++) {
        value = (value << 8U) | (uint32_t)data[i];
    }
    return value;
}

static void uds_send(const uint8_t *data, uint32_t len)
{
    if ((data != 0) && (len > 0U)) {
        (void)isotp_send(&s_channel, data, len, 1000U);
    }
}

static void uds_send_nrc(uint8_t sid, uint8_t nrc)
{
    uint8_t response[3];

    response[0] = 0x7FU;
    response[1] = sid;
    response[2] = nrc;
    uds_send(response, sizeof(response));
}

static void uds_send_pending(uint8_t sid)
{
    uds_send_nrc(sid, UDS_NRC_RESPONSE_PENDING);
}

static bool uds_service_known(uint8_t sid)
{
    bool known = true;

    switch (sid) {
    case UDS_SID_SESSION:
    case UDS_SID_RESET:
    case UDS_SID_READ_DID:
    case UDS_SID_SECURITY:
    case UDS_SID_ROUTINE:
    case UDS_SID_REQUEST_DOWNLOAD:
    case UDS_SID_TRANSFER_DATA:
    case UDS_SID_TRANSFER_EXIT:
    case UDS_SID_TESTER_PRESENT:
        break;
    default:
        known = false;
        break;
    }

    return known;
}

/* 31 01 02 03 (CheckProgrammingPreConditions) is read-only: it may run in any
 * session and before SecurityAccess, so the tester can check the preconditions
 * before entering programming. */
static bool uds_is_precheck_request(const uint8_t *req, uint32_t len)
{
    return ((len == 4U) && (req[0] == UDS_SID_ROUTINE) &&
            (req[1] == 0x01U) && (req[2] == 0x02U) && (req[3] == 0x03U));
}

static bool uds_session_allows(uint8_t sid)
{
    bool allowed = false;

    switch (sid) {
    case UDS_SID_SESSION:
    case UDS_SID_READ_DID:
    case UDS_SID_TESTER_PRESENT:
        allowed = true;
        break;
    case UDS_SID_SECURITY:
    case UDS_SID_RESET:
    case UDS_SID_ROUTINE:
    case UDS_SID_REQUEST_DOWNLOAD:
    case UDS_SID_TRANSFER_DATA:
    case UDS_SID_TRANSFER_EXIT:
        allowed = (s_session == UDS_SF_PROGRAMMING);
        break;
    default:
        allowed = false;
        break;
    }

    return allowed;
}

static bool uds_service_needs_security(uint8_t sid)
{
    
    return (sid == UDS_SID_RESET)?0:0;//((sid == UDS_SID_RESET) //||
            //(sid == UDS_SID_ROUTINE) //||
            //(sid == UDS_SID_REQUEST_DOWNLOAD) ||
            //(sid == UDS_SID_TRANSFER_DATA) ||
            //(sid == UDS_SID_TRANSFER_EXIT)
            //);
}

/* Security gate: granted by SecurityAccess, or always in a test build. */
static bool uds_security_granted(void)
{
#if ABOOT_SKIP_SECURITY
    return true;
#else
    return s_security_unlocked;
#endif
}

static bool uds_append(uint8_t *response,
                       uint32_t *pos,
                       const uint8_t *data,
                       uint32_t len)
{
    bool ok = false;

    if ((uint32_t)UDS_RESPONSE_BUFFER_SIZE >= (*pos + len)) {
        uint32_t i;

        for (i = 0U; i < len; i++) {
            response[*pos + i] = data[i];
        }
        *pos += len;
        ok = true;
    }

    return ok;
}

static bool uds_append_string(uint8_t *response,
                              uint32_t *pos,
                              const char *text)
{
    uint32_t len = 0U;

    while ((text != 0) && (text[len] != '\0')) {
        len++;
    }

    return uds_append(response, pos, (const uint8_t *)text, len);
}

static bool uds_did_lookup(uint16_t did,
                           uint8_t *response,
                           uint32_t *pos)
{
    bool ok = true;
    uint8_t did_bytes[2];
    uint8_t value[1];

    did_bytes[0] = (uint8_t)(did >> 8U);
    did_bytes[1] = (uint8_t)(did & 0xFFU);

    if (!uds_append(response, pos, did_bytes, sizeof(did_bytes))) {
        return false;
    }

    switch (did) {
    case 0xF180U:
        ok = uds_append_string(response, pos,
                               (ABOOT_IS_PBL != 0) ? "ABOOT-PBL" : "ABOOT-SBL");
        break;
    case 0xF186U:
        value[0] = s_session;
        ok = uds_append(response, pos, value, sizeof(value));
        break;
    case 0xF189U:
        ok = uds_append_string(response, pos, "0.1.0");
        break;
    case 0xF190U:
        ok = uds_append_string(response, pos, "ABOOT000000000001");
        break;
    case 0xF195U:
        ok = uds_append_string(response, pos, "S32K144");
        break;
    default:
        ok = false;
        break;
    }

    return ok;
}

static void uds_session_control(const uint8_t *req, uint32_t len)
{
    uint8_t raw;
    uint8_t sub;
    bool suppress;
    uint8_t next_session;

    if (len < 2U) {
        uds_send_nrc(UDS_SID_SESSION, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    raw = req[1];
    suppress = ((raw & UDS_SUPPRESS_POSITIVE) != 0U);
    sub = (uint8_t)(raw & 0x7FU);

    if (sub == UDS_SF_DEFAULT) {
        next_session = UDS_SF_DEFAULT;
    } else if (sub == UDS_SF_PROGRAMMING) {
        next_session = UDS_SF_PROGRAMMING;
    } else if (sub == UDS_SF_EXTENDED) {
        next_session = UDS_SF_EXTENDED;
    } else {
        uds_send_nrc(UDS_SID_SESSION, UDS_NRC_SUBFUNCTION_NOT_SUPPORTED);
        return;
    }

    {
        bool keep_unlocked = ((ABOOT_IS_PBL == 0) &&
                              (s_session == UDS_SF_PROGRAMMING) &&
                              (next_session == UDS_SF_PROGRAMMING) &&
                              s_security_unlocked);

        s_session = next_session;
        if (!keep_unlocked) {
            s_security_unlocked = false;
        }
    }

    flash_service_abort();
    s_s3_last_ms = hal_time_get_ms();

    if (!suppress) {
        uint8_t response[2];

        response[0] = (uint8_t)(UDS_SID_SESSION + 0x40U);
        response[1] = sub;
        uds_send(response, sizeof(response));
    }
}

static void uds_tester_present(const uint8_t *req, uint32_t len)
{
    uint8_t raw;
    uint8_t sub;
    bool suppress;

    if (len < 2U) {
        uds_send_nrc(UDS_SID_TESTER_PRESENT, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    raw = req[1];
    suppress = ((raw & UDS_SUPPRESS_POSITIVE) != 0U);
    sub = (uint8_t)(raw & 0x7FU);

    if (sub != 0x00U) {
        uds_send_nrc(UDS_SID_TESTER_PRESENT, UDS_NRC_SUBFUNCTION_NOT_SUPPORTED);
        return;
    }

    s_s3_last_ms = hal_time_get_ms();

    if (!suppress) {
        uint8_t response[2];

        response[0] = (uint8_t)(UDS_SID_TESTER_PRESENT + 0x40U);
        response[1] = 0x00U;
        uds_send(response, sizeof(response));
    }
}

static void uds_security_access(const uint8_t *req, uint32_t len)
{
    uint8_t raw;
    uint8_t sub;
    bool suppress;

    if (len < 2U) {
        uds_send_nrc(UDS_SID_SECURITY, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    raw = req[1];
    suppress = ((raw & UDS_SUPPRESS_POSITIVE) != 0U);
    sub = (uint8_t)(raw & 0x7FU);

    if (sub == 0x01U) {
        uint8_t response[6];
        uint32_t seed;

        if (len != 2U) {
            uds_send_nrc(UDS_SID_SECURITY, UDS_NRC_INCORRECT_LENGTH);
            return;
        }

        seed = s_security_unlocked ? 0U : ABOOT_SECURITY_SEED;
        response[0] = (uint8_t)(UDS_SID_SECURITY + 0x40U);
        response[1] = 0x01U;
        response[2] = (uint8_t)(seed >> 24U);
        response[3] = (uint8_t)(seed >> 16U);
        response[4] = (uint8_t)(seed >> 8U);
        response[5] = (uint8_t)(seed & 0xFFU);

        if (!suppress) {
            uds_send(response, sizeof(response));
        }
    } else if (sub == 0x02U) {
        uint32_t key;
        uint32_t expected;

        if (len != 6U) {
            uds_send_nrc(UDS_SID_SECURITY, UDS_NRC_INCORRECT_LENGTH);
            return;
        }

        key = uds_be32(&req[2]);
        expected = ABOOT_SECURITY_SEED ^ ABOOT_SECURITY_KEY_MASK;

        if (key != expected) {
            uds_send_nrc(UDS_SID_SECURITY, UDS_NRC_INVALID_KEY);
            return;
        }

        s_security_unlocked = true;

        if (!suppress) {
            uint8_t response[2];

            response[0] = (uint8_t)(UDS_SID_SECURITY + 0x40U);
            response[1] = 0x02U;
            uds_send(response, sizeof(response));
        }
    } else {
        uds_send_nrc(UDS_SID_SECURITY, UDS_NRC_SUBFUNCTION_NOT_SUPPORTED);
    }
}

static void uds_read_did(const uint8_t *req, uint32_t len)
{
    uint8_t response[UDS_RESPONSE_BUFFER_SIZE];
    uint32_t pos = 0U;
    uint32_t i;

    if ((len < 3U) || (((len - 1U) % 2U) != 0U)) {
        uds_send_nrc(UDS_SID_READ_DID, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    response[pos] = (uint8_t)(UDS_SID_READ_DID + 0x40U);
    pos++;

    for (i = 1U; i < len; i += 2U) {
        uint16_t did = (uint16_t)(((uint16_t)req[i] << 8U) |
                                  (uint16_t)req[i + 1U]);

        if (!uds_did_lookup(did, response, &pos)) {
            uds_send_nrc(UDS_SID_READ_DID, UDS_NRC_REQUEST_OUT_OF_RANGE);
            return;
        }
    }

    uds_send(response, pos);
}

static void uds_routine_control(const uint8_t *req, uint32_t len)
{
    uint8_t raw;
    uint8_t sub;
    bool suppress;
    uint16_t rid;
    const uint8_t *params;
    uint32_t params_len;
    flash_service_result_t result = FLASH_SERVICE_OK;

    if (len < 4U) {
        uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    raw = req[1];
    suppress = ((raw & UDS_SUPPRESS_POSITIVE) != 0U);
    sub = (uint8_t)(raw & 0x7FU);

    if (sub != 0x01U) {
        uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_SUBFUNCTION_NOT_SUPPORTED);
        return;
    }

    rid = (uint16_t)(((uint16_t)req[2] << 8U) | (uint16_t)req[3]);
    params = &req[4];
    params_len = len - 4U;

    if (rid == UDS_ROUTINE_ERASE || rid == UDS_ROUTINE_ERASE_APP) {
        if (params_len > 1U) {
            uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_INCORRECT_LENGTH);
            return;
        }
#if ABOOT_IS_PBL
        /* PBL calls the RAM SBL to erase App segments.  The SBL must be
         * loaded and validated first. */
        if (sbl_loader_api() == 0) {
            uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_CONDITIONS_NOT_CORRECT);
            return;
        }
#else
        if (params_len == 1U) {
            const BootTableEntry_t *desc =
                boot_table_get((uint32_t)params[0]);

            if (desc == 0) {
                uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_REQUEST_OUT_OF_RANGE);
                return;
            }
        }
#endif

        uds_send_pending(UDS_SID_ROUTINE);
        result = flash_service_erase(params, params_len);
        if (result == FLASH_SERVICE_ERR_SEQUENCE) {
            uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_CONDITIONS_NOT_CORRECT);
            return;
        }
        if (result == FLASH_SERVICE_ERR_PARAM) {
            uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_REQUEST_OUT_OF_RANGE);
            return;
        }
        if (result != FLASH_SERVICE_OK) {
            uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_GENERAL_PROGRAMMING_FAILURE);
            return;
        }
    } else if (rid == UDS_ROUTINE_CHECK) {
        result = flash_service_finalize(params, params_len);
        if (result == FLASH_SERVICE_ERR_SEQUENCE) {
            uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_REQUEST_SEQUENCE_ERROR);
            return;
        }
        if (result == FLASH_SERVICE_ERR_PARAM) {
            uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_INCORRECT_LENGTH);
            return;
        }
        if ((result == FLASH_SERVICE_ERR_CRC) ||
            (result == FLASH_SERVICE_ERR_FLASH)) {
            uds_send_nrc(UDS_SID_ROUTINE,
                         UDS_NRC_GENERAL_PROGRAMMING_FAILURE);
            return;
        }
        if (result != FLASH_SERVICE_OK) {
            uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_CONDITIONS_NOT_CORRECT);
            return;
        }
    } else if (rid == UDS_ROUTINE_PRECHECK) {
        /* 0x0203: no state change; preconditions reported as met. */
    } else {
        uds_send_nrc(UDS_SID_ROUTINE, UDS_NRC_REQUEST_OUT_OF_RANGE);
        return;
    }

    if (!suppress) {
        uint8_t response[5];

        response[0] = (uint8_t)(UDS_SID_ROUTINE + 0x40U);
        response[1] = sub;
        response[2] = (uint8_t)(rid >> 8U);
        response[3] = (uint8_t)(rid & 0xFFU);
        response[4] = 0x00U;
        uds_send(response, sizeof(response));
    }
}

static void uds_request_download(const uint8_t *req, uint32_t len)
{
    uint8_t alfid;
    uint32_t addr_len;
    uint32_t size_len;
    uint32_t addr;
    uint32_t size;
    uint32_t slot = 0U;
    uint32_t max_block;
    flash_service_result_t result;
    bool erase_first = false;

    if (len < 3U) {
        uds_send_nrc(UDS_SID_REQUEST_DOWNLOAD, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    if (req[1] != 0x00U) {
        uds_send_nrc(UDS_SID_REQUEST_DOWNLOAD, UDS_NRC_REQUEST_OUT_OF_RANGE);
        return;
    }

    alfid = req[2];
    addr_len = (uint32_t)(alfid >> 4U);
    size_len = (uint32_t)(alfid & 0x0FU);
    if ((addr_len < 1U) || (addr_len > 4U) ||
        (size_len < 1U) || (size_len > 4U) ||
        (len != (3U + addr_len + size_len))) {
        uds_send_nrc(UDS_SID_REQUEST_DOWNLOAD, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    addr = uds_be_n(&req[3], addr_len);
    size = uds_be_n(&req[3U + addr_len], size_len);
    if (size == 0U) {
        uds_send_nrc(UDS_SID_REQUEST_DOWNLOAD, UDS_NRC_REQUEST_OUT_OF_RANGE);
        return;
    }

    result = flash_service_check_download(addr, size, &slot);
    if (result != FLASH_SERVICE_OK) {
        uds_send_nrc(UDS_SID_REQUEST_DOWNLOAD, UDS_NRC_REQUEST_OUT_OF_RANGE);
        return;
    }
    (void)slot;

    flash_service_abort();

#if ABOOT_IS_PBL
    erase_first = false;
#else
    erase_first = (ABOOT_AUTO_ERASE_ON_DOWNLOAD != 0);
#endif
    if (erase_first) {
        uds_send_pending(UDS_SID_REQUEST_DOWNLOAD);
    }

    result = flash_service_begin_download(addr, size, erase_first);
    if (result != FLASH_SERVICE_OK) {
        if (result == FLASH_SERVICE_ERR_RANGE) {
            uds_send_nrc(UDS_SID_REQUEST_DOWNLOAD, UDS_NRC_REQUEST_OUT_OF_RANGE);
        } else if (result == FLASH_SERVICE_ERR_PARAM) {
            uds_send_nrc(UDS_SID_REQUEST_DOWNLOAD,
                         UDS_NRC_CONDITIONS_NOT_CORRECT);
        } else {
            uds_send_nrc(UDS_SID_REQUEST_DOWNLOAD,
                         UDS_NRC_GENERAL_PROGRAMMING_FAILURE);
        }
        return;
    }

    max_block = ABOOT_UDS_MAX_BLOCK_LENGTH + 2U;
    {
        uint8_t response[4];

        response[0] = (uint8_t)(UDS_SID_REQUEST_DOWNLOAD + 0x40U);
        response[1] = 0x20U;
        response[2] = (uint8_t)((max_block >> 8U) & 0xFFU);
        response[3] = (uint8_t)(max_block & 0xFFU);
        uds_send(response, sizeof(response));
    }
}

static void uds_transfer_data(const uint8_t *req, uint32_t len)
{
    uint32_t payload_len;
    uint8_t bsc;
    flash_service_result_t result;
    bool abort_download = false;

    if (len < 3U) {
        uds_send_nrc(UDS_SID_TRANSFER_DATA, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    payload_len = len - 2U;
    if (payload_len > ABOOT_UDS_MAX_BLOCK_LENGTH) {
        uds_send_nrc(UDS_SID_TRANSFER_DATA, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    bsc = req[1];

    if (!flash_service_download_active()) {
        uds_send_nrc(UDS_SID_TRANSFER_DATA, UDS_NRC_REQUEST_SEQUENCE_ERROR);
        return;
    }

    result = flash_service_transfer(bsc, &req[2], payload_len);
    if (result == FLASH_SERVICE_OK) {
        uint8_t response[2];

        response[0] = (uint8_t)(UDS_SID_TRANSFER_DATA + 0x40U);
        response[1] = bsc;
        uds_send(response, sizeof(response));
        return;
    }

    switch (result) {
    case FLASH_SERVICE_ERR_BSC:
        uds_send_nrc(UDS_SID_TRANSFER_DATA,
                     UDS_NRC_WRONG_BLOCK_SEQUENCE);
        break;
    case FLASH_SERVICE_ERR_SEQUENCE:
        uds_send_nrc(UDS_SID_TRANSFER_DATA,
                     UDS_NRC_REQUEST_SEQUENCE_ERROR);
        break;
    case FLASH_SERVICE_ERR_RANGE:
        abort_download = true;
        uds_send_nrc(UDS_SID_TRANSFER_DATA,
                     UDS_NRC_TRANSFER_DATA_SUSPENDED);
        break;
    case FLASH_SERVICE_ERR_PARAM:
        uds_send_nrc(UDS_SID_TRANSFER_DATA,
                     UDS_NRC_INCORRECT_LENGTH);
        break;
    case FLASH_SERVICE_ERR_FLASH:
        abort_download = true;
        uds_send_nrc(UDS_SID_TRANSFER_DATA,
                     UDS_NRC_GENERAL_PROGRAMMING_FAILURE);
        break;
    default:
        uds_send_nrc(UDS_SID_TRANSFER_DATA,
                     UDS_NRC_CONDITIONS_NOT_CORRECT);
        break;
    }

    if (abort_download) {
        flash_service_abort();
    }
}

static void uds_transfer_exit(const uint8_t *req, uint32_t len)
{
    uint32_t crc_len;
    flash_service_result_t result;

    crc_len = len - 1U;
    if ((crc_len != 0U) && (crc_len != 4U)) {
        uds_send_nrc(UDS_SID_TRANSFER_EXIT, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    result = flash_service_transfer_exit(&req[1], crc_len, 0);
    if (result == FLASH_SERVICE_OK) {
        uint8_t response[1];

        response[0] = (uint8_t)(UDS_SID_TRANSFER_EXIT + 0x40U);
        uds_send(response, sizeof(response));
        return;
    }

    switch (result) {
    case FLASH_SERVICE_ERR_SEQUENCE:
        uds_send_nrc(UDS_SID_TRANSFER_EXIT,
                     UDS_NRC_REQUEST_SEQUENCE_ERROR);
        break;
    case FLASH_SERVICE_ERR_PARAM:
        uds_send_nrc(UDS_SID_TRANSFER_EXIT,
                     UDS_NRC_REQUEST_SEQUENCE_ERROR);
        break;
    case FLASH_SERVICE_ERR_CRC:
    case FLASH_SERVICE_ERR_FLASH:
        uds_send_nrc(UDS_SID_TRANSFER_EXIT,
                     UDS_NRC_GENERAL_PROGRAMMING_FAILURE);
        break;
    default:
        uds_send_nrc(UDS_SID_TRANSFER_EXIT,
                     UDS_NRC_CONDITIONS_NOT_CORRECT);
        break;
    }
}

static void uds_ecu_reset(const uint8_t *req, uint32_t len)
{
    uint8_t raw;
    uint8_t reset_type;
    bool suppress;

    if (len < 2U) {
        uds_send_nrc(UDS_SID_RESET, UDS_NRC_INCORRECT_LENGTH);
        return;
    }

    raw = req[1];
    suppress = ((raw & UDS_SUPPRESS_POSITIVE) != 0U);
    reset_type = (uint8_t)(raw & 0x7FU);

    if ((reset_type != UDS_RESET_HARD) &&
        (reset_type != UDS_RESET_KEY_OFF_ON) &&
        (reset_type != UDS_RESET_SOFT)) {
        uds_send_nrc(UDS_SID_RESET, UDS_NRC_SUBFUNCTION_NOT_SUPPORTED);
        return;
    }

    if (!suppress) {
        uint8_t response[2];

        response[0] = (uint8_t)(UDS_SID_RESET + 0x40U);
        response[1] = reset_type;
        uds_send(response, sizeof(response));
    }

    s_deferred_action = (uint8_t)UDS_ACTION_RESET;
}

static void uds_execute_deferred(void)
{
    uint8_t action = s_deferred_action;

    s_deferred_action = (uint8_t)UDS_ACTION_NONE;

    if (action == (uint8_t)UDS_ACTION_RESET) {
#if !ABOOT_IS_PBL
#if ABOOT_PERSIST_ENABLED
        (void)boot_persist_save();
#endif
#endif
        hal_retention_prepare();
        hal_system_reset();
    } else {
        /* No deferred action. */
    }
}

static void uds_handle_request(const uint8_t *req, uint32_t len)
{
    uint8_t sid;

    if ((req == 0) || (len == 0U)) {
        return;
    }

    s_s3_last_ms = hal_time_get_ms();
    sid = req[0];

    if (!uds_service_known(sid)) {
        uds_send_nrc(sid, UDS_NRC_SERVICE_NOT_SUPPORTED);
        return;
    }

    if (!uds_is_precheck_request(req, len) && !uds_session_allows(sid)) {
        uds_send_nrc(sid, UDS_NRC_SERVICE_NOT_IN_SESSION);
        return;
    }

    if (!uds_is_precheck_request(req, len) &&
        uds_service_needs_security(sid) && !uds_security_granted()) {
        uds_send_nrc(sid, UDS_NRC_SECURITY_ACCESS_DENIED);
        return;
    }

    switch (sid) {
    case UDS_SID_SESSION:
        uds_session_control(req, len);
        break;
    case UDS_SID_RESET:
        uds_ecu_reset(req, len);
        break;
    case UDS_SID_READ_DID:
        uds_read_did(req, len);
        break;
    case UDS_SID_SECURITY:
        uds_security_access(req, len);
        break;
    case UDS_SID_ROUTINE:
        uds_routine_control(req, len);
        break;
    case UDS_SID_REQUEST_DOWNLOAD:
        uds_request_download(req, len);
        break;
    case UDS_SID_TRANSFER_DATA:
        uds_transfer_data(req, len);
        break;
    case UDS_SID_TRANSFER_EXIT:
        uds_transfer_exit(req, len);
        break;
    case UDS_SID_TESTER_PRESENT:
        uds_tester_present(req, len);
        break;
    default:
        uds_send_nrc(sid, UDS_NRC_SERVICE_NOT_SUPPORTED);
        break;
    }

    if (s_deferred_action != (uint8_t)UDS_ACTION_NONE) {
        uds_execute_deferred();
    }
}

void uds_server_init(void)
{
    isotp_init(&s_channel,
               ABOOT_CAN_REQUEST_ID,
               ABOOT_CAN_RESPONSE_ID,
               (ABOOT_CAN_EXTENDED != 0U),
               (ABOOT_CAN_FD_ENABLED != 0U));

    flash_service_init();

    s_deferred_action = (uint8_t)UDS_ACTION_NONE;
    s_s3_last_ms = hal_time_get_ms();

#if ABOOT_IS_PBL
    s_session = UDS_SF_DEFAULT;
    s_security_unlocked = false;

    /* The application may have deferred its 0x11 positive response until
     * after the reset.  Send it once now that the PBL transport is up. */
    {
        uint32_t pending_response = ABOOT_BOOT_RESET_RSP_NONE;

        if (boot_mgr_get_reset_response(&pending_response) &&
            ((pending_response == ABOOT_BOOT_RESET_RSP_HARD) ||
             (pending_response == ABOOT_BOOT_RESET_RSP_KEY_OFF_ON) ||
             (pending_response == ABOOT_BOOT_RESET_RSP_SOFT))) {
            uint8_t response[2];

            response[0] = (uint8_t)(UDS_SID_RESET + 0x40U);
            response[1] = (uint8_t)pending_response;
            uds_send(response, sizeof(response));
            boot_mgr_clear_reset_response();
        }
    }
#else
    /* The SBL continues the programming session already authorised in the
     * PBL and therefore starts unlocked. */
    s_session = UDS_SF_PROGRAMMING;
    s_security_unlocked = true;
#endif
}

void uds_server_poll(void)
{
    uint32_t now = hal_time_get_ms();

    if (((s_session != UDS_SF_DEFAULT) ||
         s_security_unlocked ||
         flash_service_download_active()) &&
        ((now - s_s3_last_ms) >= ABOOT_UDS_S3_TIMEOUT_MS)) {
        s_session = UDS_SF_DEFAULT;
        s_security_unlocked = false;
        flash_service_abort();
        s_deferred_action = (uint8_t)UDS_ACTION_NONE;
        s_s3_last_ms = now;
    }

    isotp_poll(&s_channel);

    if (isotp_rx_ready(&s_channel)) {
        uint8_t request[ABOOT_TP_BUFFER_SIZE];
        uint32_t len = (uint32_t)sizeof(request);

        if (isotp_recv(&s_channel, request, &len, 0U) == 0) {
            uds_handle_request(request, len);
        }
    }
}
