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

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Wire format is little-endian. Do not put secrets in frames. */

#define VENTUNO_IPC_MAGIC 0x51585445u /* bytes 'E','T','X','Q' */
#define VENTUNO_IPC_VERSION 1
#define VENTUNO_IPC_MAX_PAYLOAD 256
#define VENTUNO_IPC_HEADER_SIZE 8
#define VENTUNO_IPC_CRC_SIZE 2
#define VENTUNO_IPC_MAX_FRAME \
  (VENTUNO_IPC_HEADER_SIZE + VENTUNO_IPC_MAX_PAYLOAD + VENTUNO_IPC_CRC_SIZE)

#define VENTUNO_IPC_ANALOG_MAX 6
#define VENTUNO_IPC_CHANNEL_MAX 32
#define VENTUNO_IPC_SETTINGS_CHUNK_MAX 240
#define VENTUNO_IPC_SETTINGS_BLOB_MAX 32768u

#define VENTUNO_IPC_ROLE_MCU 0
#define VENTUNO_IPC_ROLE_SOC 1

#define VENTUNO_IPC_KEY_PRESS 1
#define VENTUNO_IPC_KEY_RELEASE 2
#define VENTUNO_IPC_KEY_LONG 3

#define VENTUNO_IPC_SETTINGS_FLAG_LAST 0x0001u

enum ventuno_ipc_msg_type {
  VENTUNO_IPC_HEARTBEAT = 0x01,
  VENTUNO_IPC_ANALOG_SNAPSHOT = 0x02,
  VENTUNO_IPC_CHANNEL_OUTPUTS = 0x03,
  VENTUNO_IPC_KEY_EVENT = 0x04,
  VENTUNO_IPC_TELEMETRY_SAMPLE = 0x05,
  VENTUNO_IPC_SETTINGS_APPLY = 0x06,
  VENTUNO_IPC_SETTINGS_ACK = 0x07,
  VENTUNO_IPC_ERROR = 0x08,
};

enum ventuno_ipc_err_code {
  VENTUNO_IPC_ERR_NONE = 0,
  VENTUNO_IPC_ERR_VERSION = 1,
  VENTUNO_IPC_ERR_UNKNOWN_TYPE = 2,
  VENTUNO_IPC_ERR_BAD_PAYLOAD = 3,
  VENTUNO_IPC_ERR_OVERFLOW = 4,
};

enum ventuno_ipc_status {
  VENTUNO_IPC_OK = 0,
  VENTUNO_IPC_E_AGAIN = 1,
  VENTUNO_IPC_E_BAD_CRC = -1,
  VENTUNO_IPC_E_BAD_VERSION = -2,
  VENTUNO_IPC_E_BAD_LENGTH = -3,
  VENTUNO_IPC_E_BAD_MAGIC = -4,
  VENTUNO_IPC_E_UNKNOWN_TYPE = -5,
  VENTUNO_IPC_E_OVERFLOW = -6,
  VENTUNO_IPC_E_BAD_PAYLOAD = -7,
};

struct ventuno_ipc_frame {
  uint8_t version;
  uint8_t type;
  uint16_t length;
  uint8_t payload[VENTUNO_IPC_MAX_PAYLOAD];
};

struct ventuno_ipc_heartbeat {
  uint32_t uptime_ms;
  uint8_t role;
  uint8_t flags;
  uint16_t reserved;
};

struct ventuno_ipc_analog_snapshot {
  uint32_t seq;
  uint8_t count;
  uint8_t reserved[3];
  uint16_t values[VENTUNO_IPC_ANALOG_MAX];
};

struct ventuno_ipc_channel_outputs {
  uint32_t seq;
  uint8_t count;
  uint8_t reserved[3];
  int16_t channels[VENTUNO_IPC_CHANNEL_MAX];
};

struct ventuno_ipc_key_event {
  uint8_t key_id;
  uint8_t event;
  uint16_t reserved;
};

struct ventuno_ipc_telemetry_sample {
  uint32_t id;
  int32_t value;
  uint8_t unit;
  uint8_t prec;
  uint16_t flags;
};

struct ventuno_ipc_settings_apply {
  uint32_t blob_crc;
  uint32_t offset;
  uint16_t chunk_len;
  uint16_t flags;
  uint8_t data[VENTUNO_IPC_SETTINGS_CHUNK_MAX];
};

struct ventuno_ipc_settings_ack {
  uint32_t blob_crc;
  uint32_t received;
  uint8_t status;
  uint8_t reserved[3];
};

struct ventuno_ipc_error {
  uint8_t nack_type;
  uint8_t code;
  uint16_t reserved;
};

struct ventuno_ipc_parser {
  uint8_t buf[VENTUNO_IPC_MAX_FRAME];
  uint16_t filled;
};

uint16_t ventuno_ipc_crc16(const uint8_t* data, size_t len);

int ventuno_ipc_type_known(uint8_t type);

int ventuno_ipc_encode_raw(uint8_t version, uint8_t type, const void* payload,
                           uint16_t len, uint8_t* out, size_t out_cap);

int ventuno_ipc_encode(uint8_t type, const void* payload, uint16_t len,
                       uint8_t* out, size_t out_cap);

void ventuno_ipc_parser_reset(struct ventuno_ipc_parser* p);

/* Push one untrusted byte. Returns OK when *out is a valid frame. */
int ventuno_ipc_parser_push(struct ventuno_ipc_parser* p, uint8_t byte,
                            struct ventuno_ipc_frame* out);

int ventuno_ipc_pack_heartbeat(const struct ventuno_ipc_heartbeat* msg,
                               uint8_t* payload, uint16_t* len);
int ventuno_ipc_unpack_heartbeat(const uint8_t* payload, uint16_t len,
                                 struct ventuno_ipc_heartbeat* msg);

int ventuno_ipc_pack_analog(const struct ventuno_ipc_analog_snapshot* msg,
                            uint8_t* payload, uint16_t* len);
int ventuno_ipc_unpack_analog(const uint8_t* payload, uint16_t len,
                              struct ventuno_ipc_analog_snapshot* msg);

int ventuno_ipc_pack_channels(const struct ventuno_ipc_channel_outputs* msg,
                              uint8_t* payload, uint16_t* len);
int ventuno_ipc_unpack_channels(const uint8_t* payload, uint16_t len,
                                struct ventuno_ipc_channel_outputs* msg);

int ventuno_ipc_pack_key_event(const struct ventuno_ipc_key_event* msg,
                               uint8_t* payload, uint16_t* len);
int ventuno_ipc_unpack_key_event(const uint8_t* payload, uint16_t len,
                                 struct ventuno_ipc_key_event* msg);

int ventuno_ipc_pack_telemetry(const struct ventuno_ipc_telemetry_sample* msg,
                               uint8_t* payload, uint16_t* len);
int ventuno_ipc_unpack_telemetry(const uint8_t* payload, uint16_t len,
                                 struct ventuno_ipc_telemetry_sample* msg);

int ventuno_ipc_settings_range_ok(uint32_t offset, uint16_t chunk_len);

int ventuno_ipc_pack_settings_apply(const struct ventuno_ipc_settings_apply* msg,
                                    uint8_t* payload, uint16_t* len);
int ventuno_ipc_unpack_settings_apply(const uint8_t* payload, uint16_t len,
                                      struct ventuno_ipc_settings_apply* msg);

int ventuno_ipc_pack_settings_ack(const struct ventuno_ipc_settings_ack* msg,
                                  uint8_t* payload, uint16_t* len);
int ventuno_ipc_unpack_settings_ack(const uint8_t* payload, uint16_t len,
                                    struct ventuno_ipc_settings_ack* msg);

int ventuno_ipc_pack_error(const struct ventuno_ipc_error* msg, uint8_t* payload,
                           uint16_t* len);
int ventuno_ipc_unpack_error(const uint8_t* payload, uint16_t len,
                             struct ventuno_ipc_error* msg);

#ifdef __cplusplus
}
#endif
