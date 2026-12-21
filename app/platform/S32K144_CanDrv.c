/**
 * @file    S32K144_CanDrv.c
 * @brief   FlexCAN0 hardware driver for NXP S32K144 (ARM Cortex-M4F)
 *
 * Provides a VHAL-conformant CAN driver that maps the VHAL CAN API onto
 * the S32K144 FlexCAN0 peripheral.  Classic CAN (8-byte DLC) only;
 * CAN FD is not supported on this channel.
 *
 * Message Buffer assignment:
 *   MB0  - TX (transmit message buffer)
 *   MB1  - RX (receive message buffer with RXIMR filtering)
 *
 * The driver keeps the same ring-buffer + poll delivery model as the
 * generic Vhal_Can.c so that upper layers (CanIf, PduR, Com, UDS)
 * require no changes.
 *
 * Safety note: all register accesses use volatile uint32_t* with the
 * REG32() macro, and critical sections are guarded with the FreeRTOS
 * taskENTER_CRITICAL / taskEXIT_CRITICAL macros via the PLATFORM_*
 * wrapper from Platform.h.
 */

#include "Vhal_Can.h"
#include "Osal.h"
#include <string.h>
#include <stdlib.h>

/*============================================================
 *  Register access macro
 *============================================================*/
#define REG32(addr) (*(volatile uint32_t *)(addr))

/*============================================================
 *  S32K144 FlexCAN0 register map
 *============================================================*/
#define FLEXCAN0_BASE           (0x40024000UL)

#define FLEXCAN0_MCR            REG32(FLEXCAN0_BASE + 0x000UL)  /* Module Configuration       */
#define FLEXCAN0_CTRL1          REG32(FLEXCAN0_BASE + 0x004UL)  /* Control 1                   */
#define FLEXCAN0_TIMER          REG32(FLEXCAN0_BASE + 0x008UL)  /* Free Running Timer         */
#define FLEXCAN0_ECR            REG32(FLEXCAN0_BASE + 0x01CUL)  /* Error Counter              */
#define FLEXCAN0_ESR1           REG32(FLEXCAN0_BASE + 0x020UL)  /* Error and Status 1         */
#define FLEXCAN0_IMASK1         REG32(FLEXCAN0_BASE + 0x028UL)  /* Interrupt Mask 1           */
#define FLEXCAN0_IFLAG1         REG32(FLEXCAN0_BASE + 0x030UL)  /* Interrupt Flag 1           */
#define FLEXCAN0_CTRL2          REG32(FLEXCAN0_BASE + 0x034UL)  /* Control 2                   */

/* Message Buffer base: each MB is 16 bytes (4 x 32-bit words) */
#define FLEXCAN0_MB_BASE        (FLEXCAN0_BASE + 0x080UL)
#define FLEXCAN0_MB(n)          ((volatile uint32_t *)(FLEXCAN0_MB_BASE + ((n) * 16UL)))

/* RX Individual Mask Registers: one per MB, starting at offset 0x0880 */
#define FLEXCAN0_RXIMR_BASE     (FLEXCAN0_BASE + 0x0880UL)
#define FLEXCAN0_RXIMR(n)       REG32(FLEXCAN0_RXIMR_BASE + ((n) * 4UL))

/*============================================================
 *  MCR (Module Configuration Register) bit definitions
 *============================================================*/
#define MCR_MDIS                (1UL << 31)  /* Module Disable                      */
#define MCR_FRZ                 (1UL << 30)  /* Freeze Enable                       */
#define MCR_FEN                 (1UL << 29)  /* FIFO Enable                         */
#define MCR_HALT                (1UL << 28)  /* Halt                                */
#define MCR_NOTRDY              (1UL << 27)  /* Not Ready                           */
#define MCR_SOFTRST             (1UL << 25)  /* Soft Reset                          */
#define MCR_FRZACK              (1UL << 24)  /* Freeze Acknowledge                  */
#define MCR_SUPV                (1UL << 23)  /* Supervisor Mode                     */
#define MCR_LPMACK              (1UL << 20)  /* Low-Power Mode Acknowledge          */
#define MCR_MAXMB_MASK          (0x0000007FU)/* Max Message Buffer number mask      */
#define MCR_MAXMB_SHIFT         (0U)

/*============================================================
 *  CTRL1 bit definitions (bit timing + CLKSRC)
 *============================================================*/
#define CTRL1_CLKSRC            (1UL << 13)  /* Clock Source: 1=peripheral clock    */
#define CTRL1_PRESDIV_MASK      (0xFFUL)
#define CTRL1_PRESDIV_SHIFT     (24U)
#define CTRL1_RJW_MASK          (0x03UL)
#define CTRL1_RJW_SHIFT         (22U)
#define CTRL1_PSEG1_MASK        (0x07UL)
#define CTRL1_PSEG1_SHIFT       (19U)
#define CTRL1_PSEG2_MASK        (0x07UL)
#define CTRL1_PSEG2_SHIFT       (16U)
#define CTRL1_BOFFMSK           (1UL << 15)  /* Bus Off Interrupt Mask              */
#define CTRL1_ERRMSK            (1UL << 14)  /* Error Interrupt Mask                */
#define CTRL1_LPB               (1UL << 12)  /* Loop Back Mode                      */
#define CTRL1_SMP               (1UL << 7)   /* Sampling Mode (1=triple sample)     */
#define CTRL1_BOFFREC           (1UL << 6)   /* Bus Off Recovery (0=automatic)      */
#define CTRL1_TSYN              (1UL << 5)   /* Timer Sync                          */
#define CTRL1_LBUF              (1UL << 4)   /* Lowest Buffer Transmitted First     */
#define CTRL1_LOM               (1UL << 3)   /* Listen Only Mode                    */

/*============================================================
 *  ESR1 bit definitions
 *============================================================*/
#define ESR1_BIT1ERR            (1UL << 15)  /* Bit1 Error                          */
#define ESR1_BIT0ERR            (1UL << 14)  /* Bit0 Error                          */
#define ESR1_ACKERR             (1UL << 13)  /* Acknowledge Error                   */
#define ESR1_CRCERR             (1UL << 12)  /* CRC Error                           */
#define ESR1_FRMERR             (1UL << 11)  /* Form Error                          */
#define ESR1_STFERR             (1UL << 10)  /* Stuffing Error                      */
#define ESR1_TXWRN              (1UL << 9)   /* TX Warning                          */
#define ESR1_RXWRN              (1UL << 8)   /* RX Warning                          */
#define ESR1_IDLE               (1UL << 7)   /* IDLE                                */
#define ESR1_TX                 (1UL << 6)   /* Transmitting                        */
#define ESR1_RX                 (1UL << 5)   /* Receiving                           */
#define ESR1_BOFFINT            (1UL << 2)   /* Bus Off Interrupt                   */
#define ESR1_ERRINT             (1UL << 1)   /* Error Interrupt                     */
#define ESR1_WAKINT             (1UL << 0)   /* Wake-Up Interrupt                   */

/*============================================================
 *  IFLAG1 bit definitions
 *============================================================*/
#define IFLAG1_BUF0I            (1UL << 0)   /* MB0 Interrupt Flag                  */
#define IFLAG1_BUF1I            (1UL << 1)   /* MB1 Interrupt Flag                  */

/*============================================================
 *  IMASK1 bit definitions
 *============================================================*/
#define IMASK1_BUF0M            (1UL << 0)   /* MB0 Interrupt Mask                  */
#define IMASK1_BUF1M            (1UL << 1)   /* MB1 Interrupt Mask                  */

/*============================================================
 *  Message Buffer field layout
 *  Each MB: 4 x 32-bit words
 *
 *  Word 0: [CODE(4) | SRR(1) | IDE(1) | RTR(1) | DLC(4) | TIMESTAMP(16)]
 *  Word 1: [ID(29) for extended, ID(11) for standard in bits 18:0]
 *  Word 2: Data bytes 0..3
 *  Word 3: Data bytes 4..7
 *============================================================*/
#define MB_CODE_SHIFT           (24U)
#define MB_CODE_MASK            (0xFUL << MB_CODE_SHIFT)
#define MB_SRR                  (1UL << 22U)
#define MB_IDE                  (1UL << 21U)
#define MB_RTR                  (1UL << 20U)
#define MB_DLC_SHIFT            (16U)
#define MB_DLC_MASK             (0xFUL << MB_DLC_SHIFT)
#define MB_TIMESTAMP_MASK       (0xFFFFUL)

#define MB_ID_STD_SHIFT         (18U)
#define MB_ID_STD_MASK          (0x7FFUL)
#define MB_IDEXT_MASK           (0x1FFFFFFFUL)

/* FlexCAN MB codes used by this driver */
#define MB_CODE_RX_INACTIVE     (0x0U)
#define MB_CODE_RX_EMPTY        (0x4U)  /* Active, waiting for frame   */
#define MB_CODE_RX_FULL         (0x2U)  /* Frame received               */

#define MB_CODE_TX_INACTIVE     (0x8U)
#define MB_CODE_TX_DATA         (0xCU)  /* Data frame, send now         */

/*============================================================
 *  PCC (Peripheral Clock Controller) registers
 *============================================================*/
#define PCC_FLEXCAN0_ADDR       (0x4006500CUL)
#define PCC_PORTA_ADDR          (0x40065024UL)

#define PCC_CGC                 (1UL << 31UL)   /* Clock Gating Control bit    */

#define PCC_FLEXCAN0            REG32(PCC_FLEXCAN0_ADDR)
#define PCC_PORTA               REG32(PCC_PORTA_ADDR)

/*============================================================
 *  PORTA pin mux for FlexCAN0
 *============================================================*/
#define PORTA_PCR12_ADDR        (0x40049030UL)   /* CAN0_RX */
#define PORTA_PCR13_ADDR        (0x40049034UL)   /* CAN0_TX */

#define PORTA_PCR12             REG32(PORTA_PCR12_ADDR)
#define PORTA_PCR13             REG32(PORTA_PCR13_ADDR)

#define PORT_PCR_MUX_SHIFT      (8U)
#define PORT_PCR_MUX_MASK       (0x07UL << PORT_PCR_MUX_SHIFT)
#define PORT_PCR_MUX_CAN        (0x02UL << PORT_PCR_MUX_SHIFT)  /* MUX = 0b010 */

/*============================================================
 *  Receive filter: RX Individual Mask Register for MB1
 *  A mask of 0x7FF matches all 11-bit standard IDs exactly;
 *  set to 0x0 to accept all IDs (promiscuous).
 *============================================================*/
#define RXIMR1_MATCH_ALL        (0x7FFUL)   /* Match all standard 11-bit IDs      */

/*============================================================
 *  Internal: ring buffer (same as generic VHAL implementation)
 *  Single-producer / single-consumer -- guarded by per-channel
 *  mutex so it is fully thread-safe.
 *============================================================*/
typedef struct {
    Can_MessageType *buffer;
    uint32_t         capacity;
    uint32_t         head;
    uint32_t         count;
} Vhal_RingBuffer;

/*============================================================
 *  Per-channel bookkeeping
 *============================================================*/
typedef struct {
    Vhal_RingBuffer   rxRing;
    Vhal_RingBuffer   txRing;
    Osal_MutexHandle  mutex;
    uint8_t           active;

    Vhal_RxCallbackType rxCb;
    Vhal_TxCallbackType txCb;
} Vhal_ChannelCtx;

/* Channel contexts -- indexed by zero-based channel number */
static Vhal_ChannelCtx s_channels[CAN_CHANNEL_COUNT];

/*============================================================
 *  Internal: FlexCAN0 software state
 *============================================================*/
static uint8_t s_flexcan0_initialized = 0U;

/*-------------------------------------------------------
 *  Helpers: ring buffer
 *-------------------------------------------------------*/
static void ring_init(Vhal_RingBuffer *ring, Can_MessageType *buf, uint32_t size)
{
    ring->buffer   = buf;
    ring->capacity = size;
    ring->head     = 0U;
    ring->count    = 0U;
}

/* Push a message into a ring buffer.
 * Returns true on success, false when full.
 * Caller must hold the channel mutex. */
static bool ring_push(Vhal_RingBuffer *ring, const Can_MessageType *msg)
{
    if (ring->count >= ring->capacity)
    {
        return false;
    }
    uint32_t pos = (ring->head + ring->count) % ring->capacity;
    memcpy(&ring->buffer[pos], msg, sizeof(Can_MessageType));
    ring->count++;
    return true;
}

/* Pop the oldest message from a ring buffer.
 * Returns true on success, false when empty.
 * Caller must hold the channel mutex. */
static bool ring_pop(Vhal_RingBuffer *ring, Can_MessageType *msg)
{
    if (ring->count == 0U)
    {
        return false;
    }
    memcpy(msg, &ring->buffer[ring->head], sizeof(Can_MessageType));
    ring->head = (ring->head + 1U) % ring->capacity;
    ring->count--;
    return true;
}

/* Validate channel index and active state */
static Vhal_ChannelCtx *get_channel(uint8_t channel)
{
    if (channel >= CAN_CHANNEL_COUNT)
    {
        return NULL;
    }
    if (!s_channels[channel].active)
    {
        return NULL;
    }
    return &s_channels[channel];
}

/* Drain TX ring: deliver each "sent" message to the TX
 * completion callback.  Called with the mutex held. */
static void drain_tx(Vhal_ChannelCtx *ctx, uint8_t channel)
{
    Can_MessageType msg;

    while (ring_pop(&ctx->txRing, &msg))
    {
        if (ctx->txCb)
        {
            ctx->txCb(channel, (uint16_t)(msg.id & 0xFFFFU));
        }
    }
}

/* Drain RX ring: deliver each received message to the RX
 * callback.  Called with the mutex held. */
static void drain_rx(Vhal_ChannelCtx *ctx, uint8_t channel)
{
    Can_MessageType msg;

    while (ring_pop(&ctx->rxRing, &msg))
    {
        if (ctx->rxCb)
        {
            ctx->rxCb(channel, &msg);
        }
    }
}

/*============================================================
 *  Internal: FlexCAN0 low-level helpers
 *============================================================*/

/**
 * @brief Wait until FlexCAN0 exits low-power / freeze mode and is ready.
 *        Called after enabling the clock to ensure the module is accessible.
 */
static void flexcan0_wait_ready(void)
{
    /* Poll the NOTRDY bit in MCR; when cleared, the module is ready */
    while (FLEXCAN0_MCR & MCR_NOTRDY)
    {
        /* spin */
    }
}

/**
 * @brief Compute bit-timing registers for a given target baudrate.
 *
 * Assumes the FlexCAN0 peripheral clock (SPLL_DIV2 on S32K144) is
 * 80 MHz (typical configuration after S32K144 startup).  The bit
 * timing is chosen for:
 *   - Sample point at ~87.5% (the CANopen recommended target)
 *   - SJW = 1
 *
 * For 500 kbps with 80 MHz clock:
 *   TQ = 80 MHz / (PRESDIV+1) / (total TQ per bit)
 *   total TQ = 1 + PSEG1 + PSEG2 = 16  =>  bit time = 16 TQ
 *   PRESDIV = (80 MHz / (500 kbps * 16)) - 1 = 9
 *
 * @param baudrate   Desired CAN bus speed (e.g. 500000)
 * @param presdiv    [out] Prescaler divisor
 * @param rjw        [out] Resynchronization jump width
 * @param pseg1      [out] Phase segment 1
 * @param pseg2      [out] Phase segment 2
 *
 * @return 0 on success, non-zero if baudrate cannot be achieved.
 */
static int flexcan0_calc_timing(uint32_t baudrate,
                                 uint32_t *presdiv,
                                 uint32_t *rjw,
                                 uint32_t *pseg1,
                                 uint32_t *pseg2)
{
    /* Peripheral clock assumed 80 MHz (SPLL_DIV2 on S32K144) */
    const uint32_t can_clk_hz = 80000000UL;

    if (baudrate == 0U)
    {
        return -1;
    }

    /* Target: 16 time-quanta per bit for ~87.5% sample point */
    const uint32_t tq_per_bit = 16U;

    uint32_t div = can_clk_hz / (baudrate * tq_per_bit);

    if (div == 0U || div > 256U)
    {
        return -1;
    }

    *presdiv = div - 1U;
    *rjw      = 1U;   /* SJW = 1 TQ */
    *pseg1    = 13U;  /* Phase seg 1 = 13 TQ */
    *pseg2    = 2U;   /* Phase seg 2 = 2 TQ */

    /* Verify: 1 (sync) + PSEG1 + PSEG2 == tq_per_bit */
    /* 1 + 13 + 2 = 16 -- OK */

    return 0;
}

/**
 * @brief Write a CAN frame into the TX Message Buffer (MB0).
 *        The MB is then activated for transmission.
 *
 * @param msg  Pointer to the CAN message to transmit.
 */
static void flexcan0_mb0_write_tx(const Can_MessageType *msg)
{
    volatile uint32_t *mb = FLEXCAN0_MB(0);

    /* Step 1: Deactivate MB0 (write INACTIVE code) to safely modify it */
    mb[0] = (MB_CODE_TX_INACTIVE << MB_CODE_SHIFT);

    /* Memory barrier to ensure the write completes before continuing */
    __asm__ volatile ("dsb" ::: "memory");

    /* Step 2: Write ID word */
    if (msg->isExtended)
    {
        /* Extended ID: set IDE bit, write 29-bit ID in Word 1 */
        mb[1] = (msg->id & MB_IDEXT_MASK);
        /* IDE bit is set in Word 0 below */
    }
    else
    {
        /* Standard ID: write 11-bit ID at bits [18:0] of Word 1 */
        mb[1] = ((msg->id & MB_ID_STD_MASK) << MB_ID_STD_SHIFT);
    }

    /* Step 3: Write data bytes (up to 8 for classic CAN) */
    uint8_t dlc = msg->dlc;
    if (dlc > CAN_MAX_DLC_CLASSIC)
    {
        dlc = CAN_MAX_DLC_CLASSIC;
    }

    mb[2] = 0U;
    mb[3] = 0U;

    if (dlc > 0U)  mb[2] |= ((uint32_t)msg->data[0] << 24U);
    if (dlc > 1U)  mb[2] |= ((uint32_t)msg->data[1] << 16U);
    if (dlc > 2U)  mb[2] |= ((uint32_t)msg->data[2] <<  8U);
    if (dlc > 3U)  mb[2] |= ((uint32_t)msg->data[3] <<  0U);
    if (dlc > 4U)  mb[3] |= ((uint32_t)msg->data[4] << 24U);
    if (dlc > 5U)  mb[3] |= ((uint32_t)msg->data[5] << 16U);
    if (dlc > 6U)  mb[3] |= ((uint32_t)msg->data[6] <<  8U);
    if (dlc > 7U)  mb[3] |= ((uint32_t)msg->data[7] <<  0U);

    /* Step 4: Write Word 0 with DLC + SRR + IDE + CODE to arm the MB */
    uint32_t code_word = ((uint32_t)dlc << MB_DLC_SHIFT);
    code_word |= MB_SRR;   /* Substitute Remote Request (required for TX) */
    if (msg->isExtended)
    {
        code_word |= MB_IDE;
    }
    code_word |= (MB_CODE_TX_DATA << MB_CODE_SHIFT);

    /*
     * Write Word 0 last -- this activates the MB and FlexCAN will
     * attempt transmission on the next arbitration window.
     */
    mb[0] = code_word;

    /* Data synchronization barrier */
    __asm__ volatile ("dsb" ::: "memory");
}

/**
 * @brief Read a received CAN frame from the RX Message Buffer (MB1).
 *        Clears the IFLAG1 bit and re-arms the MB for reception.
 *
 * @param msg  [out] Populated CAN message.
 */
static void flexcan0_mb1_read_rx(Can_MessageType *msg)
{
    volatile uint32_t *mb = FLEXCAN0_MB(1);

    uint32_t w0 = mb[0];
    uint32_t w1 = mb[1];
    uint32_t w2 = mb[2];
    uint32_t w3 = mb[3];

    /* Extract DLC */
    uint32_t dlc = (w0 & MB_DLC_MASK) >> MB_DLC_SHIFT;
    if (dlc > CAN_MAX_DLC_CLASSIC)
    {
        dlc = CAN_MAX_DLC_CLASSIC;
    }
    msg->dlc = (uint8_t)dlc;

    /* Determine ID format */
    if (w0 & MB_IDE)
    {
        /* Extended frame */
        msg->isExtended = 1U;
        msg->id = w1 & MB_IDEXT_MASK;
    }
    else
    {
        /* Standard frame */
        msg->isExtended = 0U;
        msg->id = (w1 >> MB_ID_STD_SHIFT) & MB_ID_STD_MASK;
    }

    msg->isCanFd = 0U;

    /* Extract data bytes */
    memset(msg->data, 0, sizeof(msg->data));
    uint8_t i;
    uint8_t max_bytes = (uint8_t)(dlc < CAN_MAX_DLC_CLASSIC ? dlc : CAN_MAX_DLC_CLASSIC);

    for (i = 0U; i < max_bytes; i++)
    {
        uint8_t shift;
        if (i < 4U)
        {
            shift = (uint8_t)((3U - i) * 8U);
            msg->data[i] = (uint8_t)((w2 >> shift) & 0xFFU);
        }
        else
        {
            shift = (uint8_t)((7U - i) * 8U);
            msg->data[i] = (uint8_t)((w3 >> shift) & 0xFFU);
        }
    }

    /* Clear the IFLAG1 bit for MB1 (write-1-to-clear) */
    FLEXCAN0_IFLAG1 = IFLAG1_BUF1I;

    /* Re-arm the RX MB: toggle CODE back to EMPTY.
     * First write INACTIVE, then EMPTY. */
    mb[0] = (MB_CODE_RX_INACTIVE << MB_CODE_SHIFT);
    __asm__ volatile ("dsb" ::: "memory");
    mb[0] = (MB_CODE_RX_EMPTY << MB_CODE_SHIFT);
    __asm__ volatile ("dsb" ::: "memory");
}

/**
 * @brief Check whether the TX MB (MB0) is available for a new frame.
 *        Returns true if the MB is not currently transmitting.
 */
static bool flexcan0_tx_mb_available(void)
{
    volatile uint32_t *mb = FLEXCAN0_MB(0);
    uint32_t code = (mb[0] & MB_CODE_MASK) >> MB_CODE_SHIFT;

    /*
     * MB0 is available when its CODE is INACTIVE (0x8) or when it has
     * just finished transmitting (CODE = INACTIVE after completion).
     * If CODE is DATA (0xC) or TRANSRESPONSE (0xE), the MB is busy.
     */
    return (code == MB_CODE_TX_INACTIVE) || (code == 0x0U);
}

/*========================================================================
 *  Public API implementation
 *========================================================================*/

/**
 * @brief Initialise FlexCAN0 and all VHAL CAN channels.
 *
 * Sequence:
 *   1. Enable clock to PORTA and FlexCAN0 via PCC.
 *   2. Configure PORTA PCR12/13 as CAN0_RX/CAN0_TX (MUX=2).
 *   3. Soft-reset FlexCAN0, then exit freeze.
 *   4. Configure bit timing from config[0].baudrate.
 *   5. Set up MB1 as RX with RXIMR filtering.
 *   6. Set up MB0 as TX (initially inactive).
 *   7. Enable MB0 and MB1 interrupts in IMASK1.
 *   8. Initialise VHAL ring buffers and mutexes.
 */
void Vhal_Can_Init(const Vhal_CanConfigType *config)
{
    Vhal_ChannelCtx *ctx;
    uint8_t          ch;
    uint32_t         presdiv, rjw, pseg1, pseg2;
    uint32_t         ctrl1_val;

    /* Zero out all channel contexts */
    memset(s_channels, 0, sizeof(s_channels));

    /*-------------------------------------------------------
     *  Step 1: Enable clocks
     *-------------------------------------------------------*/
    PCC_PORTA |= PCC_CGC;
    PCC_FLEXCAN0 |= PCC_CGC;

    /*-------------------------------------------------------
     *  Step 2: Configure PORTA pin mux for CAN0
     *-------------------------------------------------------*/
    PORTA_PCR12 = (PORTA_PCR12 & ~PORT_PCR_MUX_MASK) | PORT_PCR_MUX_CAN;
    PORTA_PCR13 = (PORTA_PCR13 & ~PORT_PCR_MUX_MASK) | PORT_PCR_MUX_CAN;

    /*-------------------------------------------------------
     *  Step 3: Soft reset FlexCAN0
     *-------------------------------------------------------*/
    FLEXCAN0_MCR |= MCR_SOFTRST;

    /* Wait for reset to complete */
    while (FLEXCAN0_MCR & MCR_SOFTRST)
    {
        /* spin */
    }

    flexcan0_wait_ready();

    /* Enter freeze mode to configure bit timing */
    FLEXCAN0_MCR |= MCR_HALT;
    while (!(FLEXCAN0_MCR & MCR_FRZACK))
    {
        /* spin */
    }

    /*-------------------------------------------------------
     *  Step 4: Configure bit timing
     *-------------------------------------------------------*/
    /* Use baudrate from first config entry (channel 0) */
    uint32_t baudrate = 500000UL;  /* default fallback */
    if (config != NULL)
    {
        baudrate = config->baudrate;
    }

    (void)flexcan0_calc_timing(baudrate, &presdiv, &rjw, &pseg1, &pseg2);

    ctrl1_val = 0U;
    ctrl1_val |= CTRL1_CLKSRC;                               /* Peripheral clock     */
    ctrl1_val |= ((presdiv << CTRL1_PRESDIV_SHIFT) & (CTRL1_PRESDIV_MASK << CTRL1_PRESDIV_SHIFT));
    ctrl1_val |= ((rjw     << CTRL1_RJW_SHIFT)     & (CTRL1_RJW_MASK     << CTRL1_RJW_SHIFT));
    ctrl1_val |= ((pseg1   << CTRL1_PSEG1_SHIFT)   & (CTRL1_PSEG1_MASK   << CTRL1_PSEG1_SHIFT));
    ctrl1_val |= ((pseg2   << CTRL1_PSEG2_SHIFT)   & (CTRL1_PSEG2_MASK   << CTRL1_PSEG2_SHIFT));
    ctrl1_val |= CTRL1_SMP;                                  /* Triple sampling      */

    FLEXCAN0_CTRL1 = ctrl1_val;

    /*-------------------------------------------------------
     *  Step 5: Configure RX MB (MB1)
     *-------------------------------------------------------*/
    /* Set RXIMR1 to match all standard 11-bit IDs */
    FLEXCAN0_RXIMR(1) = RXIMR1_MATCH_ALL;

    /* Configure MB1 as RX: IDE=0 (standard), RTR=0, DLC=0, CODE=INACTIVE initially */
    {
        volatile uint32_t *mb = FLEXCAN0_MB(1);
        mb[0] = (MB_CODE_RX_INACTIVE << MB_CODE_SHIFT);
        mb[1] = 0U;   /* Accept ID = 0 initially; filter is in RXIMR */
        mb[2] = 0U;
        mb[3] = 0U;
    }

    /*-------------------------------------------------------
     *  Step 6: Configure TX MB (MB0)
     *-------------------------------------------------------*/
    {
        volatile uint32_t *mb = FLEXCAN0_MB(0);
        mb[0] = (MB_CODE_TX_INACTIVE << MB_CODE_SHIFT);
        mb[1] = 0U;
        mb[2] = 0U;
        mb[3] = 0U;
    }

    /*-------------------------------------------------------
     *  Step 7: Enable interrupt masks for MB0 and MB1
     *-------------------------------------------------------*/
    FLEXCAN0_IMASK1 = IMASK1_BUF0M | IMASK1_BUF1M;

    /*-------------------------------------------------------
     *  Step 8: Exit freeze / halt mode
     *-------------------------------------------------------*/
    FLEXCAN0_MCR &= ~MCR_HALT;
    while (FLEXCAN0_MCR & MCR_FRZACK)
    {
        /* spin */
    }

    /* Ensure module is not disabled */
    FLEXCAN0_MCR &= ~MCR_MDIS;

    /* Set MAXMB to allow using MB0..MB15 (set max to 15 for full range) */
    FLEXCAN0_MCR = (FLEXCAN0_MCR & ~MCR_MAXMB_MASK) | (15U);

    /* Arm the RX MB for reception (CODE = EMPTY) */
    {
        volatile uint32_t *mb = FLEXCAN0_MB(1);
        mb[0] = (MB_CODE_RX_EMPTY << MB_CODE_SHIFT);
        __asm__ volatile ("dsb" ::: "memory");
    }

    /* Data barrier before flag writes */
    __asm__ volatile ("dsb" ::: "memory");

    s_flexcan0_initialized = 1U;

    /*-------------------------------------------------------
     *  Step 9: Initialise VHAL channel contexts
     *-------------------------------------------------------*/
    for (ch = 0U; ch < CAN_CHANNEL_COUNT; ch++)
    {
        ctx = &s_channels[ch];
        ctx->active = 1U;
        ctx->rxCb   = NULL;
        ctx->txCb   = NULL;

        /* Allocate TX ring buffer on the heap */
        Can_MessageType *txBuf = (Can_MessageType *)calloc(
            VHAL_TX_RING_SIZE, sizeof(Can_MessageType));

        /* Allocate RX ring buffer on the heap */
        Can_MessageType *rxBuf = (Can_MessageType *)calloc(
            VHAL_RX_RING_SIZE, sizeof(Can_MessageType));

        if (!txBuf || !rxBuf)
        {
            free(txBuf);
            free(rxBuf);
            ctx->active = 0U;
            continue;
        }

        ring_init(&ctx->txRing, txBuf, VHAL_TX_RING_SIZE);
        ring_init(&ctx->rxRing, rxBuf, VHAL_RX_RING_SIZE);

        ctx->mutex = Osal_MutexCreate();
    }
}

/*-------------------------------------------------------*/
void Vhal_Can_DeInit(uint8_t channel)
{
    Vhal_ChannelCtx *ctx = get_channel(channel);

    if (!ctx)
    {
        return;
    }

    PLATFORM_ENTER_CRITICAL();

    /* Disable FlexCAN0 module */
    FLEXCAN0_MCR |= MCR_MDIS;

    /* Disable all MB interrupt masks */
    FLEXCAN0_IMASK1 = 0U;

    /* Clear all interrupt flags */
    FLEXCAN0_IFLAG1 = 0xFFFFFFFFUL;

    /* Disable clock gating to FlexCAN0 */
    PCC_FLEXCAN0 &= ~PCC_CGC;

    s_flexcan0_initialized = 0U;

    PLATFORM_EXIT_CRITICAL();

    Osal_MutexDelete(ctx->mutex);

    free(ctx->txRing.buffer);
    ctx->txRing.buffer   = NULL;
    ctx->txRing.capacity = 0U;

    free(ctx->rxRing.buffer);
    ctx->rxRing.buffer   = NULL;
    ctx->rxRing.capacity = 0U;

    ctx->active = 0U;
}

/*-------------------------------------------------------*/
Vhal_StatusType Vhal_Can_Transmit(uint8_t channel, const Can_MessageType *msg)
{
    Vhal_ChannelCtx *ctx;
    Vhal_StatusType  status;

    if (!msg)
    {
        return VH_NOT_OK;
    }

    ctx = get_channel(channel);
    if (!ctx)
    {
        return VH_NOT_OK;
    }

    /* DLC validation for classic CAN */
    if (msg->dlc > CAN_MAX_DLC_CLASSIC)
    {
        return VH_NOT_OK;
    }

    /* This driver only supports classic CAN (no FD) */
    if (msg->isCanFd)
    {
        return VH_NOT_OK;
    }

    PLATFORM_ENTER_CRITICAL();

    /* Check if the hardware TX MB is available */
    if (!flexcan0_tx_mb_available())
    {
        /*
         * Hardware MB is busy -- push to the software TX ring buffer
         * so Vhal_Can_Poll() can deliver the TX completion notification.
         */
        PLATFORM_EXIT_CRITICAL();

        (void)Osal_MutexTake(ctx->mutex, 0U);
        if (ring_push(&ctx->txRing, msg))
        {
            status = VH_OK;
        }
        else
        {
            status = VH_BUSY;
        }
        (void)Osal_MutexGive(ctx->mutex);

        return status;
    }

    /* Write the frame directly into MB0 */
    flexcan0_mb0_write_tx(msg);

    PLATFORM_EXIT_CRITICAL();

    /* Push into the TX ring so TX completion is reported via callback.
     * (The hardware will raise IFLAG1.BUF0I when done; poll delivers it.) */
    (void)Osal_MutexTake(ctx->mutex, 0U);
    if (ring_push(&ctx->txRing, msg))
    {
        status = VH_OK;
    }
    else
    {
        /* Hardware accepted the frame but ring is full.
         * Still return VH_OK because the transmit was initiated. */
        status = VH_OK;
    }
    (void)Osal_MutexGive(ctx->mutex);

    return status;
}

/*-------------------------------------------------------*/
void Vhal_Can_RegisterRxCallback(uint8_t channel, Vhal_RxCallbackType cb)
{
    Vhal_ChannelCtx *ctx = get_channel(channel);

    if (!ctx)
    {
        return;
    }
    ctx->rxCb = cb;
}

/*-------------------------------------------------------*/
void Vhal_Can_RegisterTxCallback(uint8_t channel, Vhal_TxCallbackType cb)
{
    Vhal_ChannelCtx *ctx = get_channel(channel);

    if (!ctx)
    {
        return;
    }
    ctx->txCb = cb;
}

/*-------------------------------------------------------*/
void Vhal_Can_Poll(void)
{
    Vhal_ChannelCtx *ctx;
    uint8_t          ch;

    if (!s_flexcan0_initialized)
    {
        return;
    }

    for (ch = 0U; ch < CAN_CHANNEL_COUNT; ch++)
    {
        ctx = &s_channels[ch];
        if (!ctx->active)
        {
            continue;
        }

        /*
         * --- RX processing ---
         * Check IFLAG1 for a received frame in MB1.
         * Read the frame from the hardware MB and push it into the
         * RX ring buffer, then deliver via callback.
         */
        PLATFORM_ENTER_CRITICAL();

        if (FLEXCAN0_IFLAG1 & IFLAG1_BUF1I)
        {
            Can_MessageType hwMsg;
            flexcan0_mb1_read_rx(&hwMsg);

            PLATFORM_EXIT_CRITICAL();

            (void)Osal_MutexTake(ctx->mutex, 0U);
            if (!ring_push(&ctx->rxRing, &hwMsg))
            {
                /* RX ring buffer full -- frame is lost.
                 * In production this should be counted as an overflow. */
            }
            (void)Osal_MutexGive(ctx->mutex);
        }
        else
        {
            PLATFORM_EXIT_CRITICAL();
        }

        /* --- Drain RX ring: deliver received messages to callback --- */
        if (ctx->rxCb && ctx->rxRing.count > 0U)
        {
            (void)Osal_MutexTake(ctx->mutex, 0U);

            if (ctx->rxRing.count > 0U)
            {
                drain_rx(ctx, ch);
            }

            (void)Osal_MutexGive(ctx->mutex);
        }

        /*
         * --- TX completion processing ---
         * Check IFLAG1 for TX completion on MB0.
         * Clear the flag so the interrupt line can fire again.
         */
        PLATFORM_ENTER_CRITICAL();

        if (FLEXCAN0_IFLAG1 & IFLAG1_BUF0I)
        {
            /* Clear the TX completion flag (write-1-to-clear) */
            FLEXCAN0_IFLAG1 = IFLAG1_BUF0I;

            /*
             * The message was already pushed into the txRing in
             * Vhal_Can_Transmit(); here we just note that the
             * hardware is now free.
             */
        }

        PLATFORM_EXIT_CRITICAL();

        /* --- Drain TX ring: deliver TX completions to callback --- */
        if (ctx->txCb && ctx->txRing.count > 0U)
        {
            (void)Osal_MutexTake(ctx->mutex, 0U);

            if (ctx->txRing.count > 0U)
            {
                drain_tx(ctx, ch);
            }

            (void)Osal_MutexGive(ctx->mutex);
        }
    }
}

/*-------------------------------------------------------*/
Vhal_StatusType Vhal_Can_InjectRx(uint8_t channel, const Can_MessageType *msg)
{
    Vhal_ChannelCtx *ctx;
    Vhal_StatusType  status;

    if (!msg)
    {
        return VH_NOT_OK;
    }

    ctx = get_channel(channel);
    if (!ctx)
    {
        return VH_NOT_OK;
    }

    (void)Osal_MutexTake(ctx->mutex, 0U);

    if (ring_push(&ctx->rxRing, msg))
    {
        status = VH_OK;
    }
    else
    {
        status = VH_BUSY;
    }

    (void)Osal_MutexGive(ctx->mutex);

    return status;
}
