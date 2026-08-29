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

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VENTUNO_IPC_HEARTBEAT_PERIOD_MS 200u
#define VENTUNO_IPC_LINK_TIMEOUT_MS 1000u

enum ventuno_ipc_link_event {
  VENTUNO_IPC_LINK_NONE = 0,
  VENTUNO_IPC_LINK_UP = 1,
  VENTUNO_IPC_LINK_DOWN = 2,
  VENTUNO_IPC_LINK_NEED_HEARTBEAT = 3,
};

struct ventuno_ipc_link {
  uint32_t last_rx_ms;
  uint32_t last_tx_ms;
  uint8_t seen_rx;
  uint8_t up;
};

void ventuno_ipc_link_init(struct ventuno_ipc_link* link, uint32_t now_ms);

enum ventuno_ipc_link_event ventuno_ipc_link_on_rx(struct ventuno_ipc_link* link,
                                                   uint32_t now_ms);

void ventuno_ipc_link_on_tx(struct ventuno_ipc_link* link, uint32_t now_ms);

enum ventuno_ipc_link_event ventuno_ipc_link_tick(struct ventuno_ipc_link* link,
                                                  uint32_t now_ms);

#ifdef __cplusplus
}
#endif
