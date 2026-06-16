#include "hal/hal_can.h"
#include <stdint.h>
#include <string.h>

/*============================================================
 *  S32K144 FlexCAN0 HAL for bootloader
 *  Classic CAN only (no FD) — sufficient for UDS on CAN
 *============================================================*/

#define REG32(addr) (*(volatile uint32_t *)(addr))

/* FlexCAN0 base */
#define FLEXCAN0_BASE           (0x40024000UL)

#define FLEXCAN0_MCR            REG32(FLEXCAN0_BASE + 0x000UL)
#define FLEXCAN0_CTRL1          REG32(FLEXCAN0_BASE + 0x004UL)
#define FLEXCAN0_IMASK1         REG32(FLEXCAN0_BASE + 0x028UL)
#define FLEXCAN0_IFLAG1         REG32(FLEXCAN0_BASE + 0x030UL)

#define FLEXCAN0_MB_BASE        (FLEXCAN0_BASE + 0x080UL)
#define FLEXCAN0_MB(n)          ((volatile uint32_t *)(FLEXCAN0_MB_BASE + ((n) * 16UL)))

#define FLEXCAN0_RXIMR_BASE     (FLEXCAN0_BASE + 0x0880UL)
#define FLEXCAN0_RXIMR(n)       REG32(FLEXCAN0_RXIMR_BASE + ((n) * 4UL))

/* MCR bits */
#define MCR_MDIS                (1UL << 31)
#define MCR_FRZ                 (1UL << 30)
#define MCR_HALT                (1UL << 28)
#define MCR_NOTRDY              (1UL << 27)
#define MCR_SOFTRST             (1UL << 25)
#define MCR_FRZACK              (1UL << 24)
#define MCR_MAXMB_MASK          (0x0000007FU)

/* CTRL1 bits */
#define CTRL1_CLKSRC            (1UL << 13)
#define CTRL1_PRESDIV_MASK      (0xFFUL)
#define CTRL1_PRESDIV_SHIFT     (24U)
#define CTRL1_RJW_MASK          (0x03UL)
#define CTRL1_RJW_SHIFT         (22U)
#define CTRL1_PSEG1_MASK        (0x07UL)
#define CTRL1_PSEG1_SHIFT       (19U)
#define CTRL1_PSEG2_MASK        (0x07UL)
#define CTRL1_PSEG2_SHIFT       (16U)
#define CTRL1_SMP               (1UL << 7)

/* IFLAG1 */
#define IFLAG1_BUF0I            (1UL << 0)
#define IFLAG1_BUF1I            (1UL << 1)

/* MB field layout */
#define MB_CODE_SHIFT           (24U)
#define MB_SRR                  (1UL << 22U)
#define MB_IDE                  (1UL << 21U)
#define MB_RTR                  (1UL << 20U)
#define MB_DLC_SHIFT            (16U)
#define MB_ID_STD_SHIFT         (18U)
#define MB_ID_STD_MASK          (0x7FFUL)
#define MB_IDEXT_MASK           (0x1FFFFFFFUL)

#define MB_CODE_RX_INACTIVE     (0x0U)
#define MB_CODE_RX_EMPTY        (0x4U)
#define MB_CODE_RX_FULL         (0x2U)
#define MB_CODE_TX_INACTIVE     (0x8U)
#define MB_CODE_TX_DATA         (0xCU)

/* PCC registers */
#define PCC_FLEXCAN0_ADDR       (0x4006500CUL)
#define PCC_PORTA_ADDR          (0x40065024UL)
#define PCC_CGC                 (1UL << 31UL)
#define PCC_FLEXCAN0            REG32(PCC_FLEXCAN0_ADDR)
#define PCC_PORTA               REG32(PCC_PORTA_ADDR)

/* PORTA pin mux */
#define PORTA_PCR12_ADDR        (0x40049030UL)
#define PORTA_PCR13_ADDR        (0x40049034UL)
#define PORTA_PCR12             REG32(PORTA_PCR12_ADDR)
#define PORTA_PCR13             REG32(PORTA_PCR13_ADDR)
#define PORT_PCR_MUX_SHIFT      (8U)
#define PORT_PCR_MUX_MASK       (0x07UL << PORT_PCR_MUX_SHIFT)
#define PORT_PCR_MUX_CAN        (0x02UL << PORT_PCR_MUX_SHIFT)

#define RXIMR1_MATCH_ALL        (0x7FFUL)

static uint8_t s_can_initialized = 0U;

static void flexcan0_wait_ready(void)
{
    while (FLEXCAN0_MCR & MCR_NOTRDY) { }
}

int hal_can_init(const can_bitrate_config_t *config)
{
    uint32_t presdiv, rjw, pseg1, pseg2;
    uint32_t ctrl1_val;
    (void)config;

    /* Enable clocks */
    PCC_PORTA |= PCC_CGC;
    PCC_FLEXCAN0 |= PCC_CGC;

    /* Pin mux: PORTA PCR12=CAN0_RX, PCR13=CAN0_TX */
    PORTA_PCR12 = (PORTA_PCR12 & ~PORT_PCR_MUX_MASK) | PORT_PCR_MUX_CAN;
    PORTA_PCR13 = (PORTA_PCR13 & ~PORT_PCR_MUX_MASK) | PORT_PCR_MUX_CAN;

    /* Soft reset */
    FLEXCAN0_MCR |= MCR_SOFTRST;
    while (FLEXCAN0_MCR & MCR_SOFTRST) { }
    flexcan0_wait_ready();

    /* Enter freeze for bit timing config */
    FLEXCAN0_MCR |= MCR_HALT;
    while (!(FLEXCAN0_MCR & MCR_FRZACK)) { }

    /* Bit timing: 500 kbps from 80 MHz peripheral clock, 16 TQ/bit */
    /* PRESDIV=9, PSEG1=13, PSEG2=2, SJW=1, TQ=16 */
    presdiv = 9U;
    rjw     = 1U;
    pseg1   = 13U;
    pseg2   = 2U;

    ctrl1_val  = CTRL1_CLKSRC;
    ctrl1_val |= (presdiv << CTRL1_PRESDIV_SHIFT);
    ctrl1_val |= (rjw     << CTRL1_RJW_SHIFT);
    ctrl1_val |= (pseg1   << CTRL1_PSEG1_SHIFT);
    ctrl1_val |= (pseg2   << CTRL1_PSEG2_SHIFT);
    ctrl1_val |= CTRL1_SMP;
    FLEXCAN0_CTRL1 = ctrl1_val;

    /* RX MB (MB1) */
    FLEXCAN0_RXIMR(1) = RXIMR1_MATCH_ALL;
    {
        volatile uint32_t *mb = FLEXCAN0_MB(1);
        mb[0] = (MB_CODE_RX_INACTIVE << MB_CODE_SHIFT);
        mb[1] = 0U;
        mb[2] = 0U;
        mb[3] = 0U;
    }

    /* TX MB (MB0) */
    {
        volatile uint32_t *mb = FLEXCAN0_MB(0);
        mb[0] = (MB_CODE_TX_INACTIVE << MB_CODE_SHIFT);
        mb[1] = 0U;
        mb[2] = 0U;
        mb[3] = 0U;
    }

    /* Enable MB0/MB1 interrupt masks */
    FLEXCAN0_IMASK1 = IFLAG1_BUF0I | IFLAG1_BUF1I;

    /* Exit freeze */
    FLEXCAN0_MCR &= ~MCR_HALT;
    while (FLEXCAN0_MCR & MCR_FRZACK) { }
    FLEXCAN0_MCR &= ~MCR_MDIS;
    FLEXCAN0_MCR = (FLEXCAN0_MCR & ~MCR_MAXMB_MASK) | 15U;

    /* Arm RX MB */
    {
        volatile uint32_t *mb = FLEXCAN0_MB(1);
        mb[0] = (MB_CODE_RX_EMPTY << MB_CODE_SHIFT);
    }

    s_can_initialized = 1U;
    return 0;
}

int hal_can_send(const can_frame_t *frame, uint32_t timeout_ms)
{
    volatile uint32_t *mb;
    uint32_t code_word;
    uint8_t dlc;
    (void)timeout_ms;

    if (!s_can_initialized || !frame) return -1;

    /* Wait for TX MB available */
    mb = FLEXCAN0_MB(0);
    {
        uint32_t code;
        do {
            code = (mb[0] >> MB_CODE_SHIFT) & 0xFU;
        } while (code == MB_CODE_TX_DATA || code == 0xEU);
    }

    /* Deactivate first */
    mb[0] = (MB_CODE_TX_INACTIVE << MB_CODE_SHIFT);
    __asm__ volatile ("dsb" ::: "memory");

    /* Write ID */
    if (frame->extended) {
        mb[1] = frame->id & MB_IDEXT_MASK;
    } else {
        mb[1] = (frame->id & MB_ID_STD_MASK) << MB_ID_STD_SHIFT;
    }

    /* Write data */
    dlc = frame->dlc;
    if (dlc > 8U) dlc = 8U;
    mb[2] = 0U;
    mb[3] = 0U;
    if (dlc > 0U) mb[2] |= ((uint32_t)frame->data[0] << 24U);
    if (dlc > 1U) mb[2] |= ((uint32_t)frame->data[1] << 16U);
    if (dlc > 2U) mb[2] |= ((uint32_t)frame->data[2] <<  8U);
    if (dlc > 3U) mb[2] |= ((uint32_t)frame->data[3] <<  0U);
    if (dlc > 4U) mb[3] |= ((uint32_t)frame->data[4] << 24U);
    if (dlc > 5U) mb[3] |= ((uint32_t)frame->data[5] << 16U);
    if (dlc > 6U) mb[3] |= ((uint32_t)frame->data[6] <<  8U);
    if (dlc > 7U) mb[3] |= ((uint32_t)frame->data[7] <<  0U);

    /* Arm TX */
    code_word  = ((uint32_t)dlc << MB_DLC_SHIFT);
    code_word |= MB_SRR;
    if (frame->extended) code_word |= MB_IDE;
    code_word |= (MB_CODE_TX_DATA << MB_CODE_SHIFT);
    mb[0] = code_word;
    __asm__ volatile ("dsb" ::: "memory");

    return 0;
}

int hal_can_recv(can_frame_t *frame, uint32_t timeout_ms)
{
    volatile uint32_t *mb;
    uint32_t w0, w1, w2, w3;
    uint32_t dlc;
    (void)timeout_ms;

    if (!s_can_initialized || !frame) return -1;

    if (!(FLEXCAN0_IFLAG1 & IFLAG1_BUF1I)) {
        return -1;  /* No frame */
    }

    mb = FLEXCAN0_MB(1);
    w0 = mb[0];
    w1 = mb[1];
    w2 = mb[2];
    w3 = mb[3];

    dlc = (w0 >> MB_DLC_SHIFT) & 0xFU;
    if (dlc > 8U) dlc = 8U;
    frame->dlc = (uint8_t)dlc;

    if (w0 & MB_IDE) {
        frame->extended = 1U;
        frame->id = w1 & MB_IDEXT_MASK;
    } else {
        frame->extended = 0U;
        frame->id = (w1 >> MB_ID_STD_SHIFT) & MB_ID_STD_MASK;
    }

    memset(frame->data, 0, sizeof(frame->data));
    {
        uint8_t i, max_b = (uint8_t)(dlc < 8U ? dlc : 8U);
        for (i = 0U; i < max_b; i++) {
            uint8_t shift = (uint8_t)((i < 4U) ? ((3U - i) * 8U) : ((7U - i) * 8U));
            frame->data[i] = (uint8_t)(((i < 4U) ? w2 : w3) >> shift) & 0xFFU;
        }
    }

    /* Clear flag and re-arm */
    FLEXCAN0_IFLAG1 = IFLAG1_BUF1I;
    mb[0] = (MB_CODE_RX_INACTIVE << MB_CODE_SHIFT);
    __asm__ volatile ("dsb" ::: "memory");
    mb[0] = (MB_CODE_RX_EMPTY << MB_CODE_SHIFT);
    __asm__ volatile ("dsb" ::: "memory");

    return 0;
}

int hal_can_set_filter(uint32_t id, uint32_t mask, uint8_t extended)
{
    (void)id;
    (void)extended;
    /* RXIMR1 already set to match all in init; override if needed */
    FLEXCAN0_RXIMR(1) = mask;
    return 0;
}

int hal_can_deinit(void)
{
    if (!s_can_initialized) return 0;

    /* Halt FlexCAN (enter freeze mode) */
    FLEXCAN0_MCR |= MCR_HALT;
    while (!(FLEXCAN0_MCR & MCR_FRZACK)) { }

    /* Disable module */
    FLEXCAN0_MCR |= MCR_MDIS;

    s_can_initialized = 0U;
    return 0;
}
