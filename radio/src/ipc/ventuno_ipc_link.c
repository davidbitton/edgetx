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

#include "ventuno_ipc_link.h"

#include <stddef.h>

static uint32_t elapsed_ms(uint32_t later, uint32_t earlier)
{
  return later - earlier;
}

void ventuno_ipc_link_init(struct ventuno_ipc_link* link, uint32_t now_ms)
{
  if (link == NULL) {
    return;
  }
  link->last_rx_ms = now_ms;
  link->last_tx_ms = now_ms;
  link->seen_rx = 0;
  link->up = 0;
}

enum ventuno_ipc_link_event ventuno_ipc_link_on_rx(struct ventuno_ipc_link* link,
                                                   uint32_t now_ms)
{
  enum ventuno_ipc_link_event ev = VENTUNO_IPC_LINK_NONE;

  if (link == NULL) {
    return VENTUNO_IPC_LINK_NONE;
  }
  link->last_rx_ms = now_ms;
  link->seen_rx = 1;
  if (!link->up) {
    link->up = 1;
    ev = VENTUNO_IPC_LINK_UP;
  }
  return ev;
}

void ventuno_ipc_link_on_tx(struct ventuno_ipc_link* link, uint32_t now_ms)
{
  if (link == NULL) {
    return;
  }
  link->last_tx_ms = now_ms;
}

enum ventuno_ipc_link_event ventuno_ipc_link_tick(struct ventuno_ipc_link* link,
                                                  uint32_t now_ms)
{
  if (link == NULL) {
    return VENTUNO_IPC_LINK_NONE;
  }

  if (link->up && elapsed_ms(now_ms, link->last_rx_ms) >= VENTUNO_IPC_LINK_TIMEOUT_MS) {
    link->up = 0;
    return VENTUNO_IPC_LINK_DOWN;
  }

  if (elapsed_ms(now_ms, link->last_tx_ms) >= VENTUNO_IPC_HEARTBEAT_PERIOD_MS) {
    return VENTUNO_IPC_LINK_NEED_HEARTBEAT;
  }

  return VENTUNO_IPC_LINK_NONE;
}
