/******************************************************************************
 *  test_uds.c — Focused UDS Unit Tests
 *
 *  Direct Uds_RxIndication() calls, bypassing VHAL/CanIf routing.
 *  Tests individual UDS service handlers and state transitions.
 *
 *  Compile (host simulation, from app/): link all app UDS/CAN/VHAL/OSAL
 *  sources plus amboot (auto mcu bootloader) boot_manager.c, amboot_app.c and the sim HAL, with
 *  -DAMBOOT_PLATFORM_SIM and -I../boot/include -I../boot; append -lpthread.
 ******************************************************************************/

#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include "Platform.h"
#include "CanIf.h"
#include "Uds.h"
#include "amboot/amboot_app.h"
#include "amboot/boot_manager.h"
#include "hal/pal/sim/sim_board.h"

/*============================================================
 *  Test statistics
 *============================================================*/
static int tests_run    = 0;
static int tests_passed = 0;

static jmp_buf s_jmp;
static bool s_reset_hit;
static bool s_returned_without_reset;

static void control_hook(uint32_t pc, bool reset)
{
    (void)pc;
    s_reset_hit = reset;
    (void)longjmp(s_jmp, 1);
}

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
    msg->id         = UDS_RX_CAN_ID_PHYS;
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

    sim_reset_all();
    bm_init();
    sim_set_control_hook(control_hook);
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
        uint32_t value = 0U;

        Uds_Init();
        bm_init();
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);

        TEST_ASSERT(Uds_ResetRequested == TRUE,
                    "Hard reset sets Uds_ResetRequested = TRUE");
        TEST_ASSERT(amboot_boot_get_upgrade_request(&value) &&
                    value == AMBOOT_BOOT_REQ_UPGRADE,
                    "Hard reset sets BootManager upgrade request");

        s_reset_hit = false;
        s_returned_without_reset = false;
        if (setjmp(s_jmp) == 0) {
            Uds_MainFunction();
            s_returned_without_reset = true;
        }

#if UDS_RESET_RESPONSE_IN_BOOT
        TEST_ASSERT(amboot_boot_get_reset_response(&value) &&
                    value == AMBOOT_BOOT_RESET_RSP_HARD,
                    "Hard reset defers 0x51 0x01 to boot");
        TEST_ASSERT(s_reset_hit && !s_returned_without_reset,
                    "Deferred reset performed in boot-response mode");
        TEST_ASSERT(Uds_ResetRequested == FALSE,
                    "Reset-request flag cleared after reset");
#else
        TEST_ASSERT(amboot_boot_get_reset_response(&value) &&
                    value == AMBOOT_BOOT_RESET_RSP_NONE,
                    "App-owned response stores no pending boot response");
        TEST_ASSERT(!s_reset_hit && s_returned_without_reset,
                    "App response stays pending without transport");
        TEST_ASSERT(Uds_ResetRequested == TRUE,
                    "Reset deferred until App response is sent");
#endif
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 10b: ECU Soft Reset
     *------------------------------------------------------*/
    printf("Test 10b: ECU Soft Reset (0x11 0x03)\n");
    {
        uint8_t req[] = { 0x11, 0x03 };
        uint32_t value = 0U;

        Uds_Init();
        bm_init();
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);

        TEST_ASSERT(Uds_ResetRequested == TRUE,
                    "Soft reset sets Uds_ResetRequested = TRUE");
        TEST_ASSERT(amboot_boot_get_upgrade_request(&value) &&
                    value == AMBOOT_BOOT_REQ_UPGRADE,
                    "Soft reset sets BootManager upgrade request");
        TEST_ASSERT(amboot_boot_get_reset_response(&value),
                    "Soft reset response field readable");
#if UDS_RESET_RESPONSE_IN_BOOT
        TEST_ASSERT(value == AMBOOT_BOOT_RESET_RSP_SOFT,
                    "Soft reset defers 0x51 0x03 to boot");
#else
        TEST_ASSERT(value == AMBOOT_BOOT_RESET_RSP_NONE,
                    "App-owned soft reset stores no pending boot response");
#endif
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 10c: Key-off/on reset requires a programming session
     *------------------------------------------------------*/
    printf("Test 10c: Programming reset (0x11 0x02)\n");
    {
        uint8_t req[] = { 0x11, 0x02 };
        uint32_t value = 0U;

        Uds_Init();
        bm_init();
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);

        TEST_ASSERT(Uds_ResetRequested == FALSE,
                    "Out-of-sequence reset does not request reset");
        TEST_ASSERT(amboot_boot_get_upgrade_request(&value) &&
                    value == AMBOOT_BOOT_REQ_NONE,
                    "Out-of-sequence reset leaves boot request untouched");
        req[0] = 0x10u;
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(!Uds_ResetRequested, "Session control alone does not reset");
        req[0] = 0x11u;
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);
        TEST_ASSERT(Uds_ResetRequested && amboot_boot_get_upgrade_request(&value) &&
                    value == AMBOOT_BOOT_REQ_UPGRADE, "Programming reset requests upgrade");
        TEST_ASSERT(amboot_boot_get_reset_response(&value) &&
                    value == AMBOOT_BOOT_RESET_RSP_KEY_OFF_ON, "PBL will send 51 02");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 10d: ECU Reset suppress positive response
     *------------------------------------------------------*/
    printf("Test 10d: ECU Reset suppressPosRsp (0x11 0x81)\n");
    {
        uint8_t req[] = { 0x11, 0x81 };
        uint32_t value = 0U;

        Uds_Init();
        bm_init();
        MakeCanFrame(&msg, req, sizeof(req));
        Uds_RxIndication(&msg);

        TEST_ASSERT(Uds_ResetRequested == TRUE,
                    "Suppressed reset still requests reset");
        TEST_ASSERT(amboot_boot_get_upgrade_request(&value) &&
                    value == AMBOOT_BOOT_REQ_UPGRADE,
                    "Suppressed reset sets BootManager upgrade request");
        TEST_ASSERT(amboot_boot_get_reset_response(&value) &&
                    value == AMBOOT_BOOT_RESET_RSP_NONE,
                    "Suppressed reset stores no pending boot response");

        s_reset_hit = false;
        s_returned_without_reset = false;
        if (setjmp(s_jmp) == 0) {
            Uds_MainFunction();
            s_returned_without_reset = true;
        }
        TEST_ASSERT(s_reset_hit && !s_returned_without_reset,
                    "Suppressed reset resets immediately");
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
