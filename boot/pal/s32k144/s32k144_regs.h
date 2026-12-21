/*
 * aboot - self-contained S32K144 register definitions.
 *
 * Only the registers used by the PAL are defined here.  Addresses and bit
 * positions were checked against the reference SDK header
 * (UDS_S32K144_Bootloader-master/SDK/platform/devices/S32K144/include/S32K144.h).
 */
#ifndef ABOOT_S32K144_REGS_H
#define ABOOT_S32K144_REGS_H

#include <stdint.h>

/* ------------------------------------------------------------------------- */
/* Module base addresses                                                     */
/* ------------------------------------------------------------------------- */
#define S32K144_MSCM_BASE       0x40001000UL
#define S32K144_FTFC_BASE       0x40020000UL
#define S32K144_CAN0_BASE       0x40024000UL
#define S32K144_SIM_BASE        0x40048000UL
#define S32K144_PORTA_BASE      0x40049000UL
#define S32K144_PORTD_BASE      0x4004C000UL
#define S32K144_PORTE_BASE      0x4004D000UL
#define S32K144_WDOG_BASE       0x40052000UL
#define S32K144_SCG_BASE        0x40064000UL
#define S32K144_PCC_BASE        0x40065000UL
#define S32K144_PTD_BASE        0x400FF0C0UL
#define S32K144_PTE_BASE        0x400FF100UL

#define S32K144_SYSTICK_BASE    0xE000E010UL
#define S32K144_SCB_VTOR_ADDR   0xE000ED08UL
#define S32K144_SCB_AIRCR_ADDR  0xE000ED0CUL

/* ------------------------------------------------------------------------- */
/* Register layouts (only fields needed through the accessed offset)         */
/* ------------------------------------------------------------------------- */
typedef struct {
    volatile uint8_t  FSTAT;
    volatile uint8_t  FCNFG;
    volatile const uint8_t FSEC;
    volatile const uint8_t FOPT;
    volatile uint8_t  FCCOB[12];
    volatile uint8_t  FPROT[4];
    uint8_t           reserved0[2];
    volatile uint8_t  FEPROT;
    volatile uint8_t  FDPROT;
    uint8_t           reserved1[20];
    volatile const uint8_t FCSESTAT;
    uint8_t           reserved2;
    volatile uint8_t  FERSTAT;
    volatile uint8_t  FERCNFG;
} s32k144_ftfc_t;

typedef struct {
    volatile const uint32_t VERID;
    volatile const uint32_t PARAM;
    uint32_t           reserved0[2];
    volatile const uint32_t CSR;
    volatile uint32_t  RCCR;
    volatile uint32_t  VCCR;
    volatile uint32_t  HCCR;
    volatile uint32_t  CLKOUTCNFG;
    uint32_t           reserved1[55];
    volatile uint32_t  SOSCCSR;
    volatile uint32_t  SOSCDIV;
    volatile uint32_t  SOSCCFG;
    uint32_t           reserved2[61];
    volatile uint32_t  SIRCCSR;
    volatile uint32_t  SIRCDIV;
    volatile uint32_t  SIRCCFG;
} s32k144_scg_t;

typedef struct {
    uint32_t           reserved0;
    volatile uint32_t  CHIPCTL;
} s32k144_sim_t;

typedef struct {
    volatile uint32_t  PCCn[128];
} s32k144_pcc_t;

typedef struct {
    volatile uint32_t  PCR[32];
} s32k144_port_t;

typedef struct {
    volatile uint32_t  PDOR;
    volatile uint32_t  PSOR;
    volatile uint32_t  PCOR;
    volatile uint32_t  PTOR;
    volatile const uint32_t PDIR;
    volatile uint32_t  PDDR;
    volatile uint32_t  PIDR;
} s32k144_gpio_t;

typedef struct {
    volatile uint32_t  MCR;
    volatile uint32_t  CTRL1;
    volatile uint32_t  TIMER;
    uint32_t           reserved0;
    volatile uint32_t  RXMGMASK;
    volatile uint32_t  RX14MASK;
    volatile uint32_t  RX15MASK;
    volatile uint32_t  ECR;
    volatile uint32_t  ESR1;
    uint32_t           reserved1;
    volatile uint32_t  IMASK1;
    uint32_t           reserved2;
    volatile uint32_t  IFLAG1;
    volatile uint32_t  CTRL2;
    volatile const uint32_t ESR2;
    uint32_t           reserved3[2];
    volatile const uint32_t CRCR;
    volatile uint32_t  RXFGMASK;
    volatile const uint32_t RXFIR;
    volatile uint32_t  CBT;
    uint32_t           reserved4[11];
    volatile uint32_t  RAMn[128];
} s32k144_can_t;

typedef struct {
    volatile uint32_t  CS;
    volatile uint32_t  CNT;
    volatile uint32_t  TOVAL;
    volatile uint32_t  WIN;
} s32k144_wdog_t;

typedef struct {
    uint32_t           reserved[256];
    volatile uint32_t  OCMDR[3];
} s32k144_mscm_t;

typedef struct {
    volatile uint32_t  CSR;
    volatile uint32_t  RVR;
    volatile uint32_t  CVR;
    volatile const uint32_t CALIB;
} s32k144_systick_t;

#define S32K144_FTFC     ((volatile s32k144_ftfc_t *)(uintptr_t)S32K144_FTFC_BASE)
#define S32K144_SCG      ((volatile s32k144_scg_t *)(uintptr_t)S32K144_SCG_BASE)
#define S32K144_SIM      ((volatile s32k144_sim_t *)(uintptr_t)S32K144_SIM_BASE)
#define S32K144_PCC      ((volatile s32k144_pcc_t *)(uintptr_t)S32K144_PCC_BASE)
#define S32K144_PORTD    ((volatile s32k144_port_t *)(uintptr_t)S32K144_PORTD_BASE)
#define S32K144_PORTE    ((volatile s32k144_port_t *)(uintptr_t)S32K144_PORTE_BASE)
#define S32K144_PTD      ((volatile s32k144_gpio_t *)(uintptr_t)S32K144_PTD_BASE)
#define S32K144_PTE      ((volatile s32k144_gpio_t *)(uintptr_t)S32K144_PTE_BASE)
#define S32K144_CAN0     ((volatile s32k144_can_t *)(uintptr_t)S32K144_CAN0_BASE)
#define S32K144_WDOG     ((volatile s32k144_wdog_t *)(uintptr_t)S32K144_WDOG_BASE)
#define S32K144_MSCM     ((volatile s32k144_mscm_t *)(uintptr_t)S32K144_MSCM_BASE)
#define S32K144_SYSTICK  ((volatile s32k144_systick_t *)(uintptr_t)S32K144_SYSTICK_BASE)
#define S32K144_SCB_VTOR \
    (*(volatile uint32_t *)(uintptr_t)S32K144_SCB_VTOR_ADDR)
#define S32K144_SCB_AIRCR \
    (*(volatile uint32_t *)(uintptr_t)S32K144_SCB_AIRCR_ADDR)

/* ------------------------------------------------------------------------- */
/* MSCM OCMDR - prefetch disable field OCM1 = bits 5:4                       */
/* ------------------------------------------------------------------------- */
#define S32K144_OCMDR_OCM1_MASK    0x30UL
#define S32K144_OCMDR_OCM1_OFF     0x30UL

/* ------------------------------------------------------------------------- */
/* SCG                                                                       */
/* ------------------------------------------------------------------------- */
#define S32K144_SCG_SCS_MASK       0x0F000000UL
#define S32K144_SCG_SCS_SHIFT      24U
#define S32K144_SCG_SCS_SIRC       0x02UL

#define S32K144_SCG_SIRCCSR_SIRCEN_MASK    0x00000001UL
#define S32K144_SCG_SIRCCSR_SIRCSTEN_MASK  0x00000002UL
#define S32K144_SCG_SIRCCSR_SIRCLPEN_MASK  0x00000004UL
#define S32K144_SCG_SIRCCSR_SIRCVLD_MASK   0x01000000UL
#define S32K144_SCG_SIRCCFG_RANGE_HIGH     0x00000001UL
#define S32K144_SCG_SIRCDIV_DIV1           0x00000001UL
#define S32K144_SCG_SIRCDIV_DIV2           0x00000100UL

/* ------------------------------------------------------------------------- */
/* PCC                                                                       */
/* ------------------------------------------------------------------------- */
#define S32K144_PCC_INDEX_FTFC        32U
#define S32K144_PCC_INDEX_FLEXCAN0    36U
#define S32K144_PCC_INDEX_PORTA       73U
#define S32K144_PCC_INDEX_PORTD       76U
#define S32K144_PCC_INDEX_PORTE       77U

#define S32K144_PCC_PCS_MASK          0x07000000UL
#define S32K144_PCC_PCS_SHIFT         24U
#define S32K144_PCC_CGC_MASK          0x40000000UL
#define S32K144_PCC_PCS_OFF           0x00UL
#define S32K144_PCC_PCS_SOSC          0x01UL
#define S32K144_PCC_PCS_SIRC          0x02UL
#define S32K144_PCC_PCS_FIRC          0x03UL
#define S32K144_PCC_PCS_SPLL          0x06UL

/* ------------------------------------------------------------------------- */
/* SIM                                                                       */
/* ------------------------------------------------------------------------- */
#define S32K144_SIM_CHIPCTL_SRAMU_RETEN_MASK 0x00100000UL
#define S32K144_SIM_CHIPCTL_SRAML_RETEN_MASK 0x00200000UL

/* ------------------------------------------------------------------------- */
/* PORT / GPIO                                                               */
/* ------------------------------------------------------------------------- */
#define S32K144_PORT_PCR_MUX_MASK          0x00000700UL
#define S32K144_PORT_PCR_MUX_SHIFT         8U
#define S32K144_PORT_PCR_MUX_GPIO          0x01UL
#define S32K144_PORT_PCR_MUX_ALT5          0x05UL
#define S32K144_PORT_PCR_PE_MASK           0x00000002UL
#define S32K144_PORT_PCR_PS_MASK           0x00000001UL
#define S32K144_PORT_PCR_PFE_MASK          0x00000010UL
#define S32K144_PORT_PCR_DSE_MASK          0x00000040UL

#define S32K144_GPIO_PORTR_SHIFT           0U
#define S32K144_GPIO_BIT_PTD0              (1UL << 0U)

/* ------------------------------------------------------------------------- */
/* FTFC                                                                      */
/* ------------------------------------------------------------------------- */
#define S32K144_FTFC_FSTAT_MGSTAT0_MASK    0x01U
#define S32K144_FTFC_FSTAT_FPVIOL_MASK     0x10U
#define S32K144_FTFC_FSTAT_ACCERR_MASK     0x20U
#define S32K144_FTFC_FSTAT_RDCOLERR_MASK   0x40U
#define S32K144_FTFC_FSTAT_CCIF_MASK       0x80U
#define S32K144_FTFC_FSTAT_ERROR_MASK      0x71U
#define S32K144_FTFC_FSTAT_CLEAR_MASK      0x70U

#define S32K144_FTFC_CMD_ERASE_SECTOR      0x09U
#define S32K144_FTFC_CMD_PROGRAM_PHRASE    0x07U

/* ------------------------------------------------------------------------- */
/* WDOG                                                                      */
/* ------------------------------------------------------------------------- */
#define S32K144_WDOG_UNLOCK_VALUE          0xD928C520UL
#define S32K144_WDOG_REFRESH_VALUE         0xB480A602UL

#define S32K144_WDOG_CS_STOP_MASK          0x0001UL
#define S32K144_WDOG_CS_WAIT_MASK          0x0002UL
#define S32K144_WDOG_CS_DBG_MASK           0x0004UL
#define S32K144_WDOG_CS_UPDATE_MASK        0x0020UL
#define S32K144_WDOG_CS_INT_MASK           0x0040UL
#define S32K144_WDOG_CS_EN_MASK            0x0080UL
#define S32K144_WDOG_CS_CLK_MASK           0x0300UL
#define S32K144_WDOG_CS_CLK_SHIFT          8U
#define S32K144_WDOG_CS_CLK_LPO            (0x01UL << S32K144_WDOG_CS_CLK_SHIFT)
#define S32K144_WDOG_CS_RCS_MASK           0x0400UL
#define S32K144_WDOG_CS_ULK_MASK           0x0800UL
#define S32K144_WDOG_CS_PRES_MASK          0x1000UL
#define S32K144_WDOG_CS_CMD32EN_MASK       0x2000UL
#define S32K144_WDOG_CS_FLG_MASK           0x4000UL
#define S32K144_WDOG_CS_WIN_MASK           0x8000UL

#define S32K144_WDOG_CS_DISABLE_VALUE      0x00002520UL
#define S32K144_WDOG_DEFAULT_TOVAL         0x00000400UL
#define S32K144_WDOG_ENABLED_TOVAL         0x0000EA60UL /* 60000 LPO cycles */

/* ------------------------------------------------------------------------- */
/* FlexCAN                                                                   */
/* ------------------------------------------------------------------------- */
#define S32K144_CAN_MCR_MAXMB_MASK         0x0000007FUL
#define S32K144_CAN_MCR_MAXMB_SHIFT        0U
#define S32K144_CAN_MCR_IDAM_MASK          0x00000300UL
#define S32K144_CAN_MCR_FDEN_MASK          0x00000800UL
#define S32K144_CAN_MCR_AEN_MASK           0x00001000UL
#define S32K144_CAN_MCR_DMA_MASK           0x00008000UL
#define S32K144_CAN_MCR_IRMQ_MASK          0x00010000UL
#define S32K144_CAN_MCR_LPMACK_MASK        0x00100000UL
#define S32K144_CAN_MCR_SUPV_MASK          0x00800000UL
#define S32K144_CAN_MCR_FRZACK_MASK        0x01000000UL
#define S32K144_CAN_MCR_SOFTRST_MASK       0x02000000UL
#define S32K144_CAN_MCR_NOTRDY_MASK        0x08000000UL
#define S32K144_CAN_MCR_HALT_MASK          0x10000000UL
#define S32K144_CAN_MCR_RFEN_MASK          0x20000000UL
#define S32K144_CAN_MCR_FRZ_MASK           0x40000000UL
#define S32K144_CAN_MCR_MDIS_MASK          0x80000000UL

#define S32K144_CAN_MAX_MB_COUNT           32U
#define S32K144_CAN_MAXMB_VALUE            (S32K144_CAN_MAX_MB_COUNT - 1U)

#define S32K144_CAN_CTRL1_PROPSEG_MASK     0x00000007UL
#define S32K144_CAN_CTRL1_PROPSEG_SHIFT    0U
#define S32K144_CAN_CTRL1_LOM_MASK         0x00000008UL
#define S32K144_CAN_CTRL1_LPB_MASK         0x00001000UL
#define S32K144_CAN_CTRL1_CLKSRC_MASK      0x00002000UL
#define S32K144_CAN_CTRL1_CLKSRC_SHIFT     13U
#define S32K144_CAN_CTRL1_PSEG2_MASK       0x00070000UL
#define S32K144_CAN_CTRL1_PSEG2_SHIFT      16U
#define S32K144_CAN_CTRL1_PSEG1_MASK       0x00380000UL
#define S32K144_CAN_CTRL1_PSEG1_SHIFT      19U
#define S32K144_CAN_CTRL1_RJW_MASK         0x00C00000UL
#define S32K144_CAN_CTRL1_RJW_SHIFT        22U
#define S32K144_CAN_CTRL1_PRESDIV_MASK     0xFF000000UL
#define S32K144_CAN_CTRL1_PRESDIV_SHIFT    24U

/* 16 tq at 8 MHz: sync(1) + PROPSEG(4+1) + PSEG1(4+1) + PSEG2(4+1). */
#define S32K144_CAN_CTRL1_CONFIG \
    (((4UL << S32K144_CAN_CTRL1_PROPSEG_SHIFT) & S32K144_CAN_CTRL1_PROPSEG_MASK) | \
     ((4UL << S32K144_CAN_CTRL1_PSEG2_SHIFT) & S32K144_CAN_CTRL1_PSEG2_MASK) | \
     ((4UL << S32K144_CAN_CTRL1_PSEG1_SHIFT) & S32K144_CAN_CTRL1_PSEG1_MASK) | \
     ((3UL << S32K144_CAN_CTRL1_RJW_SHIFT) & S32K144_CAN_CTRL1_RJW_MASK) | \
     ((1UL << S32K144_CAN_CTRL1_CLKSRC_SHIFT) & S32K144_CAN_CTRL1_CLKSRC_MASK))

#define S32K144_CAN_CS_DLC_MASK            0x000F0000UL
#define S32K144_CAN_CS_DLC_SHIFT           16U
#define S32K144_CAN_CS_RTR_MASK            0x00100000UL
#define S32K144_CAN_CS_IDE_MASK            0x00200000UL
#define S32K144_CAN_CS_SRR_MASK            0x00400000UL
#define S32K144_CAN_CS_CODE_MASK           0x0F000000UL
#define S32K144_CAN_CS_CODE_SHIFT          24U

#define S32K144_CAN_ID_STD_MASK            0x1FFC0000UL
#define S32K144_CAN_ID_STD_SHIFT           18U
#define S32K144_CAN_ID_EXT_MASK            0x1FFFFFFFUL

#define S32K144_CAN_CODE_RX_INACTIVE       0x0UL
#define S32K144_CAN_CODE_RX_FULL           0x2UL
#define S32K144_CAN_CODE_RX_EMPTY          0x4UL
#define S32K144_CAN_CODE_RX_OVERRUN        0x6UL
#define S32K144_CAN_CODE_TX_INACTIVE       0x8UL
#define S32K144_CAN_CODE_TX_ABORT          0x9UL
#define S32K144_CAN_CODE_TX_DATA           0xCUL

#define S32K144_CAN_MB_RX_STD              0U
#define S32K144_CAN_MB_RX_EXT              1U
#define S32K144_CAN_MB_TX                  2U
#define S32K144_CAN_MB_WORDS               4U

/* ------------------------------------------------------------------------- */
/* SysTick / SCB                                                             */
/* ------------------------------------------------------------------------- */
#define S32K144_SYSTICK_CSR_ENABLE         0x00000001UL
#define S32K144_SYSTICK_CSR_TICKINT        0x00000002UL
#define S32K144_SYSTICK_CSR_CLKSOURCE      0x00000004UL
#define S32K144_SYSTICK_CSR_COUNTFLAG      0x00010000UL

#define S32K144_SCB_AIRCR_VECTKEY          0x05FA0000UL
#define S32K144_SCB_AIRCR_SYSRESETREQ      0x00000004UL

#endif /* ABOOT_S32K144_REGS_H */
