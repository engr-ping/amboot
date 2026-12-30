#include "uds27_security.h"

#include <stdio.h>
#include <string.h>

static unsigned int g_failures = 0U;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void test_key_algorithm(void)
{
    CHECK(uds27_calculate_key(UDS27_DEFAULT_SEED) == 0xB7910C22UL);
    CHECK(uds27_calculate_key(0x00000000UL) == UDS27_KEY_MASK);
    CHECK(uds27_calculate_key(0xFFFFFFFFUL) == (0xFFFFFFFFUL ^ UDS27_KEY_MASK));
    CHECK(uds27_verify_key(UDS27_DEFAULT_SEED, 0xB7910C22UL) == UDS27_OK);
    CHECK(uds27_verify_key(UDS27_DEFAULT_SEED, 0x00000000UL) == UDS27_ERR_INVALID_KEY);
}

static void test_raw_frames(void)
{
    uint8_t seed_req[UDS27_SEED_REQUEST_SIZE];
    uint32_t len = 0U;
    uint8_t seed_resp[UDS27_SEED_RESPONSE_SIZE] = { 0x67U, 0x01U, 0x12U, 0x34U, 0x56U, 0x78U };
    uint8_t key_req[UDS27_KEY_REQUEST_SIZE];
    uint8_t key_resp[UDS27_KEY_RESPONSE_SIZE] = { 0x67U, 0x02U };
    uint8_t neg_resp[UDS27_NEGATIVE_RESPONSE_SIZE] = { 0x7FU, 0x27U, 0x35U };
    uint32_t seed = 0U;
    uint8_t nrc = 0U;

    CHECK(uds27_build_seed_request(seed_req, sizeof(seed_req), &len) == UDS27_OK);
    CHECK(len == 2U);
    CHECK((seed_req[0] == 0x27U) && (seed_req[1] == 0x01U));
    CHECK(uds27_build_seed_request(seed_req, 1U, &len) == UDS27_ERR_BUFFER_TOO_SMALL);
    CHECK(uds27_build_seed_request(NULL, 2U, &len) == UDS27_ERR_INVALID_ARGUMENT);

    CHECK(uds27_parse_seed_response(seed_resp, sizeof(seed_resp), &seed) == UDS27_OK);
    CHECK(seed == UDS27_DEFAULT_SEED);

    len = 0U;
    CHECK(uds27_build_key_request_from_seed(seed, key_req, sizeof(key_req), &len) == UDS27_OK);
    CHECK(len == 6U);
    CHECK(key_req[0] == 0x27U);
    CHECK(key_req[1] == 0x02U);
    CHECK(key_req[2] == 0xB7U);
    CHECK(key_req[3] == 0x91U);
    CHECK(key_req[4] == 0x0CU);
    CHECK(key_req[5] == 0x22U);

    CHECK(uds27_parse_key_response(key_resp, sizeof(key_resp)) == UDS27_OK);
    CHECK(uds27_parse_key_response(neg_resp, sizeof(neg_resp)) == UDS27_ERR_NEGATIVE_RESPONSE);
    CHECK(uds27_parse_seed_response(neg_resp, sizeof(neg_resp), &seed) == UDS27_ERR_NEGATIVE_RESPONSE);

    CHECK(uds27_parse_negative_response(neg_resp, sizeof(neg_resp), &nrc) == UDS27_OK);
    CHECK(nrc == 0x35U);

    key_resp[1] = 0x01U;
    CHECK(uds27_parse_key_response(key_resp, sizeof(key_resp)) == UDS27_ERR_INVALID_RESPONSE);
    key_resp[1] = 0x02U;
    CHECK(uds27_parse_key_response(key_resp, 1U) == UDS27_ERR_INVALID_RESPONSE);
    CHECK(uds27_parse_key_response(NULL, 2U) == UDS27_ERR_INVALID_ARGUMENT);
}

static void test_hex_helpers(void)
{
    char key_req_hex[UDS27_KEY_REQUEST_HEX_SIZE];
    uint32_t seed = 0U;
    uint32_t key = 0U;

    CHECK(uds27_parse_seed_response_hex("67 01 12 34 56 78", &seed) == UDS27_OK);
    CHECK(seed == 0x12345678UL);

    CHECK(uds27_parse_seed_response_hex("670112345678", &seed) == UDS27_OK);
    CHECK(seed == 0x12345678UL);

    CHECK(uds27_parse_seed_response_hex("0x67, 0x01, 0x12, 0x34, 0x56, 0x78", &seed) == UDS27_OK);
    CHECK(seed == 0x12345678UL);

    CHECK(uds27_parse_seed_response_hex("67 01 12 34 56 7", &seed) == UDS27_ERR_INVALID_HEX);
    CHECK(uds27_parse_seed_response_hex("67 01 12 34 56 78", NULL) == UDS27_ERR_INVALID_ARGUMENT);
    CHECK(uds27_parse_seed_response_hex("7F 27 35", &seed) == UDS27_ERR_NEGATIVE_RESPONSE);
    CHECK(uds27_parse_seed_response_hex("67 02 12 34 56 78", &seed) == UDS27_ERR_INVALID_RESPONSE);

    memset(key_req_hex, 0, sizeof(key_req_hex));
    CHECK(uds27_build_key_request_hex_from_seed_hex("67 01 12 34 56 78",
                                                    key_req_hex,
                                                    sizeof(key_req_hex),
                                                    &seed,
                                                    &key) == UDS27_OK);
    CHECK(seed == 0x12345678UL);
    CHECK(key == 0xB7910C22UL);
    CHECK(strcmp(key_req_hex, "27 02 B7 91 0C 22") == 0);

    CHECK(uds27_format_key_request_hex(0xB7910C22UL, key_req_hex, 17U) == UDS27_ERR_BUFFER_TOO_SMALL);
    CHECK(uds27_parse_key_response_hex("67 02") == UDS27_OK);
    CHECK(uds27_parse_key_response_hex("7F 27 35") == UDS27_ERR_NEGATIVE_RESPONSE);
    CHECK(uds27_parse_key_response_hex("67 01") == UDS27_ERR_INVALID_RESPONSE);
}

static void test_standard_interface(void)
{
    unsigned char seed[4] = { 0x12U, 0x34U, 0x56U, 0x78U };
    unsigned char key[4] = { 0U, 0U, 0U, 0U };
    unsigned int key_len = 0U;
    VKeyGenResultEx rc;
    VKeyGenResultExOpt rc_opt;

    rc = GenerateKeyEx(seed, 4U, 1U, "ECU", key, 4U, &key_len);
    CHECK(rc == KGRE_Ok);
    CHECK(key_len == 4U);
    CHECK((key[0] == 0xB7U) && (key[1] == 0x91U) && (key[2] == 0x0CU) && (key[3] == 0x22U));

    memset(key, 0, sizeof(key));
    key_len = 0U;
    rc_opt = GenerateKeyExOpt(seed, 4U, 1U, "", "", key, 4U, &key_len);
    CHECK(rc_opt == KGREO_Ok);
    CHECK(key_len == 4U);
    CHECK((key[0] == 0xB7U) && (key[1] == 0x91U) && (key[2] == 0x0CU) && (key[3] == 0x22U));

    /* Logical levels 1..4 and UDS requestSeed/sendKey subfunctions 1..8
     * are accepted (subfunction 1/3/5/7 for levels 1..4). */
    for (unsigned int level = 1U; level <= 8U; level++) {
        memset(key, 0, sizeof(key));
        key_len = 0U;
        CHECK(GenerateKeyEx(seed, 4U, level, NULL, key, 4U, &key_len) == KGRE_Ok);
        CHECK(key_len == 4U);
        CHECK((key[0] == 0xB7U) && (key[1] == 0x91U) &&
              (key[2] == 0x0CU) && (key[3] == 0x22U));
    }

    for (unsigned int level = 1U; level <= 4U; level++) {
        memset(key, 0, sizeof(key));
        key_len = 0U;
        CHECK(GenerateKeyEx(seed, 4U, level, NULL, key, 4U, &key_len) == KGRE_Ok);
        CHECK(key_len == 4U);
        CHECK((key[0] == 0xB7U) && (key[1] == 0x91U) &&
              (key[2] == 0x0CU) && (key[3] == 0x22U));

        memset(key, 0, sizeof(key));
        key_len = 0U;
        CHECK(GenerateKeyExOpt(seed, 4U, level, NULL, "", key, 4U, &key_len) == KGREO_Ok);
        CHECK(key_len == 4U);
        CHECK((key[0] == 0xB7U) && (key[1] == 0x91U) &&
              (key[2] == 0x0CU) && (key[3] == 0x22U));
    }

    CHECK(GenerateKeyEx(seed, 4U, 0U, NULL, key, 4U, &key_len) == KGRE_SecurityLevelInvalid);
    CHECK(GenerateKeyEx(seed, 4U, 9U, NULL, key, 4U, &key_len) == KGRE_SecurityLevelInvalid);
    CHECK(GenerateKeyEx(seed, 4U, 1U, NULL, key, 3U, &key_len) == KGRE_BufferToSmall);
    CHECK(GenerateKeyEx(seed, 3U, 1U, NULL, key, 4U, &key_len) == KGRE_UnspecifiedError);
    {
        unsigned char seed16[16] = { 0x12U, 0x34U, 0x56U, 0x78U };
        unsigned char key16[16];
        CHECK(GenerateKeyEx(seed16, 16U, 7U, NULL, key16, 15U, &key_len) == KGRE_BufferToSmall);
        CHECK(GenerateKeyEx(seed16, 16U, 7U, NULL, key16, 16U, &key_len) == KGRE_Ok);
        CHECK(key_len == 16U && key16[0] == 0xB7U && key16[3] == 0x22U && key16[15] == 0x5AU);
    }
    CHECK(GenerateKeyEx(NULL, 4U, 1U, NULL, key, 4U, &key_len) == KGRE_UnspecifiedError);
    CHECK(GenerateKeyExOpt(seed, 4U, 0U, NULL, "", key, 4U, &key_len) == KGREO_SecurityLevelInvalid);
    CHECK(GenerateKeyExOpt(seed, 4U, 9U, NULL, "", key, 4U, &key_len) == KGREO_SecurityLevelInvalid);
    CHECK(GenerateKeyExOpt(seed, 4U, 1U, NULL, NULL, key, 2U, &key_len) == KGREO_BufferToSmall);

    seed[0] = 0x00U;
    seed[1] = 0x00U;
    seed[2] = 0x00U;
    seed[3] = 0x00U;
    CHECK(GenerateKeyEx(seed, 4U, 1U, NULL, key, 4U, &key_len) == KGRE_Ok);
    CHECK((key[0] == 0xA5U) && (key[1] == 0xA5U) && (key[2] == 0x5AU) && (key[3] == 0x5AU));
}

static void test_security_levels(void)
{
    uint32_t level;

    for (level = 1U; level <= 4U; level++) {
        uint8_t seed_req[UDS27_SEED_REQUEST_SIZE];
        uint8_t seed_resp[UDS27_SEED_RESPONSE_SIZE];
        uint8_t key_req[UDS27_KEY_REQUEST_SIZE];
        uint8_t key_resp[UDS27_KEY_RESPONSE_SIZE];
        uint8_t seed_sub = (uint8_t)((level * 2U) - 1U);
        uint8_t key_sub = (uint8_t)(level * 2U);
        uint32_t seed = 0U;
        uint32_t len = 0U;
        char seed_resp_hex[UDS27_SEED_RESPONSE_HEX_SIZE];
        char key_req_hex[UDS27_KEY_REQUEST_HEX_SIZE];
        char expected_key_hex[UDS27_KEY_REQUEST_HEX_SIZE];

        seed_resp[0] = 0x67U;
        seed_resp[1] = seed_sub;
        seed_resp[2] = 0x12U;
        seed_resp[3] = 0x34U;
        seed_resp[4] = 0x56U;
        seed_resp[5] = 0x78U;
        key_resp[0] = 0x67U;
        key_resp[1] = key_sub;

        CHECK(uds27_build_seed_request_for_level(level, seed_req, sizeof(seed_req), &len) == UDS27_OK);
        CHECK((len == 2U) && (seed_req[0] == 0x27U) && (seed_req[1] == seed_sub));
        CHECK(uds27_parse_seed_response_for_level(level, seed_resp, sizeof(seed_resp), &seed) == UDS27_OK);
        CHECK(seed == 0x12345678UL);
        CHECK(uds27_build_key_request_from_seed_for_level(level, seed, key_req, sizeof(key_req), &len) == UDS27_OK);
        CHECK((len == 6U) && (key_req[0] == 0x27U) && (key_req[1] == key_sub) &&
              (key_req[2] == 0xB7U) && (key_req[3] == 0x91U) &&
              (key_req[4] == 0x0CU) && (key_req[5] == 0x22U));
        CHECK(uds27_parse_key_response_for_level(level, key_resp, sizeof(key_resp)) == UDS27_OK);

        snprintf(seed_resp_hex, sizeof(seed_resp_hex),
                 "67 %02X 12 34 56 78", (unsigned int)seed_sub);
        snprintf(expected_key_hex, sizeof(expected_key_hex),
                 "27 %02X B7 91 0C 22", (unsigned int)key_sub);
        memset(key_req_hex, 0, sizeof(key_req_hex));
        CHECK(uds27_build_key_request_hex_from_seed_hex_for_level(
                  level, seed_resp_hex, key_req_hex, sizeof(key_req_hex),
                  &seed, NULL) == UDS27_OK);
        CHECK(seed == 0x12345678UL);
        CHECK(strcmp(key_req_hex, expected_key_hex) == 0);
        CHECK(uds27_parse_key_response_hex_for_level(level, "67 04") ==
              ((level == 2U) ? UDS27_OK : UDS27_ERR_INVALID_RESPONSE));
    }

    CHECK(uds27_build_seed_request_for_level(0U, NULL, 0U, NULL) == UDS27_ERR_INVALID_LEVEL);
    CHECK(uds27_build_seed_request_for_level(5U, NULL, 0U, NULL) == UDS27_ERR_INVALID_LEVEL);
    CHECK(uds27_parse_seed_response_for_level(5U, NULL, 0U, NULL) == UDS27_ERR_INVALID_LEVEL);
    CHECK(uds27_build_key_request_for_level(0U, 0U, NULL, 0U, NULL) == UDS27_ERR_INVALID_LEVEL);
    CHECK(uds27_parse_key_response_for_level(5U, NULL, 0U) == UDS27_ERR_INVALID_LEVEL);
    CHECK(uds27_parse_key_response_hex_for_level(5U, "67 02") == UDS27_ERR_INVALID_LEVEL);

    CHECK(uds27_build_key_request_hex_from_seed_hex_for_level(
              2U, "67 03 12 34 56 78", NULL, 18U, NULL, NULL) == UDS27_ERR_INVALID_ARGUMENT);
}

int main(void)
{
    test_key_algorithm();
    test_raw_frames();
    test_hex_helpers();
    test_standard_interface();
    test_security_levels();

    if (g_failures != 0U) {
        printf("%u test(s) FAILED\n", g_failures);
        return 1;
    }
    printf("all uds27_security tests passed\n");
    return 0;
}
