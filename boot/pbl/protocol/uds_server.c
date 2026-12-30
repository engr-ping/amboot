/* amboot - PBL programming server over ISO-TP. */
#include "pbl/protocol/uds_server.h"
#include "pbl/protocol/isotp.h"
#include "pbl/protocol/flash_service.h"
#include "amboot/ambootcfg.h"
#include "amboot/boot_manager.h"
#include "amboot/sbl_loader.h"
#include "hal/hal_flash.h"
#include "hal/hal_system.h"
#include "hal/hal_time.h"
#include "hal/hal_wdog.h"
#include "../../../security/uds27_programming.h"

#if AMBOOT_SECURITY_SIZE != UDS27_PROGRAMMING_SIZE
#error "SecurityAccess size does not match the programming profile"
#endif

#define UDS_SID_SESSION           0x10U
#define UDS_SID_RESET             0x11U
#define UDS_SID_READ_DID          0x22U
#define UDS_SID_SECURITY          0x27U
#define UDS_SID_WRITE_DID         0x2EU
#define UDS_SID_ROUTINE           0x31U
#define UDS_SID_REQUEST_DOWNLOAD  0x34U
#define UDS_SID_TRANSFER_DATA     0x36U
#define UDS_SID_TRANSFER_EXIT     0x37U
#define UDS_SID_TESTER_PRESENT    0x3EU

#define UDS_SF_DEFAULT            0x01U
#define UDS_SF_PROGRAMMING        0x02U
#define UDS_SF_EXTENDED           0x03U
#define UDS_SUPPRESS_POSITIVE     0x80U
#define UDS_ROUTINE_ERASE         0xFF00U
#define UDS_ROUTINE_DEPENDENCIES  0xFF01U
#define UDS_ROUTINE_SBL           0xFF03U
#define UDS_ROUTINE_CRC           0x0202U
#define UDS_ROUTINE_PRECHECK      0x0203U
#define UDS_DID_FINGERPRINT       0xF107U

#define NRC_SERVICE_NOT_SUPPORTED       0x11U
#define NRC_SUBFUNCTION_NOT_SUPPORTED   0x12U
#define NRC_INCORRECT_LENGTH            0x13U
#define NRC_CONDITIONS_NOT_CORRECT      0x22U
#define NRC_REQUEST_SEQUENCE_ERROR      0x24U
#define NRC_REQUEST_OUT_OF_RANGE        0x31U
#define NRC_SECURITY_ACCESS_DENIED      0x33U
#define NRC_INVALID_KEY                 0x35U
#define NRC_EXCEEDED_ATTEMPTS           0x36U
#define NRC_DELAY_NOT_EXPIRED           0x37U
#define NRC_TRANSFER_DATA_SUSPENDED     0x71U
#define NRC_GENERAL_PROGRAMMING_FAILURE 0x72U
#define NRC_WRONG_BLOCK_SEQUENCE        0x73U
#define NRC_RESPONSE_PENDING            0x78U
#define NRC_SERVICE_NOT_IN_SESSION      0x7FU

static isotp_channel_t s_channel;
static uint8_t s_session;
static bool s_fingerprint_read;
static bool s_security_unlocked;
static bool s_seed_pending;
static uint8_t s_seed[AMBOOT_SECURITY_SIZE];
static uint32_t s_failed_keys;
static uint32_t s_lockout_start;
static uint32_t s_s3_last_ms;
static uint32_t s_pending_ms;
static bool s_pending_sent;

static uint16_t uds_be16(const uint8_t *data)
{
    return (uint16_t)(((uint16_t)data[0] << 8U) | data[1]);
}

static uint32_t uds_be32(const uint8_t *data)
{
    return ((uint32_t)uds_be16(data) << 16U) | uds_be16(data + 2U);
}

static void change_session(uint8_t session)
{
    s_session = session;
    s_security_unlocked = false;
    s_seed_pending = false;
    s_fingerprint_read = false;
    flash_service_init();
    s_s3_last_ms = hal_time_get_ms();
}

static bool uds_send(const uint8_t *data, uint32_t len)
{
    if (isotp_send(&s_channel, data, len, 1000U) != 0) {
        s_seed_pending = false;
        flash_service_abort();
        return false;
    }
    return true;
}

static void uds_reject(uint8_t sid, uint8_t nrc)
{
    uint8_t response[] = { 0x7FU, sid, nrc };
    flash_service_abort();
    s_seed_pending = false;
    (void)uds_send(response, sizeof(response));
}

/* Called between sectors (never while FTFC is busy) and readback chunks. */
static int flash_progress(uint8_t sid)
{
    uint32_t now = hal_time_get_ms();
    uint32_t interval = s_pending_sent ? AMBOOT_UDS_P2_STAR_TIMEOUT_MS / 2U :
                        (sid == UDS_SID_ROUTINE ? 0U : AMBOOT_UDS_P2_TIMEOUT_MS / 2U);
    const uint8_t pending[] = { 0x7FU, sid, NRC_RESPONSE_PENDING };
    hal_wdog_feed();
    if (now - s_pending_ms >= interval) {
        if (!uds_send(pending, sizeof(pending))) {
            return -1;
        }
        s_pending_ms = now;
        s_pending_sent = true;
    }
    return 0;
}

static int routine_progress(void)
{
    return flash_progress(UDS_SID_ROUTINE);
}

static int download_progress(void)
{
    return flash_progress(UDS_SID_REQUEST_DOWNLOAD);
}

static void flash_error(uint8_t sid, flash_service_result_t result)
{
    uint8_t nrc;
    switch (result) {
    case FLASH_SERVICE_ERR_PARAM:     nrc = NRC_INCORRECT_LENGTH; break;
    case FLASH_SERVICE_ERR_SEQUENCE:  nrc = NRC_REQUEST_SEQUENCE_ERROR; break;
    case FLASH_SERVICE_ERR_RANGE:     nrc = NRC_REQUEST_OUT_OF_RANGE; break;
    case FLASH_SERVICE_ERR_BSC:       nrc = NRC_WRONG_BLOCK_SEQUENCE; break;
    case FLASH_SERVICE_ERR_SIZE:      nrc = NRC_TRANSFER_DATA_SUSPENDED; break;
    case FLASH_SERVICE_ERR_CONDITION: nrc = NRC_CONDITIONS_NOT_CORRECT; break;
    default:                          nrc = NRC_GENERAL_PROGRAMMING_FAILURE; break;
    }
    uds_reject(sid, nrc);
}

static void uds_read_did(const uint8_t *req, uint32_t len)
{
    uint8_t response[128];
    uint32_t pos = 1U;
    uint32_t i;
    bool read_fingerprint = false;

    response[0] = 0x62U;
    if ((len < 3U) || ((len & 1U) == 0U)) {
        uds_reject(req[0], NRC_INCORRECT_LENGTH);
        return;
    }
    for (i = 1U; i < len; i += 2U) {
        const char *text = 0;
        uint16_t did = uds_be16(req + i);
        if (pos + 3U > sizeof(response)) {
            uds_reject(req[0], NRC_REQUEST_OUT_OF_RANGE);
            return;
        }
        response[pos++] = req[i];
        response[pos++] = req[i + 1U];
        switch (did) {
        case UDS_DID_FINGERPRINT:
            if (s_session != UDS_SF_PROGRAMMING) {
                uds_reject(req[0], NRC_SERVICE_NOT_IN_SESSION);
                return;
            }
            if (pos + AMBOOT_FINGERPRINT_SIZE > sizeof(response)) {
                uds_reject(req[0], NRC_REQUEST_OUT_OF_RANGE);
                return;
            }
            if (hal_flash_read(AMBOOT_FINGERPRINT_ADDR, response + pos,
                               AMBOOT_FINGERPRINT_SIZE) != 0) {
                uds_reject(req[0], NRC_GENERAL_PROGRAMMING_FAILURE);
                return;
            }
            pos += AMBOOT_FINGERPRINT_SIZE;
            read_fingerprint = true;
            break;
        case 0xF180U: text = "AMBOOT-PBL"; break;
        case 0xF186U: response[pos++] = s_session; break;
        case 0xF189U: text = "0.1.0"; break;
        case 0xF190U: text = "AMBOOT00000000001"; break;
        case 0xF195U: text = "S32K144"; break;
        default:
            uds_reject(req[0], NRC_REQUEST_OUT_OF_RANGE);
            return;
        }
        while ((text != 0) && (*text != '\0')) {
            if (pos == sizeof(response)) {
                uds_reject(req[0], NRC_REQUEST_OUT_OF_RANGE);
                return;
            }
            response[pos++] = (uint8_t)*text++;
        }
    }
    if (uds_send(response, pos) && read_fingerprint) {
        s_fingerprint_read = true;
    }
}

/* Timing-mixed PRNG for bench interoperability, not production entropy. */
static void generate_seed(void)
{
    static uint32_t state = 0x9E3779B9UL;
    uint32_t i;
    state ^= hal_time_get_ticks() ^ hal_time_get_ms();
    if (state == 0U) {
        state = 1U;
    }
    for (i = 0U; i < sizeof(s_seed); i++) {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        s_seed[i] = (uint8_t)state;
    }
}

static void uds_security_access(const uint8_t *req, uint32_t len)
{
    uint8_t response[2U + AMBOOT_SECURITY_SIZE];
    uint32_t response_len = 2U;
    uint32_t i;
    if (len < 2U) {
        uds_reject(req[0], NRC_INCORRECT_LENGTH);
        return;
    }
    response[0] = 0x67U;
    response[1] = req[1] & 0x7FU;
    if (s_failed_keys >= AMBOOT_SECURITY_MAX_ATTEMPTS) {
        if (hal_time_get_ms() - s_lockout_start < AMBOOT_SECURITY_DELAY_MS) {
            uds_reject(req[0], NRC_DELAY_NOT_EXPIRED);
            return;
        }
        s_failed_keys = 0U;
    }
    if (response[1] == AMBOOT_SECURITY_REQUEST_SEED) {
        if (len != 2U) {
            uds_reject(req[0], NRC_INCORRECT_LENGTH);
            return;
        }
        if (!s_fingerprint_read) {
            uds_reject(req[0], NRC_REQUEST_SEQUENCE_ERROR);
            return;
        }
        if (!s_security_unlocked) {
            generate_seed();
            s_seed_pending = true;
        }
        for (i = 0U; i < sizeof(s_seed); i++) {
            response[i + 2U] = s_security_unlocked ? 0U : s_seed[i];
        }
        response_len = sizeof(response);
    } else if (response[1] == AMBOOT_SECURITY_SEND_KEY) {
        uint8_t expected[AMBOOT_SECURITY_SIZE];
        uint8_t difference = 0U;
        if (len != sizeof(response)) {
            uds_reject(req[0], NRC_INCORRECT_LENGTH);
            return;
        }
        if (!s_seed_pending) {
            uds_reject(req[0], NRC_REQUEST_SEQUENCE_ERROR);
            return;
        }
        s_seed_pending = false;
        uds27_programming_key(s_seed, expected);
        for (i = 0U; i < sizeof(expected); i++) {
            difference |= expected[i] ^ req[i + 2U];
        }
        if (difference != 0U) {
            s_failed_keys++;
            if (s_failed_keys >= AMBOOT_SECURITY_MAX_ATTEMPTS) {
                s_lockout_start = hal_time_get_ms();
                uds_reject(req[0], NRC_EXCEEDED_ATTEMPTS);
            } else {
                uds_reject(req[0], NRC_INVALID_KEY);
            }
            return;
        }
        s_failed_keys = 0U;
        s_security_unlocked = true;
    } else {
        uds_reject(req[0], NRC_SUBFUNCTION_NOT_SUPPORTED);
        return;
    }
    if ((req[1] & UDS_SUPPRESS_POSITIVE) == 0U) {
        (void)uds_send(response, response_len);
    }
}

static void uds_routine_control(const uint8_t *req, uint32_t len)
{
    uint8_t response[5] = { 0x71U, 0x01U, 0U, 0U, 0U };
    flash_service_result_t result;
    if (len < 4U) {
        uds_reject(req[0], NRC_INCORRECT_LENGTH);
        return;
    }
    if ((req[1] & 0x7FU) != 1U) {
        uds_reject(req[0], NRC_SUBFUNCTION_NOT_SUPPORTED);
        return;
    }
    s_pending_sent = false;
    switch (uds_be16(req + 2U)) {
    case UDS_ROUTINE_ERASE:
        result = (len == 9U) ? flash_service_erase(req[4], uds_be32(req + 5U), routine_progress)
                             : FLASH_SERVICE_ERR_PARAM;
        break;
    case UDS_ROUTINE_SBL:
        result = (len == 4U) ? flash_service_validate_sbl() : FLASH_SERVICE_ERR_PARAM;
        break;
    case UDS_ROUTINE_CRC:
        result = (len == 8U) ? flash_service_check_crc(uds_be32(req + 4U), routine_progress)
                             : FLASH_SERVICE_ERR_PARAM;
        break;
    case UDS_ROUTINE_DEPENDENCIES:
        result = (len == 4U) ? flash_service_finalize() : FLASH_SERVICE_ERR_PARAM;
        break;
    case UDS_ROUTINE_PRECHECK:
        result = (len == 4U) ? FLASH_SERVICE_OK : FLASH_SERVICE_ERR_PARAM;
        break;
    default:
        uds_reject(req[0], NRC_REQUEST_OUT_OF_RANGE);
        return;
    }
    if (result == FLASH_SERVICE_ERR_FLASH) {
        flash_service_abort();
        response[4] = 1U;
    } else if (result != FLASH_SERVICE_OK) {
        flash_error(req[0], result);
        return;
    }
    if (s_pending_sent || ((req[1] & UDS_SUPPRESS_POSITIVE) == 0U)) {
        response[2] = req[2];
        response[3] = req[3];
        (void)uds_send(response, sizeof(response));
    }
}

static void uds_download(const uint8_t *req, uint32_t len)
{
    const uint32_t max_block = AMBOOT_UDS_MAX_BLOCK_LENGTH + 2U;
    uint8_t response[4] = { (uint8_t)(req[0] + 0x40U) };
    uint32_t response_len;
    flash_service_result_t result;
    switch (req[0]) {
    case UDS_SID_WRITE_DID:
        if (len != 3U + AMBOOT_FINGERPRINT_SIZE) {
            uds_reject(req[0], NRC_INCORRECT_LENGTH);
            return;
        }
        if (uds_be16(req + 1U) != UDS_DID_FINGERPRINT) {
            uds_reject(req[0], NRC_REQUEST_OUT_OF_RANGE);
            return;
        }
        result = flash_service_write_fingerprint(req + 3U);
        response[1] = req[1];
        response[2] = req[2];
        response_len = 3U;
        break;
    case UDS_SID_REQUEST_DOWNLOAD:
        if (len != 11U) {
            uds_reject(req[0], NRC_INCORRECT_LENGTH);
            return;
        }
        if ((req[1] != 0U) || (req[2] != 0x44U)) {
            uds_reject(req[0], NRC_REQUEST_OUT_OF_RANGE);
            return;
        }
        s_pending_sent = false;
        s_pending_ms = hal_time_get_ms();
        result = flash_service_begin_download(uds_be32(req + 3U), uds_be32(req + 7U), download_progress);
        response[1] = 0x20U;
        response[2] = (uint8_t)(max_block >> 8U);
        response[3] = (uint8_t)max_block;
        response_len = 4U;
        break;
    case UDS_SID_TRANSFER_DATA:
        if ((len < 3U) || (len > max_block)) {
            uds_reject(req[0], NRC_INCORRECT_LENGTH);
            return;
        }
        result = flash_service_transfer(req[1], req + 2U, len - 2U);
        response[1] = req[1];
        response_len = 2U;
        break;
    case UDS_SID_TRANSFER_EXIT:
        result = (len == 1U) ? flash_service_transfer_exit() : FLASH_SERVICE_ERR_PARAM;
        response_len = 1U;
        break;
    default:
        uds_reject(req[0], NRC_SERVICE_NOT_SUPPORTED);
        return;
    }
    if (result != FLASH_SERVICE_OK) {
        flash_error(req[0], result);
        return;
    }
    (void)uds_send(response, response_len);
}

static void uds_control(const uint8_t *req, uint32_t len)
{
    uint8_t response[2];
    uint8_t sub;
    if (len != 2U) {
        uds_reject(req[0], NRC_INCORRECT_LENGTH);
        return;
    }
    sub = req[1] & 0x7FU;
    if (req[0] == UDS_SID_SESSION) {
        if ((sub < UDS_SF_DEFAULT) || (sub > UDS_SF_EXTENDED)) {
            uds_reject(req[0], NRC_SUBFUNCTION_NOT_SUPPORTED);
            return;
        }
        change_session(sub);
    } else if (req[0] == UDS_SID_TESTER_PRESENT) {
        if (sub != 0U) {
            uds_reject(req[0], NRC_SUBFUNCTION_NOT_SUPPORTED);
            return;
        }
    } else {
        if ((sub < 1U) || (sub > 3U)) {
            uds_reject(req[0], NRC_SUBFUNCTION_NOT_SUPPORTED);
            return;
        }
        if (!flash_service_committed()) {
            uds_reject(req[0], NRC_REQUEST_SEQUENCE_ERROR);
            return;
        }
#if AMBOOT_PERSIST_ENABLED
        const sbl_api_t *api = sbl_loader_api();
        uint32_t active;
        uint32_t attempts;
        if ((api == 0) || (api->persist_save == 0) || !boot_mgr_get_active_app(&active) ||
            !boot_mgr_get_attempt_count(&attempts) || (api->persist_save(active, attempts) != SBL_OK)) {
            uds_reject(req[0], NRC_GENERAL_PROGRAMMING_FAILURE);
            return;
        }
#endif
    }
    response[0] = (uint8_t)(req[0] + 0x40U);
    response[1] = sub;
    if (((req[1] & UDS_SUPPRESS_POSITIVE) == 0U) && !uds_send(response, sizeof(response))) {
        return;
    }
    if (req[0] == UDS_SID_RESET) {
        hal_time_delay_ms(1U);
        hal_retention_prepare();
        hal_system_reset();
    }
}

static void uds_handle_request(const uint8_t *req, uint32_t len)
{
    uint8_t sid = req[0];
    switch (sid) {
    case UDS_SID_SESSION:
    case UDS_SID_TESTER_PRESENT:
        uds_control(req, len);
        return;
    case UDS_SID_READ_DID:
        uds_read_did(req, len);
        return;
    case UDS_SID_ROUTINE:
        if ((len == 4U) && (req[1] == 1U) && (uds_be16(req + 2U) == UDS_ROUTINE_PRECHECK)) {
            uds_routine_control(req, len);
            return;
        }
        break;
    case UDS_SID_SECURITY:
    case UDS_SID_RESET:
    case UDS_SID_WRITE_DID:
    case UDS_SID_REQUEST_DOWNLOAD:
    case UDS_SID_TRANSFER_DATA:
    case UDS_SID_TRANSFER_EXIT:
        break;
    default:
        uds_reject(sid, NRC_SERVICE_NOT_SUPPORTED);
        return;
    }
    if (s_session != UDS_SF_PROGRAMMING) {
        uds_reject(sid, NRC_SERVICE_NOT_IN_SESSION);
    } else if (sid == UDS_SID_SECURITY) {
        uds_security_access(req, len);
    } else if (!s_security_unlocked && !AMBOOT_SKIP_SECURITY) {
        uds_reject(sid, NRC_SECURITY_ACCESS_DENIED);
    } else if (sid == UDS_SID_RESET) {
        uds_control(req, len);
    } else if (sid == UDS_SID_ROUTINE) {
        uds_routine_control(req, len);
    } else {
        uds_download(req, len);
    }
}

void uds_server_init(void)
{
    uint32_t pending;
    isotp_init(&s_channel, AMBOOT_CAN_REQUEST_ID, AMBOOT_CAN_RESPONSE_ID,
               AMBOOT_CAN_EXTENDED != 0U, AMBOOT_CAN_FD_ENABLED != 0U);
    change_session(UDS_SF_DEFAULT);
    s_failed_keys = 0U;
    if (boot_mgr_get_reset_response(&pending) &&
        (pending >= AMBOOT_BOOT_RESET_RSP_HARD) && (pending <= AMBOOT_BOOT_RESET_RSP_SOFT)) {
        uint8_t response[] = { 0x51U, (uint8_t)pending };
        if (uds_send(response, sizeof(response))) {
            boot_mgr_clear_reset_response();
        }
    }
}

void uds_server_poll(void)
{
    if ((s_session != UDS_SF_DEFAULT) &&
        (hal_time_get_ms() - s_s3_last_ms >= AMBOOT_UDS_S3_TIMEOUT_MS)) {
        change_session(UDS_SF_DEFAULT);
    }
    isotp_poll(&s_channel);
    if (isotp_rx_ready(&s_channel)) {
        uint8_t request[AMBOOT_TP_BUFFER_SIZE];
        uint32_t len = sizeof(request);
        if ((isotp_recv(&s_channel, request, &len, 0U) == 0) && (len > 0U)) {
            uds_handle_request(request, len);
            s_s3_last_ms = hal_time_get_ms();
        }
    }
}
