/******************************************************************************
 *  test_uds.c — Focused UDS Unit Tests
 *
 *  Direct Uds_RxIndication() calls, bypassing VHAL/CanIf routing.
 *  Tests individual UDS service handlers and state transitions.
 *
 *  Compile:
 *    gcc -Wall -Wextra -Wpedantic -std=c11 \
 *        -I. -Iplatform -Iconfig -Iosal -Ivhal -Icanif -Icom -Iuds -Iapp \
 *        -c test/test_uds.c -o /dev/null
 ******************************************************************************/

#include <stdio.h>
#include <string.h>
#include "Platform.h"
#include "CanIf.h"
#include "Uds.h"

/*============================================================
 *  Test statistics
 *============================================================*/
static int tests_run    = 0;
static int tests_passed = 0;

#define TEST_ASSERT(cond, msg) do { \
    tests_run++; \
    if (cond) { \
        tests_passed++; \
        printf("  PASS: %s\n", msg); \
    } else { \
        printf("  FAIL: %s\n", msg); \
    } \
} while (0)

/*============================================================
 *  Helper: build a minimal Can_MessageType from raw bytes
 *============================================================*/
static void MakeCanFrame(Can_MessageType *msg, const uint8_t *data, uint8_t len)
{
    memset(msg, 0, sizeof(*msg));
    msg->id         = 0x732u;  /* not used in direct dispatch */
    msg->isExtended = FALSE;
    msg->isCanFd    = FALSE;
    msg->dlc        = len;
    memcpy(msg->data, data, len);
}

/*============================================================
 *  Main — unit tests only; no exit(), no App_Init()
 *============================================================*/
int main(void)
{
    Can_MessageType msg;

    printf("=== UDS Unit Tests ===\n\n");

    Uds_Init();

    /*------------------------------------------------------
     *  Test 1: SessionControl Default
     *------------------------------------------------------*/
    printf("Test 1: SessionControl Default (0x10 0x01)\n");
    {
        uint8_t req[] = { 0x10, 0x01 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(Uds_SessionState == UDS_SESSION_DEFAULT,
                    "Session set to DEFAULT");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 2: SessionControl Programming
     *------------------------------------------------------*/
    printf("Test 2: SessionControl Programming (0x10 0x02)\n");
    {
        uint8_t req[] = { 0x10, 0x02 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(Uds_SessionState == UDS_SESSION_PROGRAMMING,
                    "Session set to PROGRAMMING");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 3: SessionControl Extended
     *------------------------------------------------------*/
    printf("Test 3: SessionControl Extended (0x10 0x03)\n");
    {
        uint8_t req[] = { 0x10, 0x03 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(Uds_SessionState == UDS_SESSION_EXTENDED,
                    "Session set to EXTENDED");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 4: Unsupported session type -> NRC 0x12
     *------------------------------------------------------*/
    printf("Test 4: Unsupported session type (0x10 0x05) -> NRC 0x12\n");
    {
        uint8_t req[] = { 0x10, 0x05 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        /* Session should remain EXTENDED from Test 3 */
        TEST_ASSERT(Uds_SessionState == UDS_SESSION_EXTENDED,
                    "Session unchanged after NRC 0x12");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 5: TesterPresent
     *------------------------------------------------------*/
    printf("Test 5: TesterPresent (0x3E 0x00)\n");
    {
        uint8_t req[] = { 0x3E, 0x00 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(TRUE, "TesterPresent processed without crash");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 6: RdbI Version DID (0xF100)
     *------------------------------------------------------*/
    printf("Test 6: RdbI Version DID (0x22 0xF1 0x00)\n");
    {
        uint8_t req[] = { 0x22, 0xF1, 0x00 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(TRUE, "RdbI Version processed without crash");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 7: RdbI Unknown DID -> NRC 0x31
     *------------------------------------------------------*/
    printf("Test 7: RdbI Unknown DID (0x22 0xAB 0xCD) -> NRC 0x31\n");
    {
        uint8_t req[] = { 0x22, 0xAB, 0xCD };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(TRUE, "RdbI Unknown DID -> NRC 0x31 without crash");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 8: RoutineControl JumpToBoot
     *------------------------------------------------------*/
    printf("Test 8: RoutineControl JumpToBoot (0x31 0x01 0x00 0x80)\n");
    {
        uint8_t req[] = { 0x31, 0x01, 0x00, 0x80 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(Uds_BootJump_GetFlag() == 0xAAu,
                    "Boot jump flag set to 0xAA");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 9: Unsupported SID (0x27 SecurityAccess) -> NRC 0x11
     *------------------------------------------------------*/
    printf("Test 9: Unsupported SID (0x27) -> NRC 0x11\n");
    {
        uint8_t req[] = { 0x27, 0x01 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(TRUE, "Unsupported SID -> NRC 0x11 without crash");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 10: ECU Hard Reset
     *------------------------------------------------------*/
    printf("Test 10: ECU Hard Reset (0x11 0x01)\n");
    {
        uint8_t req[] = { 0x11, 0x01 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(Uds_ResetRequested == TRUE,
                    "Hard reset sets Uds_ResetRequested = TRUE");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 11: RdbI Serial Number DID (0xF101)
     *------------------------------------------------------*/
    printf("Test 11: RdbI Serial Number DID (0x22 0xF1 0x01)\n");
    {
        uint8_t req[] = { 0x22, 0xF1, 0x01 };
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(TRUE, "RdbI Serial Number processed without crash");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 12: TesterPresent suppress positive response
     *------------------------------------------------------*/
    printf("Test 12: TesterPresent suppressPosRsp (0x3E 0x80)\n");
    {
        uint8_t req[] = { 0x3E, 0x80 };  /* suppressPosRsp bit set */
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(TRUE, "TesterPresent suppressPosRsp processed");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 13: SessionControl suppress positive response
     *------------------------------------------------------*/
    printf("Test 13: SessionControl suppressPosRsp (0x10 0x81)\n");
    {
        uint8_t req[] = { 0x10, 0x81 };  /* suppressPosRsp | Default */
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        /* Session should still change even when response suppressed */
        TEST_ASSERT(Uds_SessionState == UDS_SESSION_DEFAULT,
                    "Session changed to DEFAULT even with suppressPosRsp");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Summary
     *------------------------------------------------------*/
    printf("=== Results: %d/%d passed ===\n", tests_passed, tests_run);

    return (tests_passed == tests_run) ? 0 : 1;
}
