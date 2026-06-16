#include "uds/uds_services.h"
#include "core/flash_engine.h"
#include "core/boot_manager.h"
#include "core/crc.h"
#include "config/bootloader_config.h"
#include <string.h>

/* ── NRC codes ── */
#define NRC_POSITIVE            0x00u
#define NRC_SERVICE_NOT_SUPP    0x11u
#define NRC_SUBFUNC_NOT_SUPP    0x12u
#define NRC_INCORRECT_LEN       0x13u
#define NRC_COND_NOT_CORRECT    0x22u
#define NRC_REQ_OUT_OF_RANGE    0x31u
#define NRC_SEC_ACCESS_DENIED   0x33u
#define NRC_INVALID_KEY         0x35u
#define NRC_REQ_SEQ_ERR         0x24u
#define NRC_GENERAL_REJECT      0x10u
#define NRC_BUSY_REPEAT_REQ     0x21u
#define NRC_RESPONSE_PENDING    0x78u

/* ── Session types ── */
#define SESSION_DEFAULT         0x01u
#define SESSION_PROGRAMMING     0x02u
#define SESSION_EXTENDED        0x03u

/* ── RoutineControl types ── */
#define ROUTINE_START           0x01u
#define ROUTINE_STOP            0x02u
#define ROUTINE_REQUEST_RESULT  0x03u

/* ── Routine IDs ── */
#define RID_ERASE_MEMORY        0xFF00u
#define RID_CHECKSUM            0xFF01u
#define RID_VERIFY              0xFF02u

/* ── Security access types ── */
#define SEC_ACCESS_SEED         0x01u
#define SEC_ACCESS_KEY          0x02u

/* ── Reset types ── */
#define RESET_HARD              0x01u
#define RESET_KEY_OFF_ON        0x02u
#define RESET_SOFT              0x03u

/* ── DID definitions ── */
#define DID_BOOTLOADER_VERSION  0xF100u
#define DID_FIRMWARE_VERSION    0xF101u
#define DID_SERIAL_NUMBER       0xF110u

/* ── Download format ── */
#define DL_FMT_ZIP              0x00u
#define DL_FMT_UNCOMPRESSED     0x00u

/* ── Global state ── */
static uint8_t  current_session      = SESSION_DEFAULT;
static uint32_t session_timer        = 0;
static uint8_t  security_unlocked    = 0;
static uint8_t  download_in_progress = 0;
static uint32_t dl_address           = 0;
static uint32_t dl_size              = 0;
static uint32_t dl_received          = 0;
static uint8_t  dl_block_counter     = 0;

/* ── Helper: build positive response ── */
static int make_positive(uint8_t *resp, uint32_t *resp_len,
                         uint8_t sid, const uint8_t *data, uint32_t data_len)
{
    resp[0] = sid + 0x40u;
    if (data && data_len > 0) {
        memcpy(&resp[1], data, data_len);
    }
    *resp_len = 1u + data_len;
    return 0;
}

/* ── Helper: build negative response ── */
static int make_negative(uint8_t *resp, uint32_t *resp_len,
                         uint8_t sid, uint8_t nrc)
{
    resp[0] = 0x7Fu;
    resp[1] = sid;
    resp[2] = nrc;
    *resp_len = 3u;
    return 0;
}

/* ── Helper: check session ── */
static uint8_t check_session(uint8_t required)
{
    if (current_session != required) return 0;
    /* Check S3 timeout */
    /* In real implementation, compare with session_timer */
    return 1;
}

/* ── Helper: extract 2-byte value ── */
static uint16_t get_u16(const uint8_t *data)
{
    return ((uint16_t)data[0] << 8) | data[1];
}

/* ── Helper: extract 4-byte value ── */
static uint32_t get_u32(const uint8_t *data)
{
    return ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
           ((uint32_t)data[2] <<  8) | (uint32_t)data[3];
}

/* ── Helper: store 4-byte value ── */
static void put_u32(uint8_t *data, uint32_t val)
{
    data[0] = (uint8_t)(val >> 24);
    data[1] = (uint8_t)(val >> 16);
    data[2] = (uint8_t)(val >> 8);
    data[3] = (uint8_t)val;
}

/* ═══════════════════════════════════════════
 *  0x10 DiagnosticSessionControl
 * ═══════════════════════════════════════════ */
int uds_handle_session_control(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len)
{
    if (req_len < 2u) {
        return make_negative(resp, resp_len, 0x10u, NRC_INCORRECT_LEN);
    }

    uint8_t subfunc = req[1] & 0x7Fu; /* suppressPosRsp bit masked */

    switch (subfunc) {
    case SESSION_DEFAULT:
        current_session   = SESSION_DEFAULT;
        security_unlocked = 0;
        download_in_progress = 0;
        session_timer = 0; /* TODO: hal_timer_get_ms() */
        {
            uint8_t data[4] = { 0x00u, 0x32u, 0x01u, 0xF4u }; /* P2=50ms, P2*=5000ms */
            return make_positive(resp, resp_len, 0x10u, data, 4u);
        }

    case SESSION_PROGRAMMING:
        current_session   = SESSION_PROGRAMMING;
        security_unlocked = 0;
        download_in_progress = 0;
        session_timer = 0;
        {
            uint8_t data[4] = { 0x00u, 0x32u, 0x01u, 0xF4u };
            return make_positive(resp, resp_len, 0x10u, data, 4u);
        }

    case SESSION_EXTENDED:
        current_session   = SESSION_EXTENDED;
        security_unlocked = 0;
        download_in_progress = 0;
        session_timer = 0;
        {
            uint8_t data[4] = { 0x00u, 0x32u, 0x01u, 0xF4u };
            return make_positive(resp, resp_len, 0x10u, data, 4u);
        }

    default:
        return make_negative(resp, resp_len, 0x10u, NRC_SUBFUNC_NOT_SUPP);
    }
}

/* ═══════════════════════════════════════════
 *  0x27 SecurityAccess (stub)
 * ═══════════════════════════════════════════ */
int uds_handle_security_access(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len)
{
    if (req_len < 2u) {
        return make_negative(resp, resp_len, 0x27u, NRC_INCORRECT_LEN);
    }

    uint8_t subfunc = req[1];

    switch (subfunc) {
    case SEC_ACCESS_SEED:
        /* Return a dummy seed — real implementation uses random + key algorithm */
        {
            uint8_t seed[4] = { 0x12u, 0x34u, 0x56u, 0x78u };
            return make_positive(resp, resp_len, 0x27u, seed, 4u);
        }

    case SEC_ACCESS_KEY:
        if (req_len < 6u) {
            return make_negative(resp, resp_len, 0x27u, NRC_INCORRECT_LEN);
        }
        /* Accept any key for now — real implementation verifies key against seed */
        security_unlocked = 1;
        return make_positive(resp, resp_len, 0x27u, NULL, 0u);

    default:
        return make_negative(resp, resp_len, 0x27u, NRC_SUBFUNC_NOT_SUPP);
    }
}

/* Routine state for RID_ERASE_MEMORY execution */
static struct {
    uint8_t  active;
    uint32_t addr;
    uint32_t size;
} erase_state;

static struct {
    uint8_t  active;
    uint32_t addr;
    uint32_t size;
    uint32_t crc;
} cksum_state;

/* ═══════════════════════════════════════════
 *  0x31 RoutineControl
 * ═══════════════════════════════════════════ */
int uds_handle_routine_control(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len)
{
    if (req_len < 4u) {
        return make_negative(resp, resp_len, 0x31u, NRC_INCORRECT_LEN);
    }

    uint8_t  routine_type = req[1] & 0x7Fu;
    uint16_t routine_id   = get_u16(&req[2]);
    uint8_t  data[8];
    uint32_t data_len = 0;

    switch (routine_type) {
    case ROUTINE_START:
        switch (routine_id) {
        case RID_ERASE_MEMORY:
            /* req[4..7] = address (4 bytes BE), req[8..11] = size (4 bytes BE) */
            if (req_len < 12u) {
                return make_negative(resp, resp_len, 0x31u, NRC_INCORRECT_LEN);
            }
            {
                uint32_t addr = get_u32(&req[4]);
                uint32_t size = get_u32(&req[8]);

                /* Validate range */
                if (addr < BL_APP_BASE ||
                    (addr + size) > (BL_APP_BASE + BL_APP_MAX_SIZE)) {
                    return make_negative(resp, resp_len, 0x31u, NRC_REQ_OUT_OF_RANGE);
                }

                int rc = flash_engine_erase(addr, size);
                if (rc != 0) {
                    return make_negative(resp, resp_len, 0x31u, NRC_GENERAL_REJECT);
                }

                /* Save state for REQUEST_RESULT */
                erase_state.active = 1;
                erase_state.addr   = addr;
                erase_state.size   = size;

                data[0] = 0x00u; /* success */
                data_len = 1u;
                return make_positive(resp, resp_len, 0x31u, data, data_len);
            }

        case RID_CHECKSUM:
            /* req[4..7] = address (4 bytes BE), req[8..11] = size (4 bytes BE) */
            if (req_len < 12u) {
                return make_negative(resp, resp_len, 0x31u, NRC_INCORRECT_LEN);
            }
            {
                uint32_t addr = get_u32(&req[4]);
                uint32_t size = get_u32(&req[8]);

                if (addr + size > BL_APP_BASE + BL_APP_MAX_SIZE) {
                    return make_negative(resp, resp_len, 0x31u, NRC_REQ_OUT_OF_RANGE);
                }

                uint32_t crc = crc32((const uint8_t *)(uintptr_t)addr, size);

                /* Save state */
                cksum_state.active = 1;
                cksum_state.addr   = addr;
                cksum_state.size   = size;
                cksum_state.crc    = crc;

                data[0] = 0x04u; /* CRC32 identifier */
                put_u32(&data[1], crc);
                data_len = 5u;
                return make_positive(resp, resp_len, 0x31u, data, data_len);
            }

        case RID_VERIFY:
            if (req_len < 12u) {
                return make_negative(resp, resp_len, 0x31u, NRC_INCORRECT_LEN);
            }
            {
                uint32_t addr = get_u32(&req[4]);
                uint32_t size = get_u32(&req[8]);

                if (addr + size > BL_APP_BASE + BL_APP_MAX_SIZE) {
                    return make_negative(resp, resp_len, 0x31u, NRC_REQ_OUT_OF_RANGE);
                }

                int rc = flash_engine_verify(addr, &req[12], req_len - 12u);
                if (rc != 0) {
                    data[0] = 0x01u; /* verification failed */
                } else {
                    data[0] = 0x00u; /* verification passed */
                }
                data_len = 1u;
                return make_positive(resp, resp_len, 0x31u, data, data_len);
            }

        default:
            return make_negative(resp, resp_len, 0x31u, NRC_REQ_OUT_OF_RANGE);
        }

    case ROUTINE_REQUEST_RESULT:
        switch (routine_id) {
        case RID_ERASE_MEMORY:
            if (!erase_state.active) {
                return make_negative(resp, resp_len, 0x31u, NRC_COND_NOT_CORRECT);
            }
            data[0] = 0x00u; /* completed */
            put_u32(&data[1], erase_state.addr);
            put_u32(&data[5], erase_state.size);
            data_len = 9u;
            return make_positive(resp, resp_len, 0x31u, data, data_len);

        case RID_CHECKSUM:
            if (!cksum_state.active) {
                return make_negative(resp, resp_len, 0x31u, NRC_COND_NOT_CORRECT);
            }
            data[0] = 0x04u;
            put_u32(&data[1], cksum_state.crc);
            data_len = 5u;
            return make_positive(resp, resp_len, 0x31u, data, data_len);

        default:
            return make_negative(resp, resp_len, 0x31u, NRC_SUBFUNC_NOT_SUPP);
        }

    case ROUTINE_STOP:
        switch (routine_id) {
        case RID_ERASE_MEMORY:
            erase_state.active = 0;
            data[0] = 0x00u;
            return make_positive(resp, resp_len, 0x31u, data, 1u);
        case RID_CHECKSUM:
            cksum_state.active = 0;
            data[0] = 0x00u;
            return make_positive(resp, resp_len, 0x31u, data, 1u);
        default:
            return make_negative(resp, resp_len, 0x31u, NRC_SUBFUNC_NOT_SUPP);
        }

    default:
        return make_negative(resp, resp_len, 0x31u, NRC_SUBFUNC_NOT_SUPP);
    }
}

/* ═══════════════════════════════════════════
 *  0x34 RequestDownload
 * ═══════════════════════════════════════════ */
int uds_handle_request_download(const uint8_t *req, uint32_t req_len,
                                 uint8_t *resp, uint32_t *resp_len)
{
    if (!check_session(SESSION_PROGRAMMING)) {
        return make_negative(resp, resp_len, 0x34u, NRC_COND_NOT_CORRECT);
    }

    if (req_len < 4u) {
        return make_negative(resp, resp_len, 0x34u, NRC_INCORRECT_LEN);
    }

    uint8_t  addr_len     = (req[2] >> 4) & 0x0Fu; /* address length in bytes */
    uint8_t  size_len     = req[2] & 0x0Fu;         /* size length in bytes */
    uint32_t address = 0;
    uint32_t size    = 0;

    if (req_len < (uint32_t)(3u + addr_len + size_len)) {
        return make_negative(resp, resp_len, 0x34u, NRC_INCORRECT_LEN);
    }

    /* Extract address (big-endian) */
    for (uint8_t i = 0; i < addr_len; i++) {
        address |= (uint32_t)req[3u + i] << ((addr_len - 1u - i) * 8u);
    }
    /* Extract size (big-endian) */
    for (uint8_t i = 0; i < size_len; i++) {
        size |= (uint32_t)req[3u + addr_len + i] << ((size_len - 1u - i) * 8u);
    }

    /* Validate address range */
    if (address < BL_APP_BASE ||
        (address + size) > (BL_APP_BASE + BL_APP_MAX_SIZE)) {
        return make_negative(resp, resp_len, 0x34u, NRC_REQ_OUT_OF_RANGE);
    }

    /* Validate size */
    if (size == 0u || size > BL_APP_MAX_SIZE) {
        return make_negative(resp, resp_len, 0x34u, NRC_REQ_OUT_OF_RANGE);
    }

    /* Setup download state */
    dl_address       = address;
    dl_size          = size;
    dl_received      = 0;
    dl_block_counter = 0;
    download_in_progress = 1;

    /* Response: length format (4 bytes max) + max block size */
    {
        uint8_t data[3];
        data[0] = 0x20u; /* 4-byte blockLength */
#if (CANFD_ENABLED == 1)
        put_u32(&data[1], 4096u); /* max block size */
        return make_positive(resp, resp_len, 0x34u, data, 3u);
#else
        put_u32(&data[1], 1024u);
        return make_positive(resp, resp_len, 0x34u, data, 3u);
#endif
    }
}

/* ═══════════════════════════════════════════
 *  0x36 TransferData
 * ═══════════════════════════════════════════ */
int uds_handle_transfer_data(const uint8_t *req, uint32_t req_len,
                              uint8_t *resp, uint32_t *resp_len)
{
    if (!download_in_progress) {
        return make_negative(resp, resp_len, 0x36u, NRC_COND_NOT_CORRECT);
    }

    if (req_len < 2u) {
        return make_negative(resp, resp_len, 0x36u, NRC_INCORRECT_LEN);
    }

    uint8_t block_seq = req[1];
    uint32_t data_len = req_len - 2u;

    /* Check block sequence */
    if (block_seq != dl_block_counter) {
        return make_negative(resp, resp_len, 0x36u, NRC_REQ_SEQ_ERR);
    }

    /* Check overflow */
    if (dl_received + data_len > dl_size) {
        download_in_progress = 0;
        return make_negative(resp, resp_len, 0x36u, NRC_REQ_OUT_OF_RANGE);
    }

    /* Write to flash */
    if (data_len > 0) {
        int rc = flash_engine_write(dl_address + dl_received, &req[2], data_len);
        if (rc != 0) {
            download_in_progress = 0;
            return make_negative(resp, resp_len, 0x36u, NRC_GENERAL_REJECT);
        }
    }

    dl_received += data_len;
    dl_block_counter++;

    /* Positive response echoes blockSeqCounter */
    return make_positive(resp, resp_len, 0x36u, &block_seq, 1u);
}

/* ═══════════════════════════════════════════
 *  0x37 RequestTransferExit
 * ═══════════════════════════════════════════ */
int uds_handle_transfer_exit(const uint8_t *req, uint32_t req_len,
                              uint8_t *resp, uint32_t *resp_len)
{
    (void)req;
    (void)req_len;

    if (!download_in_progress) {
        return make_negative(resp, resp_len, 0x37u, NRC_COND_NOT_CORRECT);
    }

    /* Verify all data was received */
    if (dl_received != dl_size) {
        download_in_progress = 0;
        return make_negative(resp, resp_len, 0x37u, NRC_REQ_OUT_OF_RANGE);
    }

    if (dl_received == 0) {
        download_in_progress = 0;
        return make_negative(resp, resp_len, 0x37u, NRC_REQ_OUT_OF_RANGE);
    }

    download_in_progress = 0;

    return make_positive(resp, resp_len, 0x37u, NULL, 0u);
}

/* ═══════════════════════════════════════════
 *  0x11 ECUReset
 * ═══════════════════════════════════════════ */
int uds_handle_ecu_reset(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len)
{
    if (req_len < 2u) {
        return make_negative(resp, resp_len, 0x11u, NRC_INCORRECT_LEN);
    }

    uint8_t reset_type = req[1] & 0x7Fu;

    switch (reset_type) {
    case RESET_HARD:
        /* Schedule reset after response is sent */
        {
            int rc = make_positive(resp, resp_len, 0x11u, NULL, 0u);
            /* In real impl: send response first, then reset */
            bl_reset();
            return rc;
        }

    case RESET_SOFT:
        {
            int rc = make_positive(resp, resp_len, 0x11u, NULL, 0u);
            bl_reset();
            return rc;
        }

    case RESET_KEY_OFF_ON:
    default:
        return make_negative(resp, resp_len, 0x11u, NRC_SUBFUNC_NOT_SUPP);
    }
}

/* ═══════════════════════════════════════════
 *  0x3E TesterPresent
 * ═══════════════════════════════════════════ */
int uds_handle_tester_present(const uint8_t *req, uint32_t req_len,
                               uint8_t *resp, uint32_t *resp_len)
{
    if (req_len < 2u) {
        return make_negative(resp, resp_len, 0x3Eu, NRC_INCORRECT_LEN);
    }

    uint8_t subfunc = req[1] & 0x7Fu;

    if (subfunc == 0x00u || subfunc == 0x80u) {
        /* 0x00 = zero sub-function, 0x80 = suppress positive response */
        if (subfunc == 0x00u) {
            return make_positive(resp, resp_len, 0x3Eu, NULL, 0u);
        }
        *resp_len = 0;
        return 0; /* suppress positive response */
    }

    return make_negative(resp, resp_len, 0x3Eu, NRC_SUBFUNC_NOT_SUPP);
}

/* ═══════════════════════════════════════════
 *  0x22 ReadDataByIdentifier
 * ═══════════════════════════════════════════ */
int uds_handle_read_data(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len)
{
    if (req_len < 3u) {
        return make_negative(resp, resp_len, 0x22u, NRC_INCORRECT_LEN);
    }

    uint16_t did = get_u16(&req[1]);
    uint8_t  data[8];
    uint32_t data_len = 0;

    switch (did) {
    case DID_BOOTLOADER_VERSION:
        /* Major.Minor.Patch */
        data[0] = 0x01u; data[1] = 0x00u; data[2] = 0x00u;
        data_len = 3u;
        break;

    case DID_FIRMWARE_VERSION:
        data[0] = 0x01u; data[1] = 0x00u; data[2] = 0x00u;
        data_len = 3u;
        break;

    case DID_SERIAL_NUMBER:
        /* 4-byte unique ID */
        put_u32(data, 0x12345678u);
        data_len = 4u;
        break;

    default:
        return make_negative(resp, resp_len, 0x22u, NRC_REQ_OUT_OF_RANGE);
    }

    resp[0] = 0x62u;
    resp[1] = (uint8_t)(did >> 8);
    resp[2] = (uint8_t)(did & 0xFFu);
    memcpy(&resp[3], data, data_len);
    *resp_len = 3u + data_len;
    return 0;
}

/* ═══════════════════════════════════════════
 *  0x14 ClearDTC (stub)
 * ═══════════════════════════════════════════ */
int uds_handle_clear_dtc(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len)
{
    (void)req;
    (void)req_len;
    /* Stub — no DTC storage in bootloader */
    return make_positive(resp, resp_len, 0x14u, NULL, 0u);
}
