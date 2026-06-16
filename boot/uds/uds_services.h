#ifndef UDS_SERVICES_H
#define UDS_SERVICES_H

#include <stdint.h>

/* ── UDS service handlers ── */
int uds_handle_session_control(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len);
int uds_handle_security_access(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len);
int uds_handle_routine_control(const uint8_t *req, uint32_t req_len,
                                uint8_t *resp, uint32_t *resp_len);
int uds_handle_request_download(const uint8_t *req, uint32_t req_len,
                                 uint8_t *resp, uint32_t *resp_len);
int uds_handle_transfer_data(const uint8_t *req, uint32_t req_len,
                              uint8_t *resp, uint32_t *resp_len);
int uds_handle_transfer_exit(const uint8_t *req, uint32_t req_len,
                              uint8_t *resp, uint32_t *resp_len);
int uds_handle_ecu_reset(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len);
int uds_handle_tester_present(const uint8_t *req, uint32_t req_len,
                               uint8_t *resp, uint32_t *resp_len);
int uds_handle_read_data(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len);
int uds_handle_clear_dtc(const uint8_t *req, uint32_t req_len,
                          uint8_t *resp, uint32_t *resp_len);

#endif /* UDS_SERVICES_H */
