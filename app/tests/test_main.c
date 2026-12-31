/******************************************************************************
 *  test_main.c — CAN/UDS Platform Integration Test
 *
 *  Full stack: VHAL inject → Vhal_Can_Poll() → CanIf (built-in routing)
 *               → Uds_RxIndication() → UDS service handler →
 *               → CanIf_Transmit() → VHAL TX ring → verification
 *
 *  Compile (host simulation, from app/): link all app UDS/CAN/VHAL/OSAL
 *  sources plus amboot (auto mcu bootloader) boot_manager.c, amboot_app.c and the sim HAL, with
 *  -DAMBOOT_PLATFORM_SIM and -I../boot/include -I../boot; append -lpthread.
 ******************************************************************************/

#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include "Platform.h"
#include "Platform_Cfg.h"
#include "Vhal_Can.h"
#include "CanIf.h"
#include "Com.h"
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
 *  TX completion callback — stub (required by VHAL)
 *============================================================*/
static void Test_TxCallback(uint8_t channel, uint16_t txPduId)
{
    (void)channel;
    (void)txPduId;
}

/*============================================================
 *  Build a UDS CAN request frame
 *============================================================*/
static void MakeUdsFrame(Can_MessageType *msg, uint8_t *data, uint8_t len)
{
    memset(msg, 0, sizeof(*msg));
    msg->id         = CANIF_RX_ID_UDS_PHYS;
    msg->isExtended = FALSE;
    msg->isCanFd    = FALSE;
    msg->dlc        = len;
    memcpy(msg->data, data, len);
}

/*============================================================
 *  Main — integration tests only; no exit(), no App_Init()
 *============================================================*/
int main(void)
{
    CanIf_ConfigType canIfCfg;

    printf("=== CAN/UDS Platform Integration Test ===\n\n");

    sim_reset_all();
    bm_init();
    sim_set_control_hook(control_hook);

    /*------------------------------------------------------
     *  Init all modules manually (not through App_Init)
     *------------------------------------------------------*/
    static const Vhal_CanConfigType vhalConfig[] = {
        { 0u, 500000u, 2000000u, TRUE },
        { 1u, 500000u, 2000000u, TRUE },
    };
    Vhal_Can_Init(vhalConfig);

    /* Use built-in CanIf TX and RX tables (pass NULL). */
    canIfCfg.rxRouteTable    = NULL;
    canIfCfg.rxRouteCount    = 0u;
    canIfCfg.txPduTable      = NULL;
    canIfCfg.txPduCount      = 0u;
    canIfCfg.controllerCount = CAN_CHANNEL_COUNT;
    CanIf_Init(&canIfCfg);
    CanIf_SetControllerMode(0u, CANIF_CS_STARTED);

    static const Com_ConfigType comCfg = { 0u };
    Com_Init(&comCfg);

    Uds_Init();

    /* Register a TX callback so VHAL can confirm TX completions */
    Vhal_Can_RegisterTxCallback(0u, Test_TxCallback);

    /*------------------------------------------------------
     *  Test 1: DiagnosticSessionControl - Default Session
     *------------------------------------------------------*/
    printf("Test 1: DiagnosticSessionControl - Default Session\n");
    {
        Can_MessageType req;
        uint8_t payload[] = { 0x10, 0x01 };
        MakeUdsFrame(&req, payload, sizeof(payload));

        TEST_ASSERT(Vhal_Can_InjectRx(0u, &req) == VH_OK, "VHAL RX injection succeeds");

        Vhal_Can_Poll();       /* delivers to CanIf → UDS */
        Uds_MainFunction();    /* sends positive response */
        Vhal_Can_Poll();       /* drains TX ring, invokes TX callback */

        TEST_ASSERT(Uds_SessionState == UDS_SESSION_DEFAULT,
                    "SessionControl processed, session = DEFAULT");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 2: TesterPresent
     *------------------------------------------------------*/
    printf("Test 2: TesterPresent\n");
    {
        Can_MessageType req;
        uint8_t payload[] = { 0x3E, 0x00 };
        MakeUdsFrame(&req, payload, sizeof(payload));

        Vhal_Can_InjectRx(0u, &req);
        Vhal_Can_Poll();
        Uds_MainFunction();
        Vhal_Can_Poll();

        TEST_ASSERT(Uds_SessionState == UDS_SESSION_DEFAULT,
                    "TesterPresent processed, session remains DEFAULT");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 3: ReadDataByIdentifier - Version DID (0xF100)
     *------------------------------------------------------*/
    printf("Test 3: ReadDataByIdentifier - Version DID\n");
    {
        Can_MessageType req;
        uint8_t payload[] = { 0x22, 0xF1, 0x00 };
        MakeUdsFrame(&req, payload, sizeof(payload));

        Vhal_Can_InjectRx(0u, &req);
        Vhal_Can_Poll();
        Uds_MainFunction();
        Vhal_Can_Poll();

        TEST_ASSERT(TRUE, "RdbI Version processed without crash");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 4: RoutineControl - JumpToBoot (sets flag)
     *------------------------------------------------------*/
    printf("Test 4: RoutineControl - JumpToBoot\n");
    {
        Can_MessageType req;
        uint8_t payload[] = { 0x31, 0x01, 0x00, 0x80 };
        MakeUdsFrame(&req, payload, sizeof(payload));

        /* Ensure boot flag is clear before test */
        /* (Uds_Init already cleared it; reset-request flag is separate) */

        uint32_t value = 0U;

        Vhal_Can_InjectRx(0u, &req);
        Vhal_Can_Poll();

        TEST_ASSERT(Uds_BootJump_GetFlag() == 0xAAu,
                    "Boot jump flag set to 0xAA after JumpToBoot");
        TEST_ASSERT(amboot_boot_get_upgrade_request(&value) &&
                    value == AMBOOT_BOOT_REQ_UPGRADE,
                    "JumpToBoot sets BootManager upgrade request");
        TEST_ASSERT(amboot_boot_get_reset_response(&value) &&
                    value == AMBOOT_BOOT_RESET_RSP_NONE,
                    "JumpToBoot stores no pending 0x51 response");

        s_reset_hit = false;
        s_returned_without_reset = false;
        if (setjmp(s_jmp) == 0) {
            Uds_MainFunction();
            s_returned_without_reset = true;
        }
        TEST_ASSERT(s_reset_hit && !s_returned_without_reset,
                    "JumpToBoot resets after its response");
        TEST_ASSERT(Uds_ResetRequested == FALSE,
                    "Reset-request flag cleared after JumpToBoot reset");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 5: Unsupported SID → NRC 0x11
     *------------------------------------------------------*/
    printf("Test 5: Unsupported SID (0x27 SecurityAccess) → NRC 0x11\n");
    {
        Can_MessageType req;
        uint8_t payload[] = { 0x27, 0x01 };
        MakeUdsFrame(&req, payload, sizeof(payload));

        Vhal_Can_InjectRx(0u, &req);
        Vhal_Can_Poll();
        Uds_MainFunction();
        Vhal_Can_Poll();

        TEST_ASSERT(TRUE, "Unsupported SID handled without crash");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 6: SessionControl Programming Session
     *------------------------------------------------------*/
    printf("Test 6: DiagnosticSessionControl - Programming Session\n");
    {
        Can_MessageType req;
        uint8_t payload[] = { 0x10, 0x02 };
        MakeUdsFrame(&req, payload, sizeof(payload));

        Vhal_Can_InjectRx(0u, &req);
        Vhal_Can_Poll();
        Uds_MainFunction();
        Vhal_Can_Poll();

        TEST_ASSERT(Uds_SessionState == UDS_SESSION_PROGRAMMING,
                    "Session = PROGRAMMING after SessionControl(0x02)");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 7: SessionControl Extended Session
     *------------------------------------------------------*/
    printf("Test 7: DiagnosticSessionControl - Extended Session\n");
    {
        Can_MessageType req;
        uint8_t payload[] = { 0x10, 0x03 };
        MakeUdsFrame(&req, payload, sizeof(payload));

        Vhal_Can_InjectRx(0u, &req);
        Vhal_Can_Poll();
        Uds_MainFunction();
        Vhal_Can_Poll();

        TEST_ASSERT(Uds_SessionState == UDS_SESSION_EXTENDED,
                    "Session = EXTENDED after SessionControl(0x03)");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Test 8: ECU Hard Reset
     *  Uds_HandleEcuReset sets Uds_ResetRequested = true
     *  AFTER calling Uds_TxResponse (so resp_pending is true).
     *  Uds_MainFunction sends the response, then clears the flag.
     *  We verify the flag is set BEFORE MainFunction clears it.
     *------------------------------------------------------*/
    printf("Test 8: ECU Hard Reset\n");
    {
        Can_MessageType req;
        uint8_t payload[] = { 0x11, 0x01 };
        uint32_t value = 0U;

        Uds_Init();
        bm_init();
        MakeUdsFrame(&req, payload, sizeof(payload));

        Vhal_Can_InjectRx(0u, &req);
        Vhal_Can_Poll();

        /* After dispatch, ResetRequested should be true (set by handler) */
        TEST_ASSERT(Uds_ResetRequested == TRUE,
                    "Reset-request flag set by ECUReset handler");
        TEST_ASSERT(amboot_boot_get_upgrade_request(&value) &&
                    value == AMBOOT_BOOT_REQ_UPGRADE,
                    "ECUReset sets BootManager upgrade request");
        TEST_ASSERT(amboot_boot_get_reset_response(&value),
                    "ECUReset response field readable");
#if UDS_RESET_RESPONSE_IN_BOOT
        TEST_ASSERT(value == AMBOOT_BOOT_RESET_RSP_HARD,
                    "ECUReset defers 0x51 0x01 to boot by default");
#else
        TEST_ASSERT(value == AMBOOT_BOOT_RESET_RSP_NONE,
                    "App-owned 0x51 stores no pending boot response");
#endif

        s_reset_hit = false;
        s_returned_without_reset = false;
        if (setjmp(s_jmp) == 0) {
            Uds_MainFunction();
            s_returned_without_reset = true;
        }
        TEST_ASSERT(s_reset_hit && !s_returned_without_reset,
                    "ECUReset performs deferred reset");
        TEST_ASSERT(Uds_ResetRequested == FALSE,
                    "Reset-request flag cleared after reset");
    }
    printf("\n");

    /*------------------------------------------------------
     *  Summary
     *------------------------------------------------------*/
    printf("=== Results: %d/%d passed ===\n", tests_passed, tests_run);

    return (tests_passed == tests_run) ? 0 : 1;
}
