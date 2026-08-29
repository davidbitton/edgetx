/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "ventuno_ipc_bridge.h"

#include <stddef.h>

static int bridge_send(struct ventuno_ipc_bridge* b, uint8_t type,
                       const uint8_t* payload, uint16_t len, uint32_t now_ms)
{
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  int n = ventuno_ipc_encode(type, payload, len, frame, sizeof(frame));
  if (n < 0) {
    return n;
  }
  if (b->tx != NULL && b->tx(frame, (size_t)n, b->tx_ctx) != 0) {
    return -1;
  }
  ventuno_ipc_link_on_tx(&b->link, now_ms);
  return 0;
}

static int bridge_send_error(struct ventuno_ipc_bridge* b, uint8_t nack_type,
                             uint8_t code, uint32_t now_ms)
{
  uint8_t payload[4];
  uint16_t plen = 0;
  struct ventuno_ipc_error err;

  err.nack_type = nack_type;
  err.code = code;
  err.reserved = 0;
  if (ventuno_ipc_pack_error(&err, payload, &plen) != VENTUNO_IPC_OK) {
    return -1;
  }
  return bridge_send(b, VENTUNO_IPC_ERROR, payload, plen, now_ms);
}

static int bridge_send_heartbeat(struct ventuno_ipc_bridge* b, uint32_t now_ms)
{
  uint8_t payload[8];
  uint16_t plen = 0;
  struct ventuno_ipc_heartbeat hb;

  hb.uptime_ms = now_ms;
  hb.role = VENTUNO_IPC_ROLE_MCU;
  hb.flags = 0;
  hb.reserved = 0;
  if (ventuno_ipc_pack_heartbeat(&hb, payload, &plen) != VENTUNO_IPC_OK) {
    return -1;
  }
  return bridge_send(b, VENTUNO_IPC_HEARTBEAT, payload, plen, now_ms);
}

static void handle_settings_apply(struct ventuno_ipc_bridge* b,
                                  const struct ventuno_ipc_frame* frame,
                                  uint32_t now_ms)
{
  struct ventuno_ipc_settings_apply apply;
  struct ventuno_ipc_settings_ack ack;
  uint8_t payload[12];
  uint16_t plen = 0;

  if (ventuno_ipc_unpack_settings_apply(frame->payload, frame->length, &apply) !=
      VENTUNO_IPC_OK) {
    b->settings_applied = 0;
    bridge_send_error(b, VENTUNO_IPC_SETTINGS_APPLY, VENTUNO_IPC_ERR_BAD_PAYLOAD,
                      now_ms);
    return;
  }

  ack.blob_crc = apply.blob_crc;
  ack.received = apply.offset + apply.chunk_len;
  ack.status = 0;
  ack.reserved[0] = 0;
  ack.reserved[1] = 0;
  ack.reserved[2] = 0;
  if (ventuno_ipc_pack_settings_ack(&ack, payload, &plen) != VENTUNO_IPC_OK) {
    b->settings_applied = 0;
    return;
  }
  if (bridge_send(b, VENTUNO_IPC_SETTINGS_ACK, payload, plen, now_ms) == 0) {
    b->settings_applied = 1;
  }
}

void ventuno_ipc_bridge_init(struct ventuno_ipc_bridge* b, uint32_t now_ms)
{
  if (b == NULL) {
    return;
  }
  ventuno_ipc_parser_reset(&b->parser);
  ventuno_ipc_link_init(&b->link, now_ms);
  b->down_sticky = 0;
  b->settings_applied = 0;
  b->tx = NULL;
  b->tx_ctx = NULL;
}

void ventuno_ipc_bridge_set_tx(struct ventuno_ipc_bridge* b, ventuno_ipc_tx_fn tx,
                               void* ctx)
{
  if (b == NULL) {
    return;
  }
  b->tx = tx;
  b->tx_ctx = ctx;
}

int ventuno_ipc_bridge_rx_byte(struct ventuno_ipc_bridge* b, uint8_t byte,
                               uint32_t now_ms)
{
  struct ventuno_ipc_frame frame;
  int st;

  if (b == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }

  st = ventuno_ipc_parser_push(&b->parser, byte, &frame);
  if (st == VENTUNO_IPC_OK || st == VENTUNO_IPC_E_BAD_VERSION ||
      st == VENTUNO_IPC_E_UNKNOWN_TYPE) {
    ventuno_ipc_link_on_rx(&b->link, now_ms);
    b->down_sticky = 0;
  }

  if (st == VENTUNO_IPC_E_BAD_VERSION) {
    bridge_send_error(b, frame.type, VENTUNO_IPC_ERR_VERSION, now_ms);
  } else if (st == VENTUNO_IPC_E_UNKNOWN_TYPE) {
    bridge_send_error(b, frame.type, VENTUNO_IPC_ERR_UNKNOWN_TYPE, now_ms);
  } else if (st == VENTUNO_IPC_OK && frame.type == VENTUNO_IPC_SETTINGS_APPLY) {
    handle_settings_apply(b, &frame, now_ms);
  }

  return st;
}

enum ventuno_ipc_link_event ventuno_ipc_bridge_poll(struct ventuno_ipc_bridge* b,
                                                    uint32_t now_ms)
{
  enum ventuno_ipc_link_event ev;

  if (b == NULL) {
    return VENTUNO_IPC_LINK_NONE;
  }

  ev = ventuno_ipc_link_tick(&b->link, now_ms);
  if (ev == VENTUNO_IPC_LINK_DOWN) {
    b->down_sticky = 1;
  } else if (ev == VENTUNO_IPC_LINK_NEED_HEARTBEAT) {
    bridge_send_heartbeat(b, now_ms);
  }
  return ev;
}

int ventuno_ipc_bridge_link_up(const struct ventuno_ipc_bridge* b)
{
  return b != NULL && b->link.up;
}

int ventuno_ipc_bridge_down_sticky(const struct ventuno_ipc_bridge* b)
{
  return b != NULL && b->down_sticky;
}
