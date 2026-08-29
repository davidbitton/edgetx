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
#include "ventuno_ipc_link.h"
#include "ventuno_ipc_bridge.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int g_failures = 0;

#define EXPECT_TRUE(cond)                                                     \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
      g_failures++;                                                           \
    }                                                                         \
  } while (0)

#define EXPECT_EQ(a, b)                                                       \
  do {                                                                        \
    const auto _va = (a);                                                     \
    const auto _vb = (b);                                                     \
    if (_va != _vb) {                                                         \
      std::fprintf(stderr, "FAIL %s:%d: %s == %s (%lld != %lld)\n", __FILE__, \
                   __LINE__, #a, #b, static_cast<long long>(_va),             \
                   static_cast<long long>(_vb));                              \
      g_failures++;                                                           \
    }                                                                         \
  } while (0)

struct feed_stats {
  int last;
  int frames;
  int bad_crc;
  int bad_length;
  int bad_magic;
};

static feed_stats feed_all(ventuno_ipc_parser* p, const uint8_t* data, size_t len,
                           ventuno_ipc_frame* out)
{
  feed_stats st{};
  st.last = VENTUNO_IPC_E_AGAIN;
  for (size_t i = 0; i < len; i++) {
    int cur = ventuno_ipc_parser_push(p, data[i], out);
    st.last = cur;
    if (cur == VENTUNO_IPC_OK) {
      st.frames++;
    } else if (cur == VENTUNO_IPC_E_BAD_CRC) {
      st.bad_crc++;
    } else if (cur == VENTUNO_IPC_E_BAD_LENGTH) {
      st.bad_length++;
    } else if (cur == VENTUNO_IPC_E_BAD_MAGIC) {
      st.bad_magic++;
    }
  }
  return st;
}

static int encode_heartbeat(uint32_t uptime, uint8_t flags, uint8_t* frame,
                            size_t cap)
{
  uint8_t payload[8];
  uint16_t plen = 0;
  ventuno_ipc_heartbeat hb{};
  hb.uptime_ms = uptime;
  hb.role = VENTUNO_IPC_ROLE_MCU;
  hb.flags = flags;
  if (ventuno_ipc_pack_heartbeat(&hb, payload, &plen) != VENTUNO_IPC_OK) {
    return -1;
  }
  return ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, payload, plen, frame, cap);
}

static void test_roundtrip_all_types()
{
  uint8_t payload[VENTUNO_IPC_MAX_PAYLOAD];
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  uint16_t plen = 0;
  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded;

  ventuno_ipc_heartbeat hb{};
  hb.uptime_ms = 0x01020304u;
  hb.role = VENTUNO_IPC_ROLE_MCU;
  hb.flags = 0x11;
  EXPECT_EQ(ventuno_ipc_pack_heartbeat(&hb, payload, &plen), VENTUNO_IPC_OK);
  int n = ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, payload, plen, frame,
                             sizeof(frame));
  EXPECT_TRUE(n > 0);
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 1);
  EXPECT_EQ(st.last, VENTUNO_IPC_OK);
  ventuno_ipc_heartbeat hb2{};
  EXPECT_EQ(ventuno_ipc_unpack_heartbeat(decoded.payload, decoded.length, &hb2),
            VENTUNO_IPC_OK);
  EXPECT_EQ(hb2.uptime_ms, hb.uptime_ms);
  EXPECT_EQ(hb2.role, hb.role);
  EXPECT_EQ(hb2.flags, hb.flags);
  EXPECT_EQ(hb2.reserved, hb.reserved);

  ventuno_ipc_analog_snapshot analog{};
  analog.seq = 42;
  analog.count = 6;
  analog.values[0] = 0x0123;
  analog.values[5] = 0x0fff;
  EXPECT_EQ(ventuno_ipc_pack_analog(&analog, payload, &plen), VENTUNO_IPC_OK);
  n = ventuno_ipc_encode(VENTUNO_IPC_ANALOG_SNAPSHOT, payload, plen, frame,
                         sizeof(frame));
  ventuno_ipc_parser_reset(&parser);
  st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 1);
  ventuno_ipc_analog_snapshot analog2{};
  EXPECT_EQ(ventuno_ipc_unpack_analog(decoded.payload, decoded.length, &analog2),
            VENTUNO_IPC_OK);
  EXPECT_EQ(analog2.seq, 42u);
  EXPECT_EQ(analog2.count, 6);
  EXPECT_EQ(analog2.values[0], 0x0123);
  EXPECT_EQ(analog2.values[5], 0x0fff);
  EXPECT_EQ(analog2.reserved[0], 0);
  EXPECT_EQ(analog2.reserved[1], 0);
  EXPECT_EQ(analog2.reserved[2], 0);

  ventuno_ipc_channel_outputs ch{};
  ch.seq = 7;
  ch.count = 8;
  ch.channels[0] = -1024;
  ch.channels[1] = 1024;
  EXPECT_EQ(ventuno_ipc_pack_channels(&ch, payload, &plen), VENTUNO_IPC_OK);
  n = ventuno_ipc_encode(VENTUNO_IPC_CHANNEL_OUTPUTS, payload, plen, frame,
                         sizeof(frame));
  ventuno_ipc_parser_reset(&parser);
  st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 1);
  ventuno_ipc_channel_outputs ch2{};
  EXPECT_EQ(ventuno_ipc_unpack_channels(decoded.payload, decoded.length, &ch2),
            VENTUNO_IPC_OK);
  EXPECT_EQ(ch2.seq, 7u);
  EXPECT_EQ(ch2.count, 8);
  EXPECT_EQ(ch2.channels[0], -1024);
  EXPECT_EQ(ch2.channels[1], 1024);

  ventuno_ipc_key_event key{};
  key.key_id = 3;
  key.event = VENTUNO_IPC_KEY_LONG;
  EXPECT_EQ(ventuno_ipc_pack_key_event(&key, payload, &plen), VENTUNO_IPC_OK);
  n = ventuno_ipc_encode(VENTUNO_IPC_KEY_EVENT, payload, plen, frame,
                         sizeof(frame));
  ventuno_ipc_parser_reset(&parser);
  st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 1);
  ventuno_ipc_key_event key2{};
  EXPECT_EQ(ventuno_ipc_unpack_key_event(decoded.payload, decoded.length, &key2),
            VENTUNO_IPC_OK);
  EXPECT_EQ(key2.key_id, 3);
  EXPECT_EQ(key2.event, VENTUNO_IPC_KEY_LONG);
  EXPECT_EQ(key2.reserved, 0);

  ventuno_ipc_telemetry_sample tel{};
  tel.id = 0x55aa00u;
  tel.value = -12345;
  tel.unit = 2;
  tel.prec = 1;
  EXPECT_EQ(ventuno_ipc_pack_telemetry(&tel, payload, &plen), VENTUNO_IPC_OK);
  n = ventuno_ipc_encode(VENTUNO_IPC_TELEMETRY_SAMPLE, payload, plen, frame,
                         sizeof(frame));
  ventuno_ipc_parser_reset(&parser);
  st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 1);
  ventuno_ipc_telemetry_sample tel2{};
  EXPECT_EQ(ventuno_ipc_unpack_telemetry(decoded.payload, decoded.length, &tel2),
            VENTUNO_IPC_OK);
  EXPECT_EQ(tel2.id, 0x55aa00u);
  EXPECT_EQ(tel2.value, -12345);
  EXPECT_EQ(tel2.unit, 2);
  EXPECT_EQ(tel2.prec, 1);
  EXPECT_EQ(tel2.flags, 0);

  ventuno_ipc_settings_apply apply{};
  apply.blob_crc = 0xdeadbeefu;
  apply.offset = 16;
  apply.chunk_len = 4;
  apply.flags = VENTUNO_IPC_SETTINGS_FLAG_LAST;
  apply.data[0] = 'Y';
  apply.data[1] = 'A';
  apply.data[2] = 'M';
  apply.data[3] = 'L';
  EXPECT_EQ(ventuno_ipc_pack_settings_apply(&apply, payload, &plen),
            VENTUNO_IPC_OK);
  n = ventuno_ipc_encode(VENTUNO_IPC_SETTINGS_APPLY, payload, plen, frame,
                         sizeof(frame));
  ventuno_ipc_parser_reset(&parser);
  st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 1);
  ventuno_ipc_settings_apply apply2{};
  EXPECT_EQ(
      ventuno_ipc_unpack_settings_apply(decoded.payload, decoded.length, &apply2),
      VENTUNO_IPC_OK);
  EXPECT_EQ(apply2.blob_crc, 0xdeadbeefu);
  EXPECT_EQ(apply2.offset, 16u);
  EXPECT_EQ(apply2.chunk_len, 4);
  EXPECT_EQ(apply2.flags, VENTUNO_IPC_SETTINGS_FLAG_LAST);
  EXPECT_EQ(apply2.data[0], 'Y');
  EXPECT_EQ(apply2.data[1], 'A');
  EXPECT_EQ(apply2.data[2], 'M');
  EXPECT_EQ(apply2.data[3], 'L');

  ventuno_ipc_settings_ack ack{};
  ack.blob_crc = 0xdeadbeefu;
  ack.received = 20;
  ack.status = 0;
  EXPECT_EQ(ventuno_ipc_pack_settings_ack(&ack, payload, &plen), VENTUNO_IPC_OK);
  n = ventuno_ipc_encode(VENTUNO_IPC_SETTINGS_ACK, payload, plen, frame,
                         sizeof(frame));
  ventuno_ipc_parser_reset(&parser);
  st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 1);
  ventuno_ipc_settings_ack ack2{};
  EXPECT_EQ(ventuno_ipc_unpack_settings_ack(decoded.payload, decoded.length, &ack2),
            VENTUNO_IPC_OK);
  EXPECT_EQ(ack2.blob_crc, 0xdeadbeefu);
  EXPECT_EQ(ack2.received, 20u);
  EXPECT_EQ(ack2.status, 0);

  ventuno_ipc_error err{};
  err.nack_type = VENTUNO_IPC_SETTINGS_APPLY;
  err.code = VENTUNO_IPC_ERR_OVERFLOW;
  EXPECT_EQ(ventuno_ipc_pack_error(&err, payload, &plen), VENTUNO_IPC_OK);
  n = ventuno_ipc_encode(VENTUNO_IPC_ERROR, payload, plen, frame, sizeof(frame));
  ventuno_ipc_parser_reset(&parser);
  st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 1);
  ventuno_ipc_error err2{};
  EXPECT_EQ(ventuno_ipc_unpack_error(decoded.payload, decoded.length, &err2),
            VENTUNO_IPC_OK);
  EXPECT_EQ(err2.nack_type, VENTUNO_IPC_SETTINGS_APPLY);
  EXPECT_EQ(err2.code, VENTUNO_IPC_ERR_OVERFLOW);
}

static void test_truncated_frame()
{
  uint8_t payload[8] = {};
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  uint16_t plen = 0;
  ventuno_ipc_heartbeat hb{};
  ventuno_ipc_pack_heartbeat(&hb, payload, &plen);
  int n = ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, payload, plen, frame,
                             sizeof(frame));
  EXPECT_TRUE(n > 2);

  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, frame, static_cast<size_t>(n) - 1, &decoded);
  EXPECT_EQ(st.frames, 0);
  EXPECT_EQ(st.last, VENTUNO_IPC_E_AGAIN);

  EXPECT_EQ(ventuno_ipc_parser_push(&parser, frame[n - 1], &decoded),
            VENTUNO_IPC_OK);
}

static void test_bad_crc()
{
  uint8_t payload[8] = {};
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  uint16_t plen = 0;
  ventuno_ipc_heartbeat hb{};
  ventuno_ipc_pack_heartbeat(&hb, payload, &plen);
  int n = ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, payload, plen, frame,
                             sizeof(frame));
  frame[n - 1] ^= 0xff;

  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 0);
  EXPECT_TRUE(st.bad_crc > 0);
  EXPECT_EQ(st.last, VENTUNO_IPC_E_BAD_CRC);

  n = ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, payload, plen, frame,
                         sizeof(frame));
  frame[VENTUNO_IPC_HEADER_SIZE] ^= 0xff;
  ventuno_ipc_parser_reset(&parser);
  st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.frames, 0);
  EXPECT_TRUE(st.bad_crc > 0);
}

static void test_unknown_version()
{
  uint8_t payload[8] = {};
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  uint16_t plen = 0;
  ventuno_ipc_heartbeat hb{};
  ventuno_ipc_pack_heartbeat(&hb, payload, &plen);
  int n = ventuno_ipc_encode_raw(99, VENTUNO_IPC_HEARTBEAT, payload, plen, frame,
                                 sizeof(frame));
  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.last, VENTUNO_IPC_E_BAD_VERSION);
  EXPECT_EQ(decoded.version, 99);
}

static void test_oversized_length()
{
  uint8_t junk[VENTUNO_IPC_HEADER_SIZE + 4] = {
      'E', 'T', 'X', 'Q', VENTUNO_IPC_VERSION, VENTUNO_IPC_HEARTBEAT,
      0x01, 0x01, /* length 257 LE */
      0, 0, 0, 0};
  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, junk, sizeof(junk), &decoded);
  EXPECT_EQ(st.frames, 0);
  EXPECT_TRUE(st.bad_length > 0);
}

static void test_unknown_type()
{
  uint8_t payload[1] = {0};
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  int n = ventuno_ipc_encode(0x7f, payload, 1, frame, sizeof(frame));
  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, frame, static_cast<size_t>(n), &decoded);
  EXPECT_EQ(st.last, VENTUNO_IPC_E_UNKNOWN_TYPE);
}

static void test_garbage_then_frame()
{
  uint8_t payload[8] = {};
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  uint16_t plen = 0;
  ventuno_ipc_heartbeat hb{};
  hb.uptime_ms = 99;
  ventuno_ipc_pack_heartbeat(&hb, payload, &plen);
  int n = ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, payload, plen, frame,
                             sizeof(frame));

  std::vector<uint8_t> stream = {0x00, 0xff, 'E', 'T', '?', 0x11};
  stream.insert(stream.end(), frame, frame + n);

  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, stream.data(), stream.size(), &decoded);
  EXPECT_EQ(st.frames, 1);
  EXPECT_EQ(st.last, VENTUNO_IPC_OK);
  ventuno_ipc_heartbeat hb2{};
  EXPECT_EQ(ventuno_ipc_unpack_heartbeat(decoded.payload, decoded.length, &hb2),
            VENTUNO_IPC_OK);
  EXPECT_EQ(hb2.uptime_ms, 99u);
}

static void test_reject_bad_payloads()
{
  uint8_t payload[VENTUNO_IPC_MAX_PAYLOAD];
  uint16_t plen = 0;
  ventuno_ipc_analog_snapshot analog{};
  analog.count = 0;
  EXPECT_EQ(ventuno_ipc_pack_analog(&analog, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);
  analog.count = 7;
  EXPECT_EQ(ventuno_ipc_pack_analog(&analog, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  uint8_t analog_wire[10] = {1, 0, 0, 0, 3, 0, 0, 0, 0, 1};
  EXPECT_EQ(ventuno_ipc_unpack_analog(analog_wire, sizeof(analog_wire), &analog),
            VENTUNO_IPC_E_BAD_PAYLOAD);
  analog_wire[4] = 0;
  EXPECT_EQ(ventuno_ipc_unpack_analog(analog_wire, sizeof(analog_wire), &analog),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  ventuno_ipc_channel_outputs ch{};
  ch.count = 0;
  EXPECT_EQ(ventuno_ipc_pack_channels(&ch, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);
  ch.count = 33;
  EXPECT_EQ(ventuno_ipc_pack_channels(&ch, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  uint8_t short_buf[4] = {1, 2, 3, 4};
  EXPECT_EQ(ventuno_ipc_unpack_channels(short_buf, sizeof(short_buf), &ch),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  ventuno_ipc_key_event key{};
  key.event = 0;
  EXPECT_EQ(ventuno_ipc_pack_key_event(&key, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);
  key.event = 4;
  EXPECT_EQ(ventuno_ipc_pack_key_event(&key, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);
  uint8_t key_wire[4] = {1, 0, 0, 0};
  EXPECT_EQ(ventuno_ipc_unpack_key_event(key_wire, 4, &key),
            VENTUNO_IPC_E_BAD_PAYLOAD);
  EXPECT_EQ(ventuno_ipc_unpack_key_event(key_wire, 3, &key),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  ventuno_ipc_heartbeat hb{};
  EXPECT_EQ(ventuno_ipc_unpack_heartbeat(payload, 7, &hb),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  ventuno_ipc_settings_apply apply{};
  apply.chunk_len = VENTUNO_IPC_SETTINGS_CHUNK_MAX + 1;
  EXPECT_EQ(ventuno_ipc_pack_settings_apply(&apply, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);
  apply.chunk_len = 1;
  apply.offset = 0xffffffffu;
  EXPECT_EQ(ventuno_ipc_pack_settings_apply(&apply, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);
  apply.offset = VENTUNO_IPC_SETTINGS_BLOB_MAX;
  apply.chunk_len = 1;
  EXPECT_EQ(ventuno_ipc_pack_settings_apply(&apply, payload, &plen),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  uint8_t apply_wire[13] = {};
  apply_wire[8] = 241;
  EXPECT_EQ(ventuno_ipc_unpack_settings_apply(apply_wire, 13, &apply),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  uint8_t wrap_wire[13] = {};
  wrap_wire[4] = 0xff;
  wrap_wire[5] = 0xff;
  wrap_wire[6] = 0xff;
  wrap_wire[7] = 0xff;
  wrap_wire[8] = 1;
  EXPECT_EQ(ventuno_ipc_unpack_settings_apply(wrap_wire, 13, &apply),
            VENTUNO_IPC_E_BAD_PAYLOAD);

  EXPECT_TRUE(ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, payload, 8, nullptr, 8) <
              0);
  uint8_t tiny[4];
  EXPECT_TRUE(ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, payload, 8, tiny,
                                 sizeof(tiny)) < 0);
  EXPECT_TRUE(ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, nullptr, 0, payload,
                                 sizeof(payload)) > 0);
  uint8_t max_payload[VENTUNO_IPC_MAX_PAYLOAD] = {};
  uint8_t max_frame[VENTUNO_IPC_MAX_FRAME];
  EXPECT_EQ(ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, max_payload,
                               VENTUNO_IPC_MAX_PAYLOAD, max_frame,
                               sizeof(max_frame)),
            (int)VENTUNO_IPC_MAX_FRAME);
  EXPECT_TRUE(ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, max_payload,
                                 VENTUNO_IPC_MAX_PAYLOAD + 1, max_frame,
                                 sizeof(max_frame)) < 0);
}

static void test_heartbeat_timeout()
{
  ventuno_ipc_link link;
  ventuno_ipc_link_init(&link, 0);
  EXPECT_EQ(link.up, 0);

  EXPECT_EQ(ventuno_ipc_link_on_rx(&link, 10), VENTUNO_IPC_LINK_UP);
  EXPECT_EQ(link.up, 1);
  EXPECT_EQ(ventuno_ipc_link_tick(&link, 500), VENTUNO_IPC_LINK_NEED_HEARTBEAT);
  ventuno_ipc_link_on_tx(&link, 500);
  EXPECT_EQ(ventuno_ipc_link_tick(&link, 600), VENTUNO_IPC_LINK_NONE);
  EXPECT_EQ(ventuno_ipc_link_tick(&link, 10 + VENTUNO_IPC_LINK_TIMEOUT_MS),
            VENTUNO_IPC_LINK_DOWN);
  EXPECT_EQ(link.up, 0);
  EXPECT_EQ(ventuno_ipc_link_on_rx(&link, 2000), VENTUNO_IPC_LINK_UP);
}

static void test_crc16_vector()
{
  const uint8_t ascii[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  EXPECT_EQ(ventuno_ipc_crc16(ascii, sizeof(ascii)), 0x29b1);
}

static void test_heartbeat_golden_bytes()
{
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  int n = encode_heartbeat(0x01020304u, 0x11, frame, sizeof(frame));
  const uint8_t expect[] = {0x45, 0x54, 0x58, 0x51, 0x01, 0x01, 0x08, 0x00,
                            0x04, 0x03, 0x02, 0x01, 0x00, 0x11, 0x00, 0x00,
                            0x1b, 0x2d};
  EXPECT_EQ(n, (int)sizeof(expect));
  EXPECT_EQ(std::memcmp(frame, expect, sizeof(expect)), 0);
}

static void test_two_frames_no_reset()
{
  uint8_t a[VENTUNO_IPC_MAX_FRAME];
  uint8_t b[VENTUNO_IPC_MAX_FRAME];
  int na = encode_heartbeat(1, 0, a, sizeof(a));
  int nb = encode_heartbeat(2, 0, b, sizeof(b));
  std::vector<uint8_t> stream(a, a + na);
  stream.insert(stream.end(), b, b + nb);

  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, stream.data(), stream.size(), &decoded);
  EXPECT_EQ(st.frames, 2);
  EXPECT_EQ(st.last, VENTUNO_IPC_OK);
  ventuno_ipc_heartbeat hb{};
  EXPECT_EQ(ventuno_ipc_unpack_heartbeat(decoded.payload, decoded.length, &hb),
            VENTUNO_IPC_OK);
  EXPECT_EQ(hb.uptime_ms, 2u);
}

static void test_bad_crc_then_valid_without_extra_byte()
{
  uint8_t junk_payload[VENTUNO_IPC_MAX_PAYLOAD];
  std::memset(junk_payload, 0xa5, sizeof(junk_payload));
  uint8_t envelope[VENTUNO_IPC_MAX_FRAME];
  int nenv = ventuno_ipc_encode(VENTUNO_IPC_HEARTBEAT, junk_payload,
                                VENTUNO_IPC_MAX_PAYLOAD, envelope, sizeof(envelope));
  EXPECT_EQ(nenv, (int)VENTUNO_IPC_MAX_FRAME);

  uint8_t good[VENTUNO_IPC_MAX_FRAME];
  int ngood = encode_heartbeat(77, 0, good, sizeof(good));
  EXPECT_EQ(ngood, 18);
  std::memcpy(envelope + nenv - ngood, good, static_cast<size_t>(ngood));

  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, envelope, static_cast<size_t>(nenv), &decoded);
  EXPECT_EQ(st.frames, 1);
  EXPECT_EQ(st.last, VENTUNO_IPC_OK);
  ventuno_ipc_heartbeat hb{};
  EXPECT_EQ(ventuno_ipc_unpack_heartbeat(decoded.payload, decoded.length, &hb),
            VENTUNO_IPC_OK);
  EXPECT_EQ(hb.uptime_ms, 77u);
}

static int capture_tx(const uint8_t* data, size_t len, void* ctx)
{
  auto* out = static_cast<std::vector<uint8_t>*>(ctx);
  out->insert(out->end(), data, data + len);
  return 0;
}

static void test_bridge_rx_timestamp_and_timeout()
{
  ventuno_ipc_bridge bridge;
  ventuno_ipc_bridge_init(&bridge, 0);

  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  int n = encode_heartbeat(1, 0, frame, sizeof(frame));
  for (int i = 0; i < n; i++) {
    ventuno_ipc_bridge_rx_byte(&bridge, frame[i], 10);
  }
  EXPECT_TRUE(ventuno_ipc_bridge_link_up(&bridge));
  EXPECT_EQ(ventuno_ipc_bridge_poll(&bridge, 10 + VENTUNO_IPC_LINK_TIMEOUT_MS - 1),
            VENTUNO_IPC_LINK_NEED_HEARTBEAT);
  EXPECT_TRUE(ventuno_ipc_bridge_link_up(&bridge));
  EXPECT_EQ(ventuno_ipc_bridge_down_sticky(&bridge), 0);

  ventuno_ipc_bridge idle;
  ventuno_ipc_bridge_init(&idle, 0);
  for (int i = 0; i < n; i++) {
    ventuno_ipc_bridge_rx_byte(&idle, frame[i], 0);
  }
  EXPECT_TRUE(ventuno_ipc_bridge_link_up(&idle));
  EXPECT_EQ(ventuno_ipc_bridge_poll(&idle, VENTUNO_IPC_LINK_TIMEOUT_MS),
            VENTUNO_IPC_LINK_DOWN);
  EXPECT_TRUE(ventuno_ipc_bridge_down_sticky(&idle));
  EXPECT_EQ(ventuno_ipc_bridge_link_up(&idle), 0);
}

static void test_bridge_settings_nack_and_heartbeat_tx()
{
  ventuno_ipc_bridge bridge;
  std::vector<uint8_t> tx;
  ventuno_ipc_bridge_init(&bridge, 0);
  ventuno_ipc_bridge_set_tx(&bridge, capture_tx, &tx);

  uint8_t apply_payload[13] = {};
  apply_payload[8] = 241;
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  int n = ventuno_ipc_encode(VENTUNO_IPC_SETTINGS_APPLY, apply_payload, 13, frame,
                             sizeof(frame));
  for (int i = 0; i < n; i++) {
    ventuno_ipc_bridge_rx_byte(&bridge, frame[i], 5);
  }
  EXPECT_EQ(bridge.settings_applied, 0);
  EXPECT_TRUE(tx.size() > 0);

  ventuno_ipc_parser parser;
  ventuno_ipc_frame decoded{};
  ventuno_ipc_parser_reset(&parser);
  feed_stats st = feed_all(&parser, tx.data(), tx.size(), &decoded);
  EXPECT_EQ(st.frames, 1);
  EXPECT_EQ(decoded.type, VENTUNO_IPC_ERROR);

  tx.clear();
  EXPECT_EQ(ventuno_ipc_bridge_poll(&bridge, 5 + VENTUNO_IPC_HEARTBEAT_PERIOD_MS),
            VENTUNO_IPC_LINK_NEED_HEARTBEAT);
  EXPECT_TRUE(tx.size() > 0);
}

int main()
{
  test_roundtrip_all_types();
  test_truncated_frame();
  test_bad_crc();
  test_unknown_version();
  test_oversized_length();
  test_unknown_type();
  test_garbage_then_frame();
  test_reject_bad_payloads();
  test_heartbeat_timeout();
  test_crc16_vector();
  test_heartbeat_golden_bytes();
  test_two_frames_no_reset();
  test_bad_crc_then_valid_without_extra_byte();
  test_bridge_rx_timestamp_and_timeout();
  test_bridge_settings_nack_and_heartbeat_tx();

  if (g_failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", g_failures);
    return 1;
  }
  std::printf("ventuno ipc tests passed\n");
  return 0;
}
