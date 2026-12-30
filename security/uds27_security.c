/*
 * uds27_security.c - UDS 0x27 SecurityAccess helper DLL implementation.
 *
 * Algorithm matches the bootloader placeholder implementation:
 *   key = seed ^ UDS27_KEY_MASK (0xA5A55A5A), 4-byte big-endian on the wire.
 */
#include "uds27_security.h"
#include "uds27_programming.h"

#include <stddef.h>

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24U) |
           ((uint32_t)p[1] << 16U) |
           ((uint32_t)p[2] << 8U) |
           (uint32_t)p[3];
}

static void write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24U);
    p[1] = (uint8_t)(v >> 16U);
    p[2] = (uint8_t)(v >> 8U);
    p[3] = (uint8_t)(v & 0xFFU);
}

static int hex_nibble(char c)
{
    if ((c >= '0') && (c <= '9')) {
        return (int)(c - '0');
    }
    if ((c >= 'a') && (c <= 'f')) {
        return (int)(c - 'a') + 10;
    }
    if ((c >= 'A') && (c <= 'F')) {
        return (int)(c - 'A') + 10;
    }
    return -1;
}

static int is_hex_separator(char c)
{
    return (c == ' ') || (c == '\t') || (c == '\r') || (c == '\n') ||
           (c == ',') || (c == ';') || (c == ':') || (c == '-');
}

static int32_t parse_hex_frame(const char *hex,
                               uint8_t *out,
                               uint32_t capacity,
                               uint32_t *len_out)
{
    const char *p = hex;
    uint32_t n = 0U;

    for (;;) {
        int hi;
        int lo;

        while ((*p != '\0') && is_hex_separator(*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if ((*p == '0') && ((p[1] == 'x') || (p[1] == 'X'))) {
            p += 2;
        }
        hi = hex_nibble(*p);
        if (hi < 0) {
            return UDS27_ERR_INVALID_HEX;
        }
        lo = hex_nibble(p[1]);
        if (lo < 0) {
            return UDS27_ERR_INVALID_HEX;
        }
        if (n >= capacity) {
            return UDS27_ERR_INVALID_HEX;
        }
        out[n] = (uint8_t)((hi << 4) | lo);
        n++;
        p += 2;
    }

    if (n == 0U) {
        return UDS27_ERR_INVALID_HEX;
    }
    *len_out = n;
    return UDS27_OK;
}

static int32_t format_hex_frame(const uint8_t *frame,
                                uint32_t frame_len,
                                char *out,
                                uint32_t capacity)
{
    static const char digits[] = "0123456789ABCDEF";
    uint32_t i;
    uint32_t pos = 0U;
    uint32_t needed = frame_len * 3U; /* 2 digits + separator per byte; NUL replaces last separator */

    if (capacity < needed) {
        return UDS27_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0U; i < frame_len; i++) {
        if (i != 0U) {
            out[pos] = ' ';
            pos++;
        }
        out[pos] = digits[(frame[i] >> 4U) & 0x0FU];
        pos++;
        out[pos] = digits[frame[i] & 0x0FU];
        pos++;
    }
    out[pos] = '\0';
    return UDS27_OK;
}

static int32_t level_expected_subfunction(uint32_t level,
                                          uint8_t *request_seed_sub_out,
                                          uint8_t *send_key_sub_out)
{
    if ((level < UDS27_MIN_SECURITY_LEVEL) ||
        (level > UDS27_MAX_SECURITY_LEVEL)) {
        return UDS27_ERR_INVALID_LEVEL;
    }
    if (request_seed_sub_out != NULL) {
        *request_seed_sub_out = (uint8_t)((level * 2U) - 1U);
    }
    if (send_key_sub_out != NULL) {
        *send_key_sub_out = (uint8_t)(level * 2U);
    }
    return UDS27_OK;
}

uint32_t UDS27_CALL uds27_calculate_key(uint32_t seed)
{
    return seed ^ UDS27_KEY_MASK;
}

static int32_t build_seed_request_sub(uint8_t subfunction,
                                      uint8_t *request,
                                      uint32_t request_capacity,
                                      uint32_t *request_len_out)
{
    if (request == NULL) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }
    if (request_capacity < UDS27_SEED_REQUEST_SIZE) {
        return UDS27_ERR_BUFFER_TOO_SMALL;
    }

    request[0] = UDS27_SID_SECURITY_ACCESS;
    request[1] = subfunction;
    if (request_len_out != NULL) {
        *request_len_out = UDS27_SEED_REQUEST_SIZE;
    }
    return UDS27_OK;
}

int32_t UDS27_CALL uds27_build_seed_request(uint8_t *request,
                                            uint32_t request_capacity,
                                            uint32_t *request_len_out)
{
    return uds27_build_seed_request_for_level(UDS27_MIN_SECURITY_LEVEL,
                                              request,
                                              request_capacity,
                                              request_len_out);
}

int32_t UDS27_CALL uds27_build_seed_request_for_level(uint32_t level,
                                                      uint8_t *request,
                                                      uint32_t request_capacity,
                                                      uint32_t *request_len_out)
{
    uint8_t sub = 0U;
    int32_t rc = level_expected_subfunction(level, &sub, NULL);

    if (rc != UDS27_OK) {
        return rc;
    }
    return build_seed_request_sub(sub, request, request_capacity, request_len_out);
}

static int32_t parse_seed_response_sub(uint8_t expected_sub,
                                       const uint8_t *response,
                                       uint32_t response_len,
                                       uint32_t *seed_out)
{
    if ((response == NULL) || (seed_out == NULL)) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }
    if ((response_len >= UDS27_NEGATIVE_RESPONSE_SIZE) &&
        (response[0] == UDS27_SID_NEGATIVE_RESPONSE) &&
        (response[1] == UDS27_SID_SECURITY_ACCESS)) {
        return UDS27_ERR_NEGATIVE_RESPONSE;
    }
    if ((response_len != UDS27_SEED_RESPONSE_SIZE) ||
        (response[0] != UDS27_SID_POSITIVE_RESPONSE) ||
        (response[1] != expected_sub)) {
        return UDS27_ERR_INVALID_RESPONSE;
    }

    *seed_out = read_be32(&response[2]);
    return UDS27_OK;
}

int32_t UDS27_CALL uds27_parse_seed_response(const uint8_t *response,
                                             uint32_t response_len,
                                             uint32_t *seed_out)
{
    return parse_seed_response_sub(UDS27_SUBFUNC_REQUEST_SEED,
                                   response,
                                   response_len,
                                   seed_out);
}

int32_t UDS27_CALL uds27_parse_seed_response_for_level(uint32_t level,
                                                       const uint8_t *response,
                                                       uint32_t response_len,
                                                       uint32_t *seed_out)
{
    uint8_t sub = 0U;
    int32_t rc = level_expected_subfunction(level, &sub, NULL);

    if (rc != UDS27_OK) {
        return rc;
    }
    return parse_seed_response_sub(sub, response, response_len, seed_out);
}

static int32_t build_key_request_sub(uint8_t subfunction,
                                     uint32_t key,
                                     uint8_t *request,
                                     uint32_t request_capacity,
                                     uint32_t *request_len_out)
{
    if (request == NULL) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }
    if (request_capacity < UDS27_KEY_REQUEST_SIZE) {
        return UDS27_ERR_BUFFER_TOO_SMALL;
    }

    request[0] = UDS27_SID_SECURITY_ACCESS;
    request[1] = subfunction;
    write_be32(&request[2], key);
    if (request_len_out != NULL) {
        *request_len_out = UDS27_KEY_REQUEST_SIZE;
    }
    return UDS27_OK;
}

int32_t UDS27_CALL uds27_build_key_request(uint32_t key,
                                           uint8_t *request,
                                           uint32_t request_capacity,
                                           uint32_t *request_len_out)
{
    return uds27_build_key_request_for_level(UDS27_MIN_SECURITY_LEVEL,
                                             key,
                                             request,
                                             request_capacity,
                                             request_len_out);
}

int32_t UDS27_CALL uds27_build_key_request_for_level(uint32_t level,
                                                     uint32_t key,
                                                     uint8_t *request,
                                                     uint32_t request_capacity,
                                                     uint32_t *request_len_out)
{
    uint8_t sub = 0U;
    int32_t rc = level_expected_subfunction(level, NULL, &sub);

    if (rc != UDS27_OK) {
        return rc;
    }
    return build_key_request_sub(sub, key, request, request_capacity, request_len_out);
}

int32_t UDS27_CALL uds27_build_key_request_from_seed(uint32_t seed,
                                                     uint8_t *request,
                                                     uint32_t request_capacity,
                                                     uint32_t *request_len_out)
{
    return uds27_build_key_request_from_seed_for_level(UDS27_MIN_SECURITY_LEVEL,
                                                       seed,
                                                       request,
                                                       request_capacity,
                                                       request_len_out);
}

int32_t UDS27_CALL uds27_build_key_request_from_seed_for_level(uint32_t level,
                                                               uint32_t seed,
                                                               uint8_t *request,
                                                               uint32_t request_capacity,
                                                               uint32_t *request_len_out)
{
    return uds27_build_key_request_for_level(level,
                                             uds27_calculate_key(seed),
                                             request,
                                             request_capacity,
                                             request_len_out);
}

static int32_t parse_key_response_sub(uint8_t expected_sub,
                                      const uint8_t *response,
                                      uint32_t response_len)
{
    if (response == NULL) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }
    if ((response_len >= UDS27_NEGATIVE_RESPONSE_SIZE) &&
        (response[0] == UDS27_SID_NEGATIVE_RESPONSE) &&
        (response[1] == UDS27_SID_SECURITY_ACCESS)) {
        return UDS27_ERR_NEGATIVE_RESPONSE;
    }
    if ((response_len != UDS27_KEY_RESPONSE_SIZE) ||
        (response[0] != UDS27_SID_POSITIVE_RESPONSE) ||
        (response[1] != expected_sub)) {
        return UDS27_ERR_INVALID_RESPONSE;
    }
    return UDS27_OK;
}

int32_t UDS27_CALL uds27_parse_key_response(const uint8_t *response,
                                            uint32_t response_len)
{
    return parse_key_response_sub(UDS27_SUBFUNC_SEND_KEY, response, response_len);
}

int32_t UDS27_CALL uds27_parse_key_response_for_level(uint32_t level,
                                                      const uint8_t *response,
                                                      uint32_t response_len)
{
    uint8_t sub = 0U;
    int32_t rc = level_expected_subfunction(level, NULL, &sub);

    if (rc != UDS27_OK) {
        return rc;
    }
    return parse_key_response_sub(sub, response, response_len);
}

int32_t UDS27_CALL uds27_parse_negative_response(const uint8_t *response,
                                                 uint32_t response_len,
                                                 uint8_t *nrc_out)
{
    if ((response == NULL) || (nrc_out == NULL)) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }
    if ((response_len != UDS27_NEGATIVE_RESPONSE_SIZE) ||
        (response[0] != UDS27_SID_NEGATIVE_RESPONSE) ||
        (response[1] != UDS27_SID_SECURITY_ACCESS)) {
        return UDS27_ERR_INVALID_RESPONSE;
    }

    *nrc_out = response[2];
    return UDS27_OK;
}

int32_t UDS27_CALL uds27_verify_key(uint32_t seed, uint32_t key)
{
    return (key == uds27_calculate_key(seed)) ? UDS27_OK : UDS27_ERR_INVALID_KEY;
}

int32_t UDS27_CALL uds27_parse_seed_response_hex_for_level(uint32_t level,
                                                           const char *response_hex,
                                                           uint32_t *seed_out)
{
    uint8_t frame[16];
    uint32_t frame_len = 0U;
    int32_t rc;
    uint8_t sub = 0U;

    rc = level_expected_subfunction(level, &sub, NULL);
    if (rc != UDS27_OK) {
        return rc;
    }
    if ((response_hex == NULL) || (seed_out == NULL)) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }
    rc = parse_hex_frame(response_hex, frame, (uint32_t)sizeof(frame), &frame_len);
    if (rc != UDS27_OK) {
        return rc;
    }
    return parse_seed_response_sub(sub, frame, frame_len, seed_out);
}

int32_t UDS27_CALL uds27_parse_seed_response_hex(const char *response_hex,
                                                 uint32_t *seed_out)
{
    return uds27_parse_seed_response_hex_for_level(UDS27_MIN_SECURITY_LEVEL,
                                                   response_hex,
                                                   seed_out);
}

int32_t UDS27_CALL uds27_format_key_request_hex_for_level(uint32_t level,
                                                          uint32_t key,
                                                          char *request_hex,
                                                          uint32_t request_hex_capacity)
{
    uint8_t frame[UDS27_KEY_REQUEST_SIZE];
    int32_t rc;

    if (request_hex == NULL) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }
    rc = uds27_build_key_request_for_level(level,
                                           key,
                                           frame,
                                           (uint32_t)sizeof(frame),
                                           NULL);
    if (rc != UDS27_OK) {
        return rc;
    }
    return format_hex_frame(frame,
                            (uint32_t)sizeof(frame),
                            request_hex,
                            request_hex_capacity);
}

int32_t UDS27_CALL uds27_format_key_request_hex(uint32_t key,
                                                char *request_hex,
                                                uint32_t request_hex_capacity)
{
    return uds27_format_key_request_hex_for_level(UDS27_MIN_SECURITY_LEVEL,
                                                  key,
                                                  request_hex,
                                                  request_hex_capacity);
}

int32_t UDS27_CALL uds27_build_key_request_hex_from_seed_hex_for_level(
    uint32_t level,
    const char *seed_response_hex,
    char *key_request_hex,
    uint32_t key_request_hex_capacity,
    uint32_t *seed_out,
    uint32_t *key_out)
{
    uint32_t seed = 0U;
    uint32_t key;
    int32_t rc;

    if ((seed_response_hex == NULL) || (key_request_hex == NULL)) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }

    rc = uds27_parse_seed_response_hex_for_level(level, seed_response_hex, &seed);
    if (rc != UDS27_OK) {
        return rc;
    }
    key = uds27_calculate_key(seed);
    rc = uds27_format_key_request_hex_for_level(level,
                                                key,
                                                key_request_hex,
                                                key_request_hex_capacity);
    if (rc != UDS27_OK) {
        return rc;
    }

    if (seed_out != NULL) {
        *seed_out = seed;
    }
    if (key_out != NULL) {
        *key_out = key;
    }
    return UDS27_OK;
}

int32_t UDS27_CALL uds27_build_key_request_hex_from_seed_hex(
    const char *seed_response_hex,
    char *key_request_hex,
    uint32_t key_request_hex_capacity,
    uint32_t *seed_out,
    uint32_t *key_out)
{
    return uds27_build_key_request_hex_from_seed_hex_for_level(
        UDS27_MIN_SECURITY_LEVEL,
        seed_response_hex,
        key_request_hex,
        key_request_hex_capacity,
        seed_out,
        key_out);
}

int32_t UDS27_CALL uds27_parse_key_response_hex_for_level(uint32_t level,
                                                          const char *response_hex)
{
    uint8_t frame[16];
    uint32_t frame_len = 0U;
    int32_t rc;
    uint8_t sub = 0U;

    rc = level_expected_subfunction(level, NULL, &sub);
    if (rc != UDS27_OK) {
        return rc;
    }
    if (response_hex == NULL) {
        return UDS27_ERR_INVALID_ARGUMENT;
    }
    rc = parse_hex_frame(response_hex, frame, (uint32_t)sizeof(frame), &frame_len);
    if (rc != UDS27_OK) {
        return rc;
    }
    return parse_key_response_sub(sub, frame, frame_len);
}

int32_t UDS27_CALL uds27_parse_key_response_hex(const char *response_hex)
{
    return uds27_parse_key_response_hex_for_level(UDS27_MIN_SECURITY_LEVEL,
                                                  response_hex);
}

/* ------------------------------------------------------------------------- */
/* Standard automotive Seed & Key DLL interface                              */
/* ------------------------------------------------------------------------- */

static VKeyGenResultEx generate_key_ex_impl(const unsigned char *ipSeedArray,
                                            unsigned int iSeedArraySize,
                                            unsigned int iSecurityLevel,
                                            const char *ipVariant,
                                            const char *ipOptions,
                                            unsigned char *iopKeyArray,
                                            unsigned int iMaxKeyArraySize,
                                            unsigned int *oActualKeyArraySize)
{
    uint32_t seed;
    uint32_t key;

    (void)ipVariant;
    (void)ipOptions;

    if ((ipSeedArray == NULL) || (iopKeyArray == NULL) ||
        (oActualKeyArraySize == NULL)) {
        return KGRE_UnspecifiedError;
    }
    if ((iSecurityLevel < (unsigned int)UDS27_MIN_SECURITY_LEVEL) ||
        (iSecurityLevel > (unsigned int)UDS27_MAX_SECURITY_SUBFUNCTION)) {
        return KGRE_SecurityLevelInvalid;
    }
    if (iSeedArraySize == UDS27_PROGRAMMING_SIZE) {
        if (iMaxKeyArraySize < UDS27_PROGRAMMING_SIZE) {
            return KGRE_BufferToSmall;
        }
        uds27_programming_key(ipSeedArray, iopKeyArray);
        *oActualKeyArraySize = UDS27_PROGRAMMING_SIZE;
        return KGRE_Ok;
    }
    if (iSeedArraySize != UDS27_SEED_SIZE) {
        return KGRE_UnspecifiedError;
    }
    if (iMaxKeyArraySize < UDS27_KEY_SIZE) {
        return KGRE_BufferToSmall;
    }

    seed = read_be32(ipSeedArray);
    key = uds27_calculate_key(seed);
    write_be32(iopKeyArray, key);
    *oActualKeyArraySize = UDS27_KEY_SIZE;
    return KGRE_Ok;
}

UDS27_API VKeyGenResultEx UDS27_CALL GenerateKeyEx(
    const unsigned char *ipSeedArray,
    unsigned int iSeedArraySize,
    const unsigned int iSecurityLevel,
    const char *ipVariant,
    unsigned char *iopKeyArray,
    unsigned int iMaxKeyArraySize,
    unsigned int *oActualKeyArraySize)
{
    return generate_key_ex_impl(ipSeedArray,
                                iSeedArraySize,
                                iSecurityLevel,
                                ipVariant,
                                NULL,
                                iopKeyArray,
                                iMaxKeyArraySize,
                                oActualKeyArraySize);
}

UDS27_API VKeyGenResultExOpt UDS27_CALL GenerateKeyExOpt(
    const unsigned char *ipSeedArray,
    unsigned int iSeedArraySize,
    const unsigned int iSecurityLevel,
    const char *ipVariant,
    const char *ipOptions,
    unsigned char *iopKeyArray,
    unsigned int iMaxKeyArraySize,
    unsigned int *oActualKeyArraySize)
{
    return (VKeyGenResultExOpt)generate_key_ex_impl(ipSeedArray,
                                                    iSeedArraySize,
                                                    iSecurityLevel,
                                                    ipVariant,
                                                    ipOptions,
                                                    iopKeyArray,
                                                    iMaxKeyArraySize,
                                                    oActualKeyArraySize);
}
