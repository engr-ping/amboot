/*
 * uds27_security - UDS 0x27 SecurityAccess helper DLL for the upper computer.
 *
 * The seed/key algorithm mirrors the bootloader implementation in
 * boot/protocol/uds_server.c and boot/include/aboot/aboot_config.h:
 *   seed response : 67 01 <4-byte seed, big-endian>
 *   key algorithm : key = seed ^ 0xA5A55A5A
 *   key request   : 27 02 <4-byte key, big-endian>
 *   key response  : 67 02
 *   negative      : 7F 27 <NRC>
 *
 * Inputs to the raw frame APIs are UDS message payloads (starting at 0x67 or
 * 0x7F), without ISO-TP PCI bytes.
 */
#ifndef UDS27_SECURITY_H
#define UDS27_SECURITY_H

#include <stdint.h>

#if defined(_WIN32)
#  if defined(UDS27_SECURITY_EXPORTS)
#    define UDS27_API __declspec(dllexport)
#  elif defined(UDS27_SECURITY_STATIC)
#    define UDS27_API
#  else
#    define UDS27_API __declspec(dllimport)
#  endif
#  define UDS27_CALL __cdecl
#else
#  define UDS27_API
#  define UDS27_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define UDS27_SID_SECURITY_ACCESS       0x27u
#define UDS27_SID_POSITIVE_RESPONSE     0x67u
#define UDS27_SID_NEGATIVE_RESPONSE     0x7Fu

#define UDS27_SUBFUNC_REQUEST_SEED      0x01u
#define UDS27_SUBFUNC_SEND_KEY          0x02u

/* UDS 0x27 security levels 1..4:
 *   level 1 : requestSeed 0x01 / sendKey 0x02
 *   level 2 : requestSeed 0x03 / sendKey 0x04
 *   level 3 : requestSeed 0x05 / sendKey 0x06
 *   level 4 : requestSeed 0x07 / sendKey 0x08 */
#define UDS27_MIN_SECURITY_LEVEL        1u
#define UDS27_MAX_SECURITY_LEVEL        4u
#define UDS27_MAX_SECURITY_SUBFUNCTION  8u

#define UDS27_SEED_SIZE                 4u
#define UDS27_KEY_SIZE                  4u
#define UDS27_SEED_REQUEST_SIZE         2u
#define UDS27_SEED_RESPONSE_SIZE        6u
#define UDS27_KEY_REQUEST_SIZE          6u
#define UDS27_KEY_RESPONSE_SIZE         2u
#define UDS27_NEGATIVE_RESPONSE_SIZE    3u

/* Text form sizes, including the terminating NUL. */
#define UDS27_SEED_RESPONSE_HEX_SIZE    18u
#define UDS27_KEY_REQUEST_HEX_SIZE      18u
#define UDS27_KEY_RESPONSE_HEX_SIZE     6u

/* Placeholder constants from boot/include/aboot/aboot_config.h.
 * Keep these in sync with ABOOT_SECURITY_SEED / ABOOT_SECURITY_KEY_MASK. */
#define UDS27_DEFAULT_SEED              0x12345678u
#define UDS27_KEY_MASK                  0xA5A55A5Au

/* Return codes (int32_t, 0 = success). */
#define UDS27_OK                        0
#define UDS27_ERR_INVALID_ARGUMENT     -1
#define UDS27_ERR_BUFFER_TOO_SMALL     -2
#define UDS27_ERR_INVALID_RESPONSE     -3
#define UDS27_ERR_NEGATIVE_RESPONSE    -4
#define UDS27_ERR_INVALID_HEX          -5
#define UDS27_ERR_INVALID_KEY          -6
#define UDS27_ERR_INVALID_LEVEL        -7

/* ------------------------------------------------------------------------- */
/* Standard automotive Seed & Key DLL interface (Vector AN-IDG-1-017)         */
/* ------------------------------------------------------------------------- */
/* Supported by CANoe/CANalyzer, CANape, vFlash, Indigo, CANoe.DiVa, etc.
 * Security levels 1..4 are supported. iSecurityLevel may be either the logical
 * level (1..4) or the UDS 0x27 subfunction value (0x01..0x08, where odd values
 * are RequestSeed and even values are SendKey). All levels use the same
 * seed/key algorithm as the bootloader. */
typedef enum VKeyGenResultEx {
    KGRE_Ok = 0,
    KGRE_BufferToSmall = 1,
    KGRE_SecurityLevelInvalid = 2,
    KGRE_VariantInvalid = 3,
    KGRE_UnspecifiedError = 4
} VKeyGenResultEx;

typedef enum VKeyGenResultExOpt {
    KGREO_Ok = 0,
    KGREO_BufferToSmall = 1,
    KGREO_SecurityLevelInvalid = 2,
    KGREO_VariantInvalid = 3,
    KGREO_UnspecifiedError = 4
} VKeyGenResultExOpt;

/* Compute the key for a seed: key = seed ^ UDS27_KEY_MASK. */
UDS27_API uint32_t UDS27_CALL uds27_calculate_key(uint32_t seed);

/* Build the RequestSeed request: 27 01.
 * request_len_out may be NULL. */
UDS27_API int32_t UDS27_CALL uds27_build_seed_request(
    uint8_t *request,
    uint32_t request_capacity,
    uint32_t *request_len_out);

/* Parse a RequestSeed positive response (67 01 <seed BE>) and return the seed.
 * A negative response for 0x27 returns UDS27_ERR_NEGATIVE_RESPONSE. */
UDS27_API int32_t UDS27_CALL uds27_parse_seed_response(
    const uint8_t *response,
    uint32_t response_len,
    uint32_t *seed_out);

/* Build the SendKey request (27 02 <key BE>) for an explicit key.
 * request_len_out may be NULL. */
UDS27_API int32_t UDS27_CALL uds27_build_key_request(
    uint32_t key,
    uint8_t *request,
    uint32_t request_capacity,
    uint32_t *request_len_out);

/* Compute the key from seed and build the SendKey request (27 02 <key BE>).
 * request_len_out may be NULL. */
UDS27_API int32_t UDS27_CALL uds27_build_key_request_from_seed(
    uint32_t seed,
    uint8_t *request,
    uint32_t request_capacity,
    uint32_t *request_len_out);

/* Validate a SendKey positive response (67 02). */
UDS27_API int32_t UDS27_CALL uds27_parse_key_response(
    const uint8_t *response,
    uint32_t response_len);

/* Parse a negative response (7F 27 <NRC>). Returns UDS27_OK and writes the NRC
 * when the frame is a valid 0x27 negative response. */
UDS27_API int32_t UDS27_CALL uds27_parse_negative_response(
    const uint8_t *response,
    uint32_t response_len,
    uint8_t *nrc_out);

/* Check key == uds27_calculate_key(seed).
 * Returns UDS27_OK when equal, UDS27_ERR_INVALID_KEY otherwise. */
UDS27_API int32_t UDS27_CALL uds27_verify_key(
    uint32_t seed,
    uint32_t key);

/* ---- Security level 1..4 aware frame helpers ---- */
/* Level 1..4 maps to RequestSeed subfunction 0x01/0x03/0x05/0x07 and
 * SendKey subfunction 0x02/0x04/0x06/0x08. Invalid levels return
 * UDS27_ERR_INVALID_LEVEL. */
UDS27_API int32_t UDS27_CALL uds27_build_seed_request_for_level(
    uint32_t level,
    uint8_t *request,
    uint32_t request_capacity,
    uint32_t *request_len_out);

UDS27_API int32_t UDS27_CALL uds27_parse_seed_response_for_level(
    uint32_t level,
    const uint8_t *response,
    uint32_t response_len,
    uint32_t *seed_out);

UDS27_API int32_t UDS27_CALL uds27_build_key_request_for_level(
    uint32_t level,
    uint32_t key,
    uint8_t *request,
    uint32_t request_capacity,
    uint32_t *request_len_out);

UDS27_API int32_t UDS27_CALL uds27_build_key_request_from_seed_for_level(
    uint32_t level,
    uint32_t seed,
    uint8_t *request,
    uint32_t request_capacity,
    uint32_t *request_len_out);

UDS27_API int32_t UDS27_CALL uds27_parse_key_response_for_level(
    uint32_t level,
    const uint8_t *response,
    uint32_t response_len);

/* ---- Text/hex helpers for upper-computer tools ---- */

/* Parse seed response text, e.g. "67 01 12 34 56 78",
 * "670112345678" or "0x67,0x01,0x12,0x34,0x56,0x78". */
UDS27_API int32_t UDS27_CALL uds27_parse_seed_response_hex(
    const char *response_hex,
    uint32_t *seed_out);

/* Format a SendKey request as uppercase spaced hex, e.g.
 * "27 02 B7 91 0C 22". Capacity must be >= UDS27_KEY_REQUEST_HEX_SIZE. */
UDS27_API int32_t UDS27_CALL uds27_format_key_request_hex(
    uint32_t key,
    char *request_hex,
    uint32_t request_hex_capacity);

/* High-level helper: parse a seed response hex string, compute the key and
 * produce the SendKey request hex string.
 * seed_out and key_out may be NULL. */
UDS27_API int32_t UDS27_CALL uds27_build_key_request_hex_from_seed_hex(
    const char *seed_response_hex,
    char *key_request_hex,
    uint32_t key_request_hex_capacity,
    uint32_t *seed_out,
    uint32_t *key_out);

/* Validate a SendKey positive response supplied as hex text ("67 02"). */
UDS27_API int32_t UDS27_CALL uds27_parse_key_response_hex(
    const char *response_hex);

/* Level-aware hex helpers (level 1..4). */
UDS27_API int32_t UDS27_CALL uds27_parse_seed_response_hex_for_level(
    uint32_t level,
    const char *response_hex,
    uint32_t *seed_out);

UDS27_API int32_t UDS27_CALL uds27_format_key_request_hex_for_level(
    uint32_t level,
    uint32_t key,
    char *request_hex,
    uint32_t request_hex_capacity);

UDS27_API int32_t UDS27_CALL uds27_build_key_request_hex_from_seed_hex_for_level(
    uint32_t level,
    const char *seed_response_hex,
    char *key_request_hex,
    uint32_t key_request_hex_capacity,
    uint32_t *seed_out,
    uint32_t *key_out);

UDS27_API int32_t UDS27_CALL uds27_parse_key_response_hex_for_level(
    uint32_t level,
    const char *response_hex);

/* ---- Standard Vector Seed & Key DLL exports ---- */
/* GenerateKeyEx: computes the key from the raw 4-byte seed returned by the
 * ECU (big-endian in the UDS message) into iopKeyArray (4 bytes). */
#ifdef __cplusplus
UDS27_API VKeyGenResultEx UDS27_CALL GenerateKeyEx(
    const unsigned char *ipSeedArray,
    unsigned int iSeedArraySize,
    const unsigned int iSecurityLevel,
    const char *ipVariant,
    unsigned char *iopKeyArray,
    unsigned int iMaxKeyArraySize,
    unsigned int &oActualKeyArraySize);

/* GenerateKeyExOpt: same as GenerateKeyEx; ipOptions is accepted for
 * compatibility and is ignored by the placeholder XOR algorithm. */
UDS27_API VKeyGenResultExOpt UDS27_CALL GenerateKeyExOpt(
    const unsigned char *ipSeedArray,
    unsigned int iSeedArraySize,
    const unsigned int iSecurityLevel,
    const char *ipVariant,
    const char *ipOptions,
    unsigned char *iopKeyArray,
    unsigned int iMaxKeyArraySize,
    unsigned int &oActualKeyArraySize);
#else
UDS27_API VKeyGenResultEx UDS27_CALL GenerateKeyEx(
    const unsigned char *ipSeedArray,
    unsigned int iSeedArraySize,
    const unsigned int iSecurityLevel,
    const char *ipVariant,
    unsigned char *iopKeyArray,
    unsigned int iMaxKeyArraySize,
    unsigned int *oActualKeyArraySize);

UDS27_API VKeyGenResultExOpt UDS27_CALL GenerateKeyExOpt(
    const unsigned char *ipSeedArray,
    unsigned int iSeedArraySize,
    const unsigned int iSecurityLevel,
    const char *ipVariant,
    const char *ipOptions,
    unsigned char *iopKeyArray,
    unsigned int iMaxKeyArraySize,
    unsigned int *oActualKeyArraySize);
#endif

#ifdef __cplusplus
}
#endif

#endif /* UDS27_SECURITY_H */
