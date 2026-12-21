/*
 * aboot - S32K144 FlexCAN0 polling transport (classic CAN, 500 kbps).
 *
 * Clocking: PCC FlexCAN0 = SIRC 8 MHz; CTRL1 CLKSRC = 1 (peripheral clock).
 * Bit timing: 16 tq = sync(1) + PROPSEG(5) + PSEG1(5) + PSEG2(5),
 * prescaler = 1 (/1), sample point ~68.75%.  No interrupts are used:
 * MB0/MB1 are RX mailboxes and MB2 is the TX mailbox.
 */
#include "hal/hal_comm.h"
#include "hal/hal_system.h"
#include "hal/hal_time.h"
#include "aboot/aboot_config.h"
#include "s32k144_regs.h"

#define S32K144_CAN_ALL_MB_MASK       0xFFFFFFFFUL
#define S32K144_CAN_RX_DLC_MAX        8U

static volatile uint32_t *can_mb(uint32_t index)
{
    return &S32K144_CAN0->RAMn[index * S32K144_CAN_MB_WORDS];
}

static bool can_wait_mask(volatile uint32_t *reg, uint32_t mask, bool set)
{
    uint32_t loops = 0U;
    bool ok = false;

    while (loops < ABOOT_CAN_TIMEOUT_LOOPS) {
        bool bit = ((*reg & mask) != 0U);

        if (bit == set) {
            ok = true;
            break;
        }
        loops++;
    }
    return ok;
}

static uint32_t can_code(uint32_t cs)
{
    return (cs & S32K144_CAN_CS_CODE_MASK) >> S32K144_CAN_CS_CODE_SHIFT;
}

int hal_comm_init(void)
{
    volatile s32k144_can_t *can = S32K144_CAN0;
    uint32_t i;
    uint32_t mcr;

    /* If the module is already enabled, put it in freeze and disable it. */
    if ((can->MCR & S32K144_CAN_MCR_MDIS_MASK) == 0U) {
        can->MCR = can->MCR | S32K144_CAN_MCR_FRZ_MASK |
                   S32K144_CAN_MCR_HALT_MASK;
        if (!can_wait_mask(&can->MCR,
                           S32K144_CAN_MCR_FRZACK_MASK, true)) {
            return -1;
        }
        can->MCR = can->MCR | S32K144_CAN_MCR_MDIS_MASK;
        if (!can_wait_mask(&can->MCR,
                           S32K144_CAN_MCR_LPMACK_MASK, true)) {
            return -1;
        }
    }

    /* Enable the module out of low-power/disable mode. */
    if ((can->MCR & S32K144_CAN_MCR_LPMACK_MASK) != 0U) {
        can->MCR = can->MCR & ~S32K144_CAN_MCR_MDIS_MASK;
        can->MCR = can->MCR & ~S32K144_CAN_MCR_FRZ_MASK;
        can->MCR = can->MCR & ~S32K144_CAN_MCR_HALT_MASK;
        if (!can_wait_mask(&can->MCR,
                           S32K144_CAN_MCR_NOTRDY_MASK, false)) {
            return -1;
        }
    }

    /* Enter freeze mode for configuration. */
    can->MCR = can->MCR | S32K144_CAN_MCR_FRZ_MASK;
    can->MCR = can->MCR | S32K144_CAN_MCR_HALT_MASK;
    if (!can_wait_mask(&can->MCR,
                       S32K144_CAN_MCR_FRZACK_MASK, true)) {
        return -1;
    }

    /* Soft reset while frozen. */
    can->MCR = can->MCR | S32K144_CAN_MCR_SOFTRST_MASK;
    if (!can_wait_mask(&can->MCR,
                       S32K144_CAN_MCR_SOFTRST_MASK, false)) {
        return -1;
    }

    /* Ensure the module is still enabled and frozen after soft reset. */
    if ((can->MCR & S32K144_CAN_MCR_MDIS_MASK) != 0U) {
        can->MCR = can->MCR & ~S32K144_CAN_MCR_MDIS_MASK;
        if (!can_wait_mask(&can->MCR,
                           S32K144_CAN_MCR_NOTRDY_MASK, false)) {
            return -1;
        }
    }
    if ((can->MCR & S32K144_CAN_MCR_FRZACK_MASK) == 0U) {
        can->MCR = can->MCR | S32K144_CAN_MCR_FRZ_MASK |
                   S32K144_CAN_MCR_HALT_MASK;
        if (!can_wait_mask(&can->MCR,
                           S32K144_CAN_MCR_FRZACK_MASK, true)) {
            return -1;
        }
    }

    /* Clear message buffer RAM. */
    for (i = 0U; i < 128U; i++) {
        can->RAMn[i] = 0U;
    }

    /* Global masks accept every ID; no MB interrupts. */
    can->RXMGMASK = S32K144_CAN_ALL_MB_MASK;
    can->RX14MASK = S32K144_CAN_ALL_MB_MASK;
    can->RX15MASK = S32K144_CAN_ALL_MB_MASK;
    can->IMASK1 = 0U;
    can->IFLAG1 = S32K144_CAN_ALL_MB_MASK;

    /* Module configuration: 32 MBs, abort enable, classic CAN, normal mode. */
    mcr = can->MCR;
    mcr &= ~(S32K144_CAN_MCR_MAXMB_MASK |
             S32K144_CAN_MCR_IDAM_MASK |
             S32K144_CAN_MCR_FDEN_MASK |
             S32K144_CAN_MCR_DMA_MASK |
             S32K144_CAN_MCR_IRMQ_MASK |
             S32K144_CAN_MCR_RFEN_MASK |
             S32K144_CAN_MCR_SUPV_MASK |
             S32K144_CAN_MCR_MDIS_MASK);
    mcr |= (S32K144_CAN_MAXMB_VALUE << S32K144_CAN_MCR_MAXMB_SHIFT) &
           S32K144_CAN_MCR_MAXMB_MASK;
    mcr |= S32K144_CAN_MCR_AEN_MASK;
    mcr |= S32K144_CAN_MCR_FRZ_MASK | S32K144_CAN_MCR_HALT_MASK;
    can->MCR = mcr;

    /* Bit timing and clock source. */
    can->CTRL1 = S32K144_CAN_CTRL1_CONFIG;

    /* RX MB0: standard ID, accept all; RX MB1: extended ID, accept all. */
    {
        volatile uint32_t *mb0 = can_mb(S32K144_CAN_MB_RX_STD);
        volatile uint32_t *mb1 = can_mb(S32K144_CAN_MB_RX_EXT);
        volatile uint32_t *mb2 = can_mb(S32K144_CAN_MB_TX);

        mb0[0] = (S32K144_CAN_CODE_RX_EMPTY << S32K144_CAN_CS_CODE_SHIFT);
        mb0[1] = 0U;
        mb0[2] = 0U;
        mb0[3] = 0U;

        mb1[0] = (S32K144_CAN_CODE_RX_EMPTY << S32K144_CAN_CS_CODE_SHIFT) |
                 S32K144_CAN_CS_IDE_MASK;
        mb1[1] = 0U;
        mb1[2] = 0U;
        mb1[3] = 0U;

        mb2[0] = (S32K144_CAN_CODE_TX_INACTIVE <<
                  S32K144_CAN_CS_CODE_SHIFT);
        mb2[1] = 0U;
        mb2[2] = 0U;
        mb2[3] = 0U;
    }

    hal_dmb();

    /* Exit freeze mode (HALT then FRZ). */
    can->MCR = can->MCR & ~S32K144_CAN_MCR_HALT_MASK;
    can->MCR = can->MCR & ~S32K144_CAN_MCR_FRZ_MASK;
    if (!can_wait_mask(&can->MCR,
                       S32K144_CAN_MCR_FRZACK_MASK, false)) {
        return -1;
    }

    return 0;
}

int hal_comm_send(const hal_comm_frame_t *frame, uint32_t timeout_ms)
{
    volatile uint32_t *mb;
    uint8_t data[8];
    uint32_t i;
    uint32_t id_field;
    uint32_t cs;
    uint32_t w2 = 0U;
    uint32_t w3 = 0U;
    uint32_t loops;
    int result = -1;

    (void)timeout_ms;

    if ((frame == 0) || frame->fd || (frame->dlc > 8U)) {
        return -1;
    }
    if (!frame->extended && (frame->id > 0x7FFUL)) {
        return -1;
    }
    if (frame->extended && (frame->id > 0x1FFFFFFFUL)) {
        return -1;
    }

    mb = can_mb(S32K144_CAN_MB_TX);

    /* Wait until the TX mailbox is inactive (or abort state). */
    loops = 0U;
    while (loops < ABOOT_CAN_TIMEOUT_LOOPS) {
        uint32_t code = can_code(mb[0]);

        if ((code == S32K144_CAN_CODE_TX_INACTIVE) ||
            (code == S32K144_CAN_CODE_TX_ABORT)) {
            break;
        }
        loops++;
    }
    if (loops >= ABOOT_CAN_TIMEOUT_LOOPS) {
        return -1;
    }

    /* Make sure MB is in inactive state before reloading. */
    mb[0] = (S32K144_CAN_CODE_TX_INACTIVE << S32K144_CAN_CS_CODE_SHIFT);

    for (i = 0U; i < sizeof(data); i++) {
        data[i] = (i < (uint32_t)frame->dlc) ? frame->data[i] : 0U;
    }
    w2 = ((uint32_t)data[0] << 24U) |
         ((uint32_t)data[1] << 16U) |
         ((uint32_t)data[2] << 8U) |
         (uint32_t)data[3];
    w3 = ((uint32_t)data[4] << 24U) |
         ((uint32_t)data[5] << 16U) |
         ((uint32_t)data[6] << 8U) |
         (uint32_t)data[7];

    if (frame->extended) {
        id_field = frame->id & S32K144_CAN_ID_EXT_MASK;
    } else {
        id_field = (frame->id << S32K144_CAN_ID_STD_SHIFT) &
                   S32K144_CAN_ID_STD_MASK;
    }

    cs = ((uint32_t)frame->dlc << S32K144_CAN_CS_DLC_SHIFT) &
         S32K144_CAN_CS_DLC_MASK;
    if (frame->extended) {
        cs |= S32K144_CAN_CS_IDE_MASK;
    }
    cs |= (S32K144_CAN_CODE_TX_DATA << S32K144_CAN_CS_CODE_SHIFT) &
          S32K144_CAN_CS_CODE_MASK;

    mb[1] = id_field;
    mb[2] = w2;
    mb[3] = w3;
    hal_dmb();
    mb[0] = cs;

    /* Wait for transmission completion. */
    loops = 0U;
    while (loops < ABOOT_CAN_TIMEOUT_LOOPS) {
        uint32_t code = can_code(mb[0]);

        if (code == S32K144_CAN_CODE_TX_INACTIVE) {
            result = 0;
            break;
        }
        if (code == S32K144_CAN_CODE_TX_ABORT) {
            break;
        }
        loops++;
    }

    if (result == 0) {
        S32K144_CAN0->IFLAG1 = (1UL << S32K144_CAN_MB_TX);
    }
    return result;
}

static bool can_receive_mb(uint32_t index, hal_comm_frame_t *frame)
{
    volatile uint32_t *mb = can_mb(index);
    uint32_t cs = mb[0];
    uint32_t code = can_code(cs);
    bool got = false;

    if ((code == S32K144_CAN_CODE_RX_FULL) ||
        (code == S32K144_CAN_CODE_RX_OVERRUN)) {
        uint32_t id_field = mb[1];
        uint32_t w2 = mb[2];
        uint32_t w3 = mb[3];
        uint32_t dlc = (cs & S32K144_CAN_CS_DLC_MASK) >>
                       S32K144_CAN_CS_DLC_SHIFT;
        bool extended = ((cs & S32K144_CAN_CS_IDE_MASK) != 0U);
        uint32_t i;

        if (dlc > S32K144_CAN_RX_DLC_MAX) {
            dlc = S32K144_CAN_RX_DLC_MAX;
        }

        frame->extended = extended;
        frame->fd = false;
        frame->dlc = (uint8_t)dlc;
        if (extended) {
            frame->id = id_field & S32K144_CAN_ID_EXT_MASK;
        } else {
            frame->id = (id_field & S32K144_CAN_ID_STD_MASK) >>
                        S32K144_CAN_ID_STD_SHIFT;
        }

        for (i = 0U; i < (uint32_t)sizeof(frame->data); i++) {
            frame->data[i] = 0U;
        }
        frame->data[0] = (uint8_t)(w2 >> 24U);
        frame->data[1] = (uint8_t)(w2 >> 16U);
        frame->data[2] = (uint8_t)(w2 >> 8U);
        frame->data[3] = (uint8_t)w2;
        frame->data[4] = (uint8_t)(w3 >> 24U);
        frame->data[5] = (uint8_t)(w3 >> 16U);
        frame->data[6] = (uint8_t)(w3 >> 8U);
        frame->data[7] = (uint8_t)w3;

        hal_dmb();

        /* Release the mailbox back to RX empty, preserving ID format. */
        mb[0] = (S32K144_CAN_CODE_RX_EMPTY << S32K144_CAN_CS_CODE_SHIFT) |
                (extended ? S32K144_CAN_CS_IDE_MASK : 0U);
        got = true;
    }

    return got;
}

static bool can_poll_rx(hal_comm_frame_t *frame)
{
    bool got = can_receive_mb(S32K144_CAN_MB_RX_STD, frame);

    if (!got) {
        got = can_receive_mb(S32K144_CAN_MB_RX_EXT, frame);
    }
    return got;
}

int hal_comm_recv(hal_comm_frame_t *frame, uint32_t timeout_ms)
{
    uint32_t start;
    uint32_t loops;
    int result = -1;

    if (frame == 0) {
        return -1;
    }

    if (can_poll_rx(frame)) {
        return 0;
    }
    if (timeout_ms == 0U) {
        return -1;
    }

    start = hal_time_get_ms();
    loops = 0U;
    while (((hal_time_get_ms() - start) < timeout_ms) &&
           (loops < ABOOT_CAN_TIMEOUT_LOOPS)) {
        if (can_poll_rx(frame)) {
            result = 0;
            break;
        }
        loops++;
    }
    return result;
}
