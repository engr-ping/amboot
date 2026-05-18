#ifndef ISO15765_H
#define ISO15765_H

#include "hal/hal_can.h"
#include <stdint.h>

/* ── N_PCI types ── */
#define N_PCI_SF        0x00u   /* Single Frame */
#define N_PCI_FF        0x10u   /* First Frame */
#define N_PCI_CF        0x20u   /* Consecutive Frame */
#define N_PCI_FC        0x30u   /* Flow Control */

/* ── FC flow status ── */
#define FC_CTS          0x00u   /* Continue To Send */
#define FC_WT           0x01u   /* Wait */
#define FC_OVFLW        0x02u   /* Overflow */

/* ── Addressing ── */
#define TP_ADDR_NORMAL          0u
#define TP_ADDR_EXTENDED        1u

/* ── Max payload sizes ── */
#if (CANFD_ENABLED == 1)
    #define TP_MAX_SF_DATA      63u
    #define TP_MAX_CF_DATA      63u
    #define TP_MAX_FF_DL        0xFFFFFFFFu
#else
    #define TP_MAX_SF_DATA      7u
    #define TP_MAX_CF_DATA      7u
    #define TP_MAX_FF_DL        4095u
#endif

/* ── TP channel state ── */
typedef enum {
    TP_STATE_IDLE = 0,
    TP_STATE_RECEIVING,
    TP_STATE_SENDING,
    TP_STATE_WAIT_FC,
} tp_state_t;

/* ── TP channel ── */
typedef struct {
    tp_state_t  state;
    uint8_t     addr;           /* normal / extended */
    uint8_t     tx_id;          /* CAN ID for TX */
    uint8_t     rx_id;          /* CAN ID for RX */

    /* TX */
    uint8_t    *tx_buf;
    uint32_t    tx_buf_size;
    uint32_t    tx_len;
    uint32_t    tx_pos;
    uint8_t     tx_sn;          /* sequence number */
    uint8_t     tx_bs;          /* block size */
    uint8_t     tx_stmin;       /* STmin in ms */
    uint32_t    tx_timer;

    /* RX */
    uint8_t    *rx_buf;
    uint32_t    rx_buf_size;
    uint32_t    rx_len;
    uint32_t    rx_pos;
    uint8_t     rx_sn;
    uint8_t     rx_bs;
    uint8_t     rx_stmin;
    uint32_t    rx_timer;
} tp_channel_t;

int tp_init(tp_channel_t *ch, uint8_t *tx_buf, uint32_t tx_buf_size,
            uint8_t *rx_buf, uint32_t rx_buf_size);
int tp_send(tp_channel_t *ch, const uint8_t *data, uint32_t len);
int tp_recv(tp_channel_t *ch, uint8_t *data, uint32_t *len, uint32_t timeout_ms);
void tp_poll(tp_channel_t *ch);

#endif /* ISO15765_H */
