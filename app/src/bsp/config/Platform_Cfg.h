#ifndef PLATFORM_CFG_H
#define PLATFORM_CFG_H

/*============================================================
 *  Platform-level configuration
 *============================================================*/

/* Number of CAN channels (1..4) */
#define CAN_CHANNEL_COUNT        (2u)

/* CAN FD support: 1=enabled, 0=classic CAN only */
#define CANFD_ENABLED            (1u)

/* Use OSAL (FreeRTOS adaptation): 1=enabled */
#define USE_OSAL                 (1)

/* TX queue depth per TX PDU */
#define CANIF_TX_QUEUE_DEPTH     (8u)

/* VHAL RX ring buffer size per channel */
#define VHAL_RX_RING_SIZE        (32u)

/* VHAL TX ring buffer size per channel */
#define VHAL_TX_RING_SIZE        (32u)

#endif /* PLATFORM_CFG_H */
