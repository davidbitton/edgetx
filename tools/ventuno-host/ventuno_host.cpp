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

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <unistd.h>

#if defined(__APPLE__) || defined(__linux__)
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <termios.h>
#if defined(__linux__)
#include <stdlib.h>
#endif
#if !defined(__APPLE__)
#include <pty.h>
#else
#include <util.h>
#endif
#endif

struct host_opts {
  const char* device = nullptr;
  const char* socket_path = nullptr;
  bool pty = false;
  bool self_test = false;
  bool listen = false;
};

static void usage()
{
  std::fprintf(stderr,
               "usage: ventuno-host [--device PATH] [--pty] [--socket PATH]\n"
               "                    [--listen] [--self-test]\n");
}

static uint32_t now_ms_from_ticks(uint32_t* ticks)
{
  *ticks += 10;
  return *ticks;
}

static int write_all(int fd, const uint8_t* data, size_t len)
{
  size_t off = 0;
  while (off < len) {
    ssize_t n = write(fd, data + off, len - off);
    if (n < 0) {
      if (errno == EINTR) {
        continue;
      }
      return -1;
    }
    off += static_cast<size_t>(n);
  }
  return 0;
}

static int send_msg(int fd, uint8_t type, const uint8_t* payload, uint16_t len)
{
  uint8_t frame[VENTUNO_IPC_MAX_FRAME];
  int n = ventuno_ipc_encode(type, payload, len, frame, sizeof(frame));
  if (n < 0) {
    return n;
  }
  return write_all(fd, frame, static_cast<size_t>(n));
}

static void log_frame(const ventuno_ipc_frame* frame)
{
  switch (frame->type) {
    case VENTUNO_IPC_HEARTBEAT: {
      ventuno_ipc_heartbeat hb{};
      if (ventuno_ipc_unpack_heartbeat(frame->payload, frame->length, &hb) !=
          VENTUNO_IPC_OK) {
        std::fprintf(stderr, "host: malformed heartbeat\n");
        return;
      }
      std::printf("heartbeat role=%u uptime_ms=%u\n", hb.role, hb.uptime_ms);
      break;
    }
    case VENTUNO_IPC_ANALOG_SNAPSHOT: {
      ventuno_ipc_analog_snapshot analog{};
      if (ventuno_ipc_unpack_analog(frame->payload, frame->length, &analog) !=
          VENTUNO_IPC_OK) {
        std::fprintf(stderr, "host: malformed analog snapshot\n");
        return;
      }
      std::printf("analog seq=%u", analog.seq);
      for (uint8_t i = 0; i < analog.count; i++) {
        std::printf(" A%u=%u", i, analog.values[i]);
      }
      std::printf("\n");
      break;
    }
    case VENTUNO_IPC_CHANNEL_OUTPUTS: {
      ventuno_ipc_channel_outputs ch{};
      if (ventuno_ipc_unpack_channels(frame->payload, frame->length, &ch) !=
          VENTUNO_IPC_OK) {
        std::fprintf(stderr, "host: malformed channel outputs\n");
        return;
      }
      std::printf("channels seq=%u", ch.seq);
      for (uint8_t i = 0; i < ch.count; i++) {
        std::printf(" CH%u=%d", i + 1, ch.channels[i]);
      }
      std::printf("\n");
      break;
    }
    case VENTUNO_IPC_KEY_EVENT: {
      ventuno_ipc_key_event key{};
      if (ventuno_ipc_unpack_key_event(frame->payload, frame->length, &key) !=
          VENTUNO_IPC_OK) {
        std::fprintf(stderr, "host: malformed key event\n");
        return;
      }
      std::printf("key id=%u event=%u\n", key.key_id, key.event);
      break;
    }
    case VENTUNO_IPC_TELEMETRY_SAMPLE: {
      ventuno_ipc_telemetry_sample tel{};
      if (ventuno_ipc_unpack_telemetry(frame->payload, frame->length, &tel) !=
          VENTUNO_IPC_OK) {
        std::fprintf(stderr, "host: malformed telemetry\n");
        return;
      }
      std::printf("telemetry id=%u value=%d\n", tel.id, tel.value);
      break;
    }
    case VENTUNO_IPC_SETTINGS_ACK: {
      ventuno_ipc_settings_ack ack{};
      if (ventuno_ipc_unpack_settings_ack(frame->payload, frame->length, &ack) !=
          VENTUNO_IPC_OK) {
        std::fprintf(stderr, "host: malformed settings ack\n");
        return;
      }
      std::printf("settings-ack crc=0x%08x received=%u status=%u\n", ack.blob_crc,
                  ack.received, ack.status);
      break;
    }
    case VENTUNO_IPC_ERROR: {
      ventuno_ipc_error err{};
      if (ventuno_ipc_unpack_error(frame->payload, frame->length, &err) !=
          VENTUNO_IPC_OK) {
        std::fprintf(stderr, "host: malformed error\n");
        return;
      }
      std::printf("error nack_type=%u code=%u\n", err.nack_type, err.code);
      break;
    }
    default:
      std::printf("frame type=0x%02x len=%u\n", frame->type, frame->length);
      break;
  }
}

static int send_error(int fd, uint8_t nack_type, uint8_t code)
{
  uint8_t payload[4];
  uint16_t plen = 0;
  ventuno_ipc_error err{};
  err.nack_type = nack_type;
  err.code = code;
  if (ventuno_ipc_pack_error(&err, payload, &plen) != VENTUNO_IPC_OK) {
    return -1;
  }
  return send_msg(fd, VENTUNO_IPC_ERROR, payload, plen);
}

static int send_heartbeat(int fd, uint32_t now_ms)
{
  uint8_t payload[8];
  uint16_t plen = 0;
  ventuno_ipc_heartbeat hb{};
  hb.uptime_ms = now_ms;
  hb.role = VENTUNO_IPC_ROLE_SOC;
  if (ventuno_ipc_pack_heartbeat(&hb, payload, &plen) != VENTUNO_IPC_OK) {
    return -1;
  }
  return send_msg(fd, VENTUNO_IPC_HEARTBEAT, payload, plen);
}

static int configure_tty(int fd)
{
  termios tio{};
  if (tcgetattr(fd, &tio) != 0) {
    return 0;
  }
  cfmakeraw(&tio);
  cfsetispeed(&tio, B115200);
  cfsetospeed(&tio, B115200);
  tio.c_cflag |= CLOCAL | CREAD;
  if (tcsetattr(fd, TCSANOW, &tio) != 0) {
    return -1;
  }
  return 0;
}

static int open_device(const char* path)
{
  int fd = open(path, O_RDWR | O_NOCTTY);
  if (fd < 0) {
    std::perror("open device");
    return -1;
  }
  if (configure_tty(fd) < 0) {
    std::perror("tcsetattr");
    close(fd);
    return -1;
  }
  return fd;
}

static int open_pty(std::string* slave_name)
{
  int master = posix_openpt(O_RDWR | O_NOCTTY);
  if (master < 0) {
    std::perror("posix_openpt");
    return -1;
  }
  if (grantpt(master) != 0 || unlockpt(master) != 0) {
    std::perror("pty setup");
    close(master);
    return -1;
  }
  const char* name = ptsname(master);
  if (name == nullptr) {
    std::perror("ptsname");
    close(master);
    return -1;
  }
  *slave_name = name;
  configure_tty(master);
  std::printf("pty slave %s\n", name);
  std::fflush(stdout);
  return master;
}

static int open_unix_socket(const char* path, bool listen_mode)
{
  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) {
    std::perror("socket");
    return -1;
  }

  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);

  if (listen_mode) {
    unlink(path);
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
      std::perror("bind");
      close(fd);
      return -1;
    }
    if (listen(fd, 1) != 0) {
      std::perror("listen");
      close(fd);
      return -1;
    }
    std::printf("listening on %s\n", path);
    std::fflush(stdout);
    int client = accept(fd, nullptr, nullptr);
    close(fd);
    if (client < 0) {
      std::perror("accept");
      return -1;
    }
    return client;
  }

  if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    std::perror("connect");
    close(fd);
    return -1;
  }
  return fd;
}

struct host_rx_state {
  int saw_hb;
  int saw_analog;
  int saw_ch;
  int saw_ack;
  ventuno_ipc_heartbeat hb;
  ventuno_ipc_analog_snapshot analog;
  ventuno_ipc_channel_outputs ch;
  ventuno_ipc_settings_ack ack;
};

static void record_frame(const ventuno_ipc_frame* frame, host_rx_state* state)
{
  if (state == nullptr) {
    return;
  }
  if (frame->type == VENTUNO_IPC_HEARTBEAT &&
      ventuno_ipc_unpack_heartbeat(frame->payload, frame->length, &state->hb) ==
          VENTUNO_IPC_OK) {
    state->saw_hb = 1;
  } else if (frame->type == VENTUNO_IPC_ANALOG_SNAPSHOT &&
             ventuno_ipc_unpack_analog(frame->payload, frame->length,
                                       &state->analog) == VENTUNO_IPC_OK) {
    state->saw_analog = 1;
  } else if (frame->type == VENTUNO_IPC_CHANNEL_OUTPUTS &&
             ventuno_ipc_unpack_channels(frame->payload, frame->length,
                                         &state->ch) == VENTUNO_IPC_OK) {
    state->saw_ch = 1;
  } else if (frame->type == VENTUNO_IPC_SETTINGS_ACK &&
             ventuno_ipc_unpack_settings_ack(frame->payload, frame->length,
                                             &state->ack) == VENTUNO_IPC_OK) {
    state->saw_ack = 1;
  }
}

static int run_client(int fd, uint32_t max_ms, host_rx_state* state)
{
  ventuno_ipc_parser parser;
  ventuno_ipc_link link;
  uint32_t ticks = 0;
  uint32_t now = 0;

  ventuno_ipc_parser_reset(&parser);
  ventuno_ipc_link_init(&link, 0);

  if (send_heartbeat(fd, 0) == 0) {
    ventuno_ipc_link_on_tx(&link, 0);
  }

  while (max_ms == 0 || now < max_ms) {
    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(fd, &rfds);
    timeval tv{};
    tv.tv_usec = 10 * 1000;

    int sel = select(fd + 1, &rfds, nullptr, nullptr, &tv);
    now = now_ms_from_ticks(&ticks);

    if (sel < 0) {
      if (errno == EINTR) {
        continue;
      }
      std::perror("select");
      return 1;
    }

    if (sel > 0 && FD_ISSET(fd, &rfds)) {
      uint8_t buf[128];
      ssize_t n = read(fd, buf, sizeof(buf));
      if (n == 0) {
        std::fprintf(stderr, "host: peer closed\n");
        return 0;
      }
      if (n < 0) {
        if (errno == EINTR || errno == EAGAIN) {
          continue;
        }
        std::perror("read");
        return 1;
      }
      for (ssize_t i = 0; i < n; i++) {
        ventuno_ipc_frame frame{};
        int st = ventuno_ipc_parser_push(&parser, buf[i], &frame);
        if (st == VENTUNO_IPC_OK) {
          ventuno_ipc_link_on_rx(&link, now);
          log_frame(&frame);
          record_frame(&frame, state);
        } else if (st == VENTUNO_IPC_E_BAD_VERSION) {
          std::fprintf(stderr, "host: version mismatch (%u)\n", frame.version);
          send_error(fd, frame.type, VENTUNO_IPC_ERR_VERSION);
        } else if (st == VENTUNO_IPC_E_UNKNOWN_TYPE) {
          std::fprintf(stderr, "host: unknown type 0x%02x\n", frame.type);
          send_error(fd, frame.type, VENTUNO_IPC_ERR_UNKNOWN_TYPE);
        } else if (st == VENTUNO_IPC_E_BAD_CRC) {
          std::fprintf(stderr, "host: bad crc\n");
        } else if (st == VENTUNO_IPC_E_BAD_LENGTH) {
          std::fprintf(stderr, "host: oversized length\n");
        }
      }
    }

    enum ventuno_ipc_link_event ev = ventuno_ipc_link_tick(&link, now);
    if (ev == VENTUNO_IPC_LINK_DOWN) {
      std::fprintf(stderr, "host: link down\n");
    } else if (ev == VENTUNO_IPC_LINK_NEED_HEARTBEAT) {
      if (send_heartbeat(fd, now) == 0) {
        ventuno_ipc_link_on_tx(&link, now);
      }
    }
  }
  return 0;
}

static int fake_mcu_once(int fd)
{
  uint8_t payload[VENTUNO_IPC_MAX_PAYLOAD];
  uint16_t plen = 0;

  ventuno_ipc_heartbeat hb{};
  hb.uptime_ms = 1234;
  hb.role = VENTUNO_IPC_ROLE_MCU;
  if (ventuno_ipc_pack_heartbeat(&hb, payload, &plen) != VENTUNO_IPC_OK ||
      send_msg(fd, VENTUNO_IPC_HEARTBEAT, payload, plen) != 0) {
    return 1;
  }

  ventuno_ipc_analog_snapshot analog{};
  analog.seq = 1;
  analog.count = 6;
  analog.values[0] = 100;
  analog.values[1] = 200;
  analog.values[2] = 300;
  analog.values[3] = 400;
  analog.values[4] = 500;
  analog.values[5] = 3300;
  if (ventuno_ipc_pack_analog(&analog, payload, &plen) != VENTUNO_IPC_OK ||
      send_msg(fd, VENTUNO_IPC_ANALOG_SNAPSHOT, payload, plen) != 0) {
    return 1;
  }

  ventuno_ipc_channel_outputs ch{};
  ch.seq = 1;
  ch.count = 4;
  ch.channels[0] = -100;
  ch.channels[1] = 0;
  ch.channels[2] = 250;
  ch.channels[3] = 1024;
  if (ventuno_ipc_pack_channels(&ch, payload, &plen) != VENTUNO_IPC_OK ||
      send_msg(fd, VENTUNO_IPC_CHANNEL_OUTPUTS, payload, plen) != 0) {
    return 1;
  }
  return 0;
}

static int mcu_ack_settings(int fd)
{
  uint8_t buf[256];
  ssize_t n = read(fd, buf, sizeof(buf));
  if (n <= 0) {
    return 1;
  }

  ventuno_ipc_parser parser;
  ventuno_ipc_frame frame{};
  ventuno_ipc_parser_reset(&parser);
  for (ssize_t i = 0; i < n; i++) {
    int st = ventuno_ipc_parser_push(&parser, buf[i], &frame);
    if (st != VENTUNO_IPC_OK || frame.type != VENTUNO_IPC_SETTINGS_APPLY) {
      continue;
    }
    ventuno_ipc_settings_apply apply{};
    if (ventuno_ipc_unpack_settings_apply(frame.payload, frame.length, &apply) !=
        VENTUNO_IPC_OK) {
      return 1;
    }
    uint8_t payload[12];
    uint16_t plen = 0;
    ventuno_ipc_settings_ack ack{};
    ack.blob_crc = apply.blob_crc;
    ack.received = apply.offset + apply.chunk_len;
    if (ventuno_ipc_pack_settings_ack(&ack, payload, &plen) != VENTUNO_IPC_OK ||
        send_msg(fd, VENTUNO_IPC_SETTINGS_ACK, payload, plen) != 0) {
      return 1;
    }
    return 0;
  }
  return 1;
}

static int run_self_test()
{
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
    std::perror("socketpair");
    return 1;
  }

  if (fake_mcu_once(sv[0]) != 0) {
    close(sv[0]);
    close(sv[1]);
    return 1;
  }

  host_rx_state state{};
  if (run_client(sv[1], 50, &state) != 0) {
    close(sv[0]);
    close(sv[1]);
    return 1;
  }

  if (!state.saw_hb || state.hb.uptime_ms != 1234 ||
      state.hb.role != VENTUNO_IPC_ROLE_MCU) {
    std::fprintf(stderr, "self-test: heartbeat mismatch\n");
    close(sv[0]);
    close(sv[1]);
    return 1;
  }
  if (!state.saw_analog || state.analog.count != 6 ||
      state.analog.values[0] != 100 || state.analog.values[5] != 3300) {
    std::fprintf(stderr, "self-test: analog mismatch\n");
    close(sv[0]);
    close(sv[1]);
    return 1;
  }
  if (!state.saw_ch || state.ch.count != 4 || state.ch.channels[0] != -100 ||
      state.ch.channels[3] != 1024) {
    std::fprintf(stderr, "self-test: channel mismatch\n");
    close(sv[0]);
    close(sv[1]);
    return 1;
  }

  uint8_t apply_payload[VENTUNO_IPC_MAX_PAYLOAD];
  uint16_t plen = 0;
  ventuno_ipc_settings_apply apply{};
  apply.blob_crc = 0xcafef00du;
  apply.chunk_len = 4;
  apply.flags = VENTUNO_IPC_SETTINGS_FLAG_LAST;
  apply.data[0] = 'Y';
  apply.data[1] = 'A';
  apply.data[2] = 'M';
  apply.data[3] = 'L';
  if (ventuno_ipc_pack_settings_apply(&apply, apply_payload, &plen) !=
          VENTUNO_IPC_OK ||
      send_msg(sv[1], VENTUNO_IPC_SETTINGS_APPLY, apply_payload, plen) != 0) {
    close(sv[0]);
    close(sv[1]);
    return 1;
  }
  if (mcu_ack_settings(sv[0]) != 0) {
    std::fprintf(stderr, "self-test: MCU ACK failed\n");
    close(sv[0]);
    close(sv[1]);
    return 1;
  }

  host_rx_state ack_state{};
  if (run_client(sv[1], 50, &ack_state) != 0 || !ack_state.saw_ack ||
      ack_state.ack.blob_crc != 0xcafef00du || ack_state.ack.received != 4) {
    std::fprintf(stderr, "self-test: settings ACK mismatch\n");
    close(sv[0]);
    close(sv[1]);
    return 1;
  }

  close(sv[0]);
  close(sv[1]);
  std::printf("self-test passed\n");
  return 0;
}

static int parse_args(int argc, char** argv, host_opts* opts)
{
  for (int i = 1; i < argc; i++) {
    if (std::strcmp(argv[i], "--device") == 0 && i + 1 < argc) {
      opts->device = argv[++i];
    } else if (std::strcmp(argv[i], "--socket") == 0 && i + 1 < argc) {
      opts->socket_path = argv[++i];
    } else if (std::strcmp(argv[i], "--pty") == 0) {
      opts->pty = true;
    } else if (std::strcmp(argv[i], "--listen") == 0) {
      opts->listen = true;
    } else if (std::strcmp(argv[i], "--self-test") == 0) {
      opts->self_test = true;
    } else if (std::strcmp(argv[i], "--help") == 0) {
      usage();
      return 1;
    } else {
      usage();
      return -1;
    }
  }
  return 0;
}

int main(int argc, char** argv)
{
  host_opts opts;
  int parsed = parse_args(argc, argv, &opts);
  if (parsed != 0) {
    return parsed < 0 ? 2 : 0;
  }

  if (opts.self_test) {
    return run_self_test();
  }

  int fd = -1;
  std::string pty_slave;
  if (opts.device != nullptr) {
    fd = open_device(opts.device);
  } else if (opts.pty) {
    fd = open_pty(&pty_slave);
  } else if (opts.socket_path != nullptr) {
    fd = open_unix_socket(opts.socket_path, opts.listen);
  } else {
    usage();
    return 2;
  }

  if (fd < 0) {
    return 1;
  }

  int rc = run_client(fd, 0, nullptr);
  close(fd);
  return rc;
}
