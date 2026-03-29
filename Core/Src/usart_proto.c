#include "usart_proto.h"

#include "buzzer_rtttl.h"
#include "usart.h"
#include "stm32f1xx_hal.h"

#include <string.h>

volatile int16_t g_proto_temp_threshold_x10 = 280;
volatile uint8_t g_proto_ldr_threshold_pct = 30u;
volatile uint8_t g_proto_servo_manual = 0u;
volatile uint8_t g_proto_servo_manual_angle = 0u;

static volatile uint8_t s_rtttl_play_pending;

#define RX_PARSE_CAP 1024u
static uint8_t s_rx_parse[RX_PARSE_CAP];
static uint16_t s_rx_parse_len;

static uint32_t s_last_telem_ms;

static int16_t read_le16(const uint8_t *p)
{
  return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void write_le16(uint8_t *p, int16_t v)
{
  p[0] = (uint8_t)((uint16_t)v & 0xFFu);
  p[1] = (uint8_t)(((uint16_t)v >> 8) & 0xFFu);
}

static void write_le_u16(uint8_t *p, uint16_t v)
{
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

uint8_t proto_crc8(const uint8_t *data, uint16_t len)
{
  uint8_t crc = 0u;
  for (uint16_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++) {
      if (crc & 0x80u) {
        crc = (uint8_t)((crc << 1) ^ 0x07u);
      } else {
        crc = (uint8_t)(crc << 1);
      }
    }
  }
  return crc;
}

static void send_frame(uint8_t cmd, const uint8_t *data, uint8_t len)
{
  if (len > PROTO_MAX_DATA) {
    return;
  }
  uint8_t pkt[6u + PROTO_MAX_DATA];
  pkt[0] = PROTO_SOF0;
  pkt[1] = PROTO_SOF1;
  pkt[2] = PROTO_VER;
  pkt[3] = cmd;
  pkt[4] = len;
  if (len > 0u && data != NULL) {
    memcpy(pkt + 5u, data, len);
  }
  pkt[5u + len] = proto_crc8(pkt + 2u, (uint16_t)(3u + len));
  USART_SendBytes(pkt, (uint16_t)(6u + len));
}

static void handle_cmd(uint8_t cmd, const uint8_t *data, uint8_t len)
{
  uint8_t ack_err = 0u;
  switch (cmd) {
    case CMD_SET_TEMP_THRESHOLD:
      if (len >= 2u) {
        g_proto_temp_threshold_x10 = read_le16(data);
      } else {
        ack_err = 1u;
      }
      break;
    case CMD_SET_LDR_THRESHOLD:
      if (len >= 1u) {
        g_proto_ldr_threshold_pct = data[0];
      } else {
        ack_err = 1u;
      }
      break;
    case CMD_SET_SERVO_ANGLE:
      if (len >= 1u) {
        g_proto_servo_manual_angle = data[0];
        if (g_proto_servo_manual_angle > 180u) {
          g_proto_servo_manual_angle = 180u;
        }
      } else {
        ack_err = 1u;
      }
      break;
    case CMD_SET_SERVO_MODE:
      if (len >= 1u) {
        g_proto_servo_manual = data[0] ? 1u : 0u;
      } else {
        ack_err = 1u;
      }
      break;
    case CMD_RTTTL_APPEND:
      Buzzer_RtttlAppend(data, len);
      break;
    case CMD_RTTTL_CLEAR:
      Buzzer_RtttlClear();
      break;
    case CMD_RTTTL_PLAY:
      s_rtttl_play_pending = 1u;
      break;
    default:
      ack_err = 0xFFu;
      break;
  }
  uint8_t a[2] = {cmd, ack_err};
  send_frame(0x81u, a, 2u);
}

void usart_proto_feed(const uint8_t *data, uint16_t len)
{
  if (data == NULL || len == 0u) {
    return;
  }
  for (uint16_t i = 0; i < len; i++) {
    if (s_rx_parse_len >= RX_PARSE_CAP) {
      s_rx_parse_len = 0u;
    }
    s_rx_parse[s_rx_parse_len++] = data[i];
  }
  uint16_t off = 0u;
  while (s_rx_parse_len - off >= 6u) {
    while (off + 2u <= s_rx_parse_len && (s_rx_parse[off] != PROTO_SOF0 || s_rx_parse[off + 1u] != PROTO_SOF1)) {
      off++;
    }
    if (s_rx_parse_len - off < 6u) {
      break;
    }
    uint8_t ver = s_rx_parse[off + 2u];
    uint8_t cmd = s_rx_parse[off + 3u];
    uint8_t dlen = s_rx_parse[off + 4u];
    if (ver != PROTO_VER || dlen > PROTO_MAX_DATA) {
      off++;
      continue;
    }
    if (s_rx_parse_len - off < (uint16_t)(6u + dlen)) {
      break;
    }
    uint8_t crc_rx = s_rx_parse[off + 5u + dlen];
    uint8_t crc_ok = proto_crc8(s_rx_parse + off + 2u, (uint16_t)(3u + dlen));
    if (crc_rx != crc_ok) {
      off++;
      continue;
    }
    handle_cmd(cmd, s_rx_parse + off + 5u, dlen);
    off = (uint16_t)(off + 6u + dlen);
  }
  if (off > 0u) {
    uint16_t rem = (uint16_t)(s_rx_parse_len - off);
    memmove(s_rx_parse, s_rx_parse + off, rem);
    s_rx_parse_len = rem;
  }
}

void usart_proto_send_ack(uint8_t for_cmd, uint8_t err)
{
  uint8_t a[2] = {for_cmd, err};
  send_frame(0x81u, a, 2u);
}

void usart_proto_send_telemetry(int16_t temp_x10, uint16_t hum_x10, uint8_t presence,
                                uint8_t servo_angle, uint8_t temp_hot, uint8_t btn_toggle,
                                uint8_t servo_manual, int16_t thresh_temp_x10, uint8_t ldr_thresh_pct)
{
  uint8_t d[11];
  write_le16(d + 0, temp_x10);
  write_le_u16(d + 2, hum_x10);
  d[4] = presence ? 1u : 0u;
  d[5] = servo_angle;
  uint8_t flags = 0u;
  if (temp_hot) {
    flags |= 0x01u;
  }
  if (btn_toggle) {
    flags |= 0x02u;
  }
  if (servo_manual) {
    flags |= 0x04u;
  }
  d[6] = flags;
  write_le16(d + 7, thresh_temp_x10);
  d[9] = ldr_thresh_pct;
  d[10] = 0u;
  send_frame(CMD_TELEMETRY, d, 11u);
}

uint8_t usart_proto_consume_rtttl_play(void)
{
  if (s_rtttl_play_pending == 0u) {
    return 0u;
  }
  s_rtttl_play_pending = 0u;
  return 1u;
}

void usart_proto_tick_telemetry(int16_t temp_x10, uint16_t hum_x10, uint8_t presence,
                                 uint8_t servo_angle, uint8_t temp_hot, uint8_t btn_toggle,
                                 uint8_t servo_manual, int16_t thresh_temp_x10, uint8_t ldr_thresh_pct,
                                 uint32_t period_ms)
{
  uint32_t t = HAL_GetTick();
  if ((t - s_last_telem_ms) >= period_ms) {
    s_last_telem_ms = t;
    usart_proto_send_telemetry(temp_x10, hum_x10, presence, servo_angle, temp_hot, btn_toggle,
                               servo_manual, thresh_temp_x10, ldr_thresh_pct);
  }
}
