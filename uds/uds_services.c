#include "uds/uds_services.h"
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

int uds_handle_session_control(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_security_access(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_routine_control(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_request_download(const uint8_t *req, uint32_t req_len,
                                 uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_transfer_data(const uint8_t *req, uint32_t req_len,
                              uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_transfer_exit(const uint8_t *req, uint32_t req_len,
                              uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_ecu_reset(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_tester_present(const uint8_t *req, uint32_t req_len,
                               uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_read_data(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}

int uds_handle_clear_dtc(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len)
{
    (void)req; (void)req_len; (void)resp; (void)resp_len;
    return -1; /* TODO: Phase 3 */
}
