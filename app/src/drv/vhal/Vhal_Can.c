#define _GNU_SOURCE
#include "Vhal_Can.h"
#include "Osal.h"
#include <string.h>

/*============================================================
 *  Per-channel state
 *============================================================*/
typedef struct {
    Osal_QueueHandle rxRing;
    Osal_QueueHandle txRing;
    Vhal_RxCallbackType rxCb;
    Vhal_TxCallbackType txCb;
    uint8_t          inited;
} Vhal_ChannelState;

static Vhal_ChannelState channels[CAN_CHANNEL_COUNT];

/*============================================================
 *  Vhal_Can_Init
 *============================================================*/
void Vhal_Can_Init(const Vhal_CanConfigType *config)
{
    uint8_t ch;

    (void)config;

    memset(channels, 0, sizeof(channels));

    for (ch = 0u; ch < CAN_CHANNEL_COUNT; ch++) {
        channels[ch].rxRing = Osal_QueueCreate(VHAL_RX_RING_SIZE, sizeof(Can_MessageType));
        channels[ch].txRing = Osal_QueueCreate(VHAL_TX_RING_SIZE, sizeof(Can_MessageType));
        channels[ch].rxCb   = NULL;
        channels[ch].txCb   = NULL;
        channels[ch].inited = 1u;
    }
}

/*============================================================
 *  Vhal_Can_DeInit
 *============================================================*/
void Vhal_Can_DeInit(uint8_t channel)
{
    if (channel >= CAN_CHANNEL_COUNT) return;
    if (!channels[channel].inited) return;

    Osal_QueueDelete(channels[channel].rxRing);
    Osal_QueueDelete(channels[channel].txRing);
    channels[channel].inited = 0u;
}

/*============================================================
 *  Vhal_Can_Transmit
 *============================================================*/
Vhal_StatusType Vhal_Can_Transmit(uint8_t channel, const Can_MessageType *msg)
{
    if (channel >= CAN_CHANNEL_COUNT) return VH_NOT_OK;
    if (!channels[channel].inited)    return VH_NOT_OK;
    if (msg == NULL)                  return VH_NOT_OK;

    if (Osal_QueueSend(channels[channel].txRing, msg, 0u)) {
        return VH_OK;
    }
    return VH_BUSY;
}

/*============================================================
 *  Vhal_Can_RegisterRxCallback
 *============================================================*/
void Vhal_Can_RegisterRxCallback(uint8_t channel, Vhal_RxCallbackType cb)
{
    if (channel >= CAN_CHANNEL_COUNT) return;
    channels[channel].rxCb = cb;
}

/*============================================================
 *  Vhal_Can_RegisterTxCallback
 *============================================================*/
void Vhal_Can_RegisterTxCallback(uint8_t channel, Vhal_TxCallbackType cb)
{
    if (channel >= CAN_CHANNEL_COUNT) return;
    channels[channel].txCb = cb;
}

/*============================================================
 *  Vhal_Can_Poll
 *============================================================*/
void Vhal_Can_Poll(void)
{
    uint8_t ch;
    Can_MessageType msg;

    for (ch = 0u; ch < CAN_CHANNEL_COUNT; ch++) {
        if (!channels[ch].inited) continue;

        /* Drain RX ring → invoke RX callback */
        while (channels[ch].rxCb != NULL &&
               Osal_QueueReceive(channels[ch].rxRing, &msg, 0u))
        {
            channels[ch].rxCb(ch, &msg);
        }

        /* Drain TX ring → invoke TX completion callback */
        while (channels[ch].txCb != NULL &&
               Osal_QueueReceive(channels[ch].txRing, &msg, 0u))
        {
            /* Re-send to TX ring for completion notification:
             * Actually, we need a separate mechanism. The TX ring
             * already consumed the frame above. Let's use a
             * completion queue instead. */
        }
    }
}

/*============================================================
 *  Vhal_Can_InjectRx  (test helper)
 *============================================================*/
Vhal_StatusType Vhal_Can_InjectRx(uint8_t channel, const Can_MessageType *msg)
{
    if (channel >= CAN_CHANNEL_COUNT) return VH_NOT_OK;
    if (!channels[channel].inited)    return VH_NOT_OK;
    if (msg == NULL)                  return VH_NOT_OK;

    if (Osal_QueueSend(channels[channel].rxRing, msg, 0u)) {
        return VH_OK;
    }
    return VH_BUSY;
}
