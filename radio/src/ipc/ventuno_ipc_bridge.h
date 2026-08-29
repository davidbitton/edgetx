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

#pragma once

#include "ventuno_ipc.h"
#include "ventuno_ipc_link.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*ventuno_ipc_tx_fn)(const uint8_t* data, size_t len, void* ctx);

struct ventuno_ipc_bridge {
  struct ventuno_ipc_parser parser;
  struct ventuno_ipc_link link;
  uint8_t down_sticky;
  uint8_t settings_applied;
  ventuno_ipc_tx_fn tx;
  void* tx_ctx;
};

void ventuno_ipc_bridge_init(struct ventuno_ipc_bridge* b, uint32_t now_ms);
void ventuno_ipc_bridge_set_tx(struct ventuno_ipc_bridge* b, ventuno_ipc_tx_fn tx,
                               void* ctx);
int ventuno_ipc_bridge_rx_byte(struct ventuno_ipc_bridge* b, uint8_t byte,
                               uint32_t now_ms);
enum ventuno_ipc_link_event ventuno_ipc_bridge_poll(struct ventuno_ipc_bridge* b,
                                                    uint32_t now_ms);
int ventuno_ipc_bridge_link_up(const struct ventuno_ipc_bridge* b);
int ventuno_ipc_bridge_down_sticky(const struct ventuno_ipc_bridge* b);

#ifdef __cplusplus
}
#endif
