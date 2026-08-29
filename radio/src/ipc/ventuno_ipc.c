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

#include "ventuno_ipc.h"

#include <string.h>

static void put_le16(uint8_t* p, uint16_t v)
{
  p[0] = (uint8_t)(v & 0xffu);
  p[1] = (uint8_t)((v >> 8) & 0xffu);
}

static void put_le32(uint8_t* p, uint32_t v)
{
  p[0] = (uint8_t)(v & 0xffu);
  p[1] = (uint8_t)((v >> 8) & 0xffu);
  p[2] = (uint8_t)((v >> 16) & 0xffu);
  p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static uint16_t get_le16(const uint8_t* p)
{
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t get_le32(const uint8_t* p)
{
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

uint16_t ventuno_ipc_crc16(const uint8_t* data, size_t len)
{
  uint16_t crc = 0xffffu;
  size_t i;
  int b;

  if (data == NULL && len > 0) {
    return 0;
  }

  for (i = 0; i < len; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (b = 0; b < 8; b++) {
      if (crc & 0x8000u) {
        crc = (uint16_t)((crc << 1) ^ 0x1021u);
      } else {
        crc = (uint16_t)(crc << 1);
      }
    }
  }
  return crc;
}

int ventuno_ipc_type_known(uint8_t type)
{
  return type >= VENTUNO_IPC_HEARTBEAT && type <= VENTUNO_IPC_ERROR;
}

int ventuno_ipc_encode_raw(uint8_t version, uint8_t type, const void* payload,
                           uint16_t len, uint8_t* out, size_t out_cap)
{
  uint16_t crc;

  if (out == NULL) {
    return VENTUNO_IPC_E_OVERFLOW;
  }
  if (len > VENTUNO_IPC_MAX_PAYLOAD) {
    return VENTUNO_IPC_E_BAD_LENGTH;
  }
  if (payload == NULL && len > 0) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  if (out_cap < (size_t)(VENTUNO_IPC_HEADER_SIZE + len + VENTUNO_IPC_CRC_SIZE)) {
    return VENTUNO_IPC_E_OVERFLOW;
  }

  put_le32(out, VENTUNO_IPC_MAGIC);
  out[4] = version;
  out[5] = type;
  put_le16(out + 6, len);
  if (len > 0) {
    memcpy(out + VENTUNO_IPC_HEADER_SIZE, payload, len);
  }
  crc = ventuno_ipc_crc16(out, (size_t)VENTUNO_IPC_HEADER_SIZE + len);
  put_le16(out + VENTUNO_IPC_HEADER_SIZE + len, crc);
  return (int)(VENTUNO_IPC_HEADER_SIZE + len + VENTUNO_IPC_CRC_SIZE);
}

int ventuno_ipc_encode(uint8_t type, const void* payload, uint16_t len,
                       uint8_t* out, size_t out_cap)
{
  return ventuno_ipc_encode_raw(VENTUNO_IPC_VERSION, type, payload, len, out,
                                out_cap);
}

void ventuno_ipc_parser_reset(struct ventuno_ipc_parser* p)
{
  if (p == NULL) {
    return;
  }
  p->filled = 0;
}

static void parser_drop_first(struct ventuno_ipc_parser* p)
{
  if (p->filled <= 1) {
    p->filled = 0;
    return;
  }
  memmove(p->buf, p->buf + 1, (size_t)p->filled - 1);
  p->filled--;
}

static int parser_try_frame(struct ventuno_ipc_parser* p,
                            struct ventuno_ipc_frame* out)
{
  uint16_t length;
  uint16_t need;
  uint16_t crc_got;
  uint16_t crc_exp;

  if (p->filled < VENTUNO_IPC_HEADER_SIZE) {
    return VENTUNO_IPC_E_AGAIN;
  }

  if (get_le32(p->buf) != VENTUNO_IPC_MAGIC) {
    parser_drop_first(p);
    return VENTUNO_IPC_E_BAD_MAGIC;
  }

  length = get_le16(p->buf + 6);
  if (length > VENTUNO_IPC_MAX_PAYLOAD) {
    parser_drop_first(p);
    return VENTUNO_IPC_E_BAD_LENGTH;
  }

  need = (uint16_t)(VENTUNO_IPC_HEADER_SIZE + length + VENTUNO_IPC_CRC_SIZE);
  if (p->filled < need) {
    return VENTUNO_IPC_E_AGAIN;
  }

  crc_got = get_le16(p->buf + VENTUNO_IPC_HEADER_SIZE + length);
  crc_exp = ventuno_ipc_crc16(p->buf, (size_t)VENTUNO_IPC_HEADER_SIZE + length);
  if (crc_got != crc_exp) {
    parser_drop_first(p);
    return VENTUNO_IPC_E_BAD_CRC;
  }

  if (out != NULL) {
    out->version = p->buf[4];
    out->type = p->buf[5];
    out->length = length;
    if (length > 0) {
      memcpy(out->payload, p->buf + VENTUNO_IPC_HEADER_SIZE, length);
    }
  }

  if (p->filled > need) {
    memmove(p->buf, p->buf + need, (size_t)p->filled - need);
    p->filled = (uint16_t)(p->filled - need);
  } else {
    p->filled = 0;
  }

  if (out != NULL && out->version != VENTUNO_IPC_VERSION) {
    return VENTUNO_IPC_E_BAD_VERSION;
  }
  if (out != NULL && !ventuno_ipc_type_known(out->type)) {
    return VENTUNO_IPC_E_UNKNOWN_TYPE;
  }
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_parser_push(struct ventuno_ipc_parser* p, uint8_t byte,
                            struct ventuno_ipc_frame* out)
{
  int status;

  if (p == NULL || out == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }

  if (p->filled >= VENTUNO_IPC_MAX_FRAME) {
    parser_drop_first(p);
  }
  p->buf[p->filled++] = byte;

  int last_hard = VENTUNO_IPC_E_AGAIN;

  for (;;) {
    status = parser_try_frame(p, out);
    if (status == VENTUNO_IPC_OK || status == VENTUNO_IPC_E_BAD_VERSION ||
        status == VENTUNO_IPC_E_UNKNOWN_TYPE) {
      return status;
    }
    if (status == VENTUNO_IPC_E_AGAIN) {
      return last_hard != VENTUNO_IPC_E_AGAIN ? last_hard : VENTUNO_IPC_E_AGAIN;
    }
    if (status == VENTUNO_IPC_E_BAD_CRC || status == VENTUNO_IPC_E_BAD_LENGTH) {
      last_hard = status;
    }
    if (p->filled == 0) {
      return last_hard != VENTUNO_IPC_E_AGAIN ? last_hard : status;
    }
  }
}

int ventuno_ipc_pack_heartbeat(const struct ventuno_ipc_heartbeat* msg,
                               uint8_t* payload, uint16_t* len)
{
  if (msg == NULL || payload == NULL || len == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  put_le32(payload, msg->uptime_ms);
  payload[4] = msg->role;
  payload[5] = msg->flags;
  put_le16(payload + 6, msg->reserved);
  *len = 8;
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_unpack_heartbeat(const uint8_t* payload, uint16_t len,
                                 struct ventuno_ipc_heartbeat* msg)
{
  if (payload == NULL || msg == NULL || len != 8) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  memset(msg, 0, sizeof(*msg));
  msg->uptime_ms = get_le32(payload);
  msg->role = payload[4];
  msg->flags = payload[5];
  msg->reserved = get_le16(payload + 6);
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_pack_analog(const struct ventuno_ipc_analog_snapshot* msg,
                            uint8_t* payload, uint16_t* len)
{
  uint8_t i;

  if (msg == NULL || payload == NULL || len == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  if (msg->count == 0 || msg->count > VENTUNO_IPC_ANALOG_MAX) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  put_le32(payload, msg->seq);
  payload[4] = msg->count;
  payload[5] = msg->reserved[0];
  payload[6] = msg->reserved[1];
  payload[7] = msg->reserved[2];
  for (i = 0; i < msg->count; i++) {
    put_le16(payload + 8 + (2u * i), msg->values[i]);
  }
  *len = (uint16_t)(8 + (2u * msg->count));
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_unpack_analog(const uint8_t* payload, uint16_t len,
                              struct ventuno_ipc_analog_snapshot* msg)
{
  uint8_t i;

  if (payload == NULL || msg == NULL || len < 10) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  memset(msg, 0, sizeof(*msg));
  msg->seq = get_le32(payload);
  msg->count = payload[4];
  msg->reserved[0] = payload[5];
  msg->reserved[1] = payload[6];
  msg->reserved[2] = payload[7];
  if (msg->count == 0 || msg->count > VENTUNO_IPC_ANALOG_MAX) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  if (len != (uint16_t)(8 + (2u * msg->count))) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  for (i = 0; i < msg->count; i++) {
    msg->values[i] = get_le16(payload + 8 + (2u * i));
  }
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_pack_channels(const struct ventuno_ipc_channel_outputs* msg,
                              uint8_t* payload, uint16_t* len)
{
  uint8_t i;

  if (msg == NULL || payload == NULL || len == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  if (msg->count == 0 || msg->count > VENTUNO_IPC_CHANNEL_MAX) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  put_le32(payload, msg->seq);
  payload[4] = msg->count;
  payload[5] = msg->reserved[0];
  payload[6] = msg->reserved[1];
  payload[7] = msg->reserved[2];
  for (i = 0; i < msg->count; i++) {
    put_le16(payload + 8 + (2u * i), (uint16_t)msg->channels[i]);
  }
  *len = (uint16_t)(8 + (2u * msg->count));
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_unpack_channels(const uint8_t* payload, uint16_t len,
                                struct ventuno_ipc_channel_outputs* msg)
{
  uint8_t i;

  if (payload == NULL || msg == NULL || len < 10) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  memset(msg, 0, sizeof(*msg));
  msg->seq = get_le32(payload);
  msg->count = payload[4];
  msg->reserved[0] = payload[5];
  msg->reserved[1] = payload[6];
  msg->reserved[2] = payload[7];
  if (msg->count == 0 || msg->count > VENTUNO_IPC_CHANNEL_MAX) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  if (len != (uint16_t)(8 + (2u * msg->count))) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  for (i = 0; i < msg->count; i++) {
    msg->channels[i] = (int16_t)get_le16(payload + 8 + (2u * i));
  }
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_pack_key_event(const struct ventuno_ipc_key_event* msg,
                               uint8_t* payload, uint16_t* len)
{
  if (msg == NULL || payload == NULL || len == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  if (msg->event < VENTUNO_IPC_KEY_PRESS || msg->event > VENTUNO_IPC_KEY_LONG) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  payload[0] = msg->key_id;
  payload[1] = msg->event;
  put_le16(payload + 2, msg->reserved);
  *len = 4;
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_unpack_key_event(const uint8_t* payload, uint16_t len,
                                 struct ventuno_ipc_key_event* msg)
{
  if (payload == NULL || msg == NULL || len != 4) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  memset(msg, 0, sizeof(*msg));
  msg->key_id = payload[0];
  msg->event = payload[1];
  msg->reserved = get_le16(payload + 2);
  if (msg->event < VENTUNO_IPC_KEY_PRESS || msg->event > VENTUNO_IPC_KEY_LONG) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_pack_telemetry(const struct ventuno_ipc_telemetry_sample* msg,
                               uint8_t* payload, uint16_t* len)
{
  if (msg == NULL || payload == NULL || len == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  put_le32(payload, msg->id);
  put_le32(payload + 4, (uint32_t)msg->value);
  payload[8] = msg->unit;
  payload[9] = msg->prec;
  put_le16(payload + 10, msg->flags);
  *len = 12;
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_unpack_telemetry(const uint8_t* payload, uint16_t len,
                                 struct ventuno_ipc_telemetry_sample* msg)
{
  if (payload == NULL || msg == NULL || len != 12) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  memset(msg, 0, sizeof(*msg));
  msg->id = get_le32(payload);
  msg->value = (int32_t)get_le32(payload + 4);
  msg->unit = payload[8];
  msg->prec = payload[9];
  msg->flags = get_le16(payload + 10);
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_settings_range_ok(uint32_t offset, uint16_t chunk_len)
{
  if (chunk_len > VENTUNO_IPC_SETTINGS_CHUNK_MAX) {
    return 0;
  }
  if (chunk_len > 0 && offset > (0xffffffffu - (uint32_t)chunk_len)) {
    return 0;
  }
  if (offset + (uint32_t)chunk_len > VENTUNO_IPC_SETTINGS_BLOB_MAX) {
    return 0;
  }
  return 1;
}

int ventuno_ipc_pack_settings_apply(const struct ventuno_ipc_settings_apply* msg,
                                    uint8_t* payload, uint16_t* len)
{
  if (msg == NULL || payload == NULL || len == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  if (!ventuno_ipc_settings_range_ok(msg->offset, msg->chunk_len)) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  put_le32(payload, msg->blob_crc);
  put_le32(payload + 4, msg->offset);
  put_le16(payload + 8, msg->chunk_len);
  put_le16(payload + 10, msg->flags);
  if (msg->chunk_len > 0) {
    memcpy(payload + 12, msg->data, msg->chunk_len);
  }
  *len = (uint16_t)(12 + msg->chunk_len);
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_unpack_settings_apply(const uint8_t* payload, uint16_t len,
                                      struct ventuno_ipc_settings_apply* msg)
{
  if (payload == NULL || msg == NULL || len < 12) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  memset(msg, 0, sizeof(*msg));
  msg->blob_crc = get_le32(payload);
  msg->offset = get_le32(payload + 4);
  msg->chunk_len = get_le16(payload + 8);
  msg->flags = get_le16(payload + 10);
  if (!ventuno_ipc_settings_range_ok(msg->offset, msg->chunk_len) ||
      len != (uint16_t)(12 + msg->chunk_len)) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  if (msg->chunk_len > 0) {
    memcpy(msg->data, payload + 12, msg->chunk_len);
  }
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_pack_settings_ack(const struct ventuno_ipc_settings_ack* msg,
                                  uint8_t* payload, uint16_t* len)
{
  if (msg == NULL || payload == NULL || len == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  put_le32(payload, msg->blob_crc);
  put_le32(payload + 4, msg->received);
  payload[8] = msg->status;
  payload[9] = msg->reserved[0];
  payload[10] = msg->reserved[1];
  payload[11] = msg->reserved[2];
  *len = 12;
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_unpack_settings_ack(const uint8_t* payload, uint16_t len,
                                    struct ventuno_ipc_settings_ack* msg)
{
  if (payload == NULL || msg == NULL || len != 12) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  memset(msg, 0, sizeof(*msg));
  msg->blob_crc = get_le32(payload);
  msg->received = get_le32(payload + 4);
  msg->status = payload[8];
  msg->reserved[0] = payload[9];
  msg->reserved[1] = payload[10];
  msg->reserved[2] = payload[11];
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_pack_error(const struct ventuno_ipc_error* msg, uint8_t* payload,
                           uint16_t* len)
{
  if (msg == NULL || payload == NULL || len == NULL) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  payload[0] = msg->nack_type;
  payload[1] = msg->code;
  put_le16(payload + 2, msg->reserved);
  *len = 4;
  return VENTUNO_IPC_OK;
}

int ventuno_ipc_unpack_error(const uint8_t* payload, uint16_t len,
                             struct ventuno_ipc_error* msg)
{
  if (payload == NULL || msg == NULL || len != 4) {
    return VENTUNO_IPC_E_BAD_PAYLOAD;
  }
  memset(msg, 0, sizeof(*msg));
  msg->nack_type = payload[0];
  msg->code = payload[1];
  msg->reserved = get_le16(payload + 2);
  return VENTUNO_IPC_OK;
}
