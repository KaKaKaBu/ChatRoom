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

/**
 * @brief 从小端字节流读取 16 位有符号整数。
 * @param p 指向至少 2 字节数据的指针。
 * @return 解析得到的 int16_t 值。
 */
static int16_t read_le16(const uint8_t *p)
{
  return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/**
 * @brief 将 16 位有符号整数按小端格式写入缓冲区。
 * @param p 目标缓冲区指针，至少 2 字节。
 * @param v 待写入的 int16_t 值。
 * @return 无。
 */
static void write_le16(uint8_t *p, int16_t v)
{
  p[0] = (uint8_t)((uint16_t)v & 0xFFu);
  p[1] = (uint8_t)(((uint16_t)v >> 8) & 0xFFu);
}

/**
 * @brief 将 16 位无符号整数按小端格式写入缓冲区。
 * @param p 目标缓冲区指针，至少 2 字节。
 * @param v 待写入的 uint16_t 值。
 * @return 无。
 */
static void write_le_u16(uint8_t *p, uint16_t v)
{
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

/**
 * @brief 计算协议 CRC8 校验值（多项式 0x07）。
 * @param data 待校验数据首地址。
 * @param len 待校验数据长度。
 * @return 计算得到的 CRC8 值。
 */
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

/**
 * @brief 按协议封装并发送一帧数据。
 * @param cmd 命令字。
 * @param data 数据区首地址，可为 NULL（len=0 时）。
 * @param len 数据区长度。
 * @return 无。
 */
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

/**
 * @brief 处理主机下发命令并回传 ACK。
 * @param cmd 接收到的命令字。
 * @param data 命令数据区首地址。
 * @param len 命令数据区长度。
 * @return 无。
 */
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

/**
 * @brief 向协议解析器喂入串口接收数据并尝试解帧。
 * @param data 接收到的数据缓冲区首地址。
 * @param len 缓冲区字节长度。
 * @return 无。
 */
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

/**
 * @brief 发送 ACK 应答帧。
 * @param for_cmd 被应答的命令字。
 * @param err 错误码（0 表示成功）。
 * @return 无。
 */
void usart_proto_send_ack(uint8_t for_cmd, uint8_t err)
{
  uint8_t a[2] = {for_cmd, err};
  send_frame(0x81u, a, 2u);
}

/**
 * @brief 打包并发送遥测数据帧。
 * @param temp_x10 温度值，放大 10 倍。
 * @param hum_x10 湿度值，放大 10 倍。
 * @param presence 人体存在状态，0/1。
 * @param servo_angle 舵机角度（0~180）。
 * @param temp_hot 温度是否高于阈值，0/1。
 * @param btn_toggle 按键翻转状态，0/1。
 * @param servo_manual 舵机是否手动模式，0/1。
 * @param thresh_temp_x10 温度阈值，放大 10 倍。
 * @param ldr_thresh_pct 光照阈值百分比（0~100）。
 * @param ldr_pct 当前光照百分比（0~100）。
 * @return 无。
 */
void usart_proto_send_telemetry(int16_t temp_x10, uint16_t hum_x10, uint8_t presence,
                                uint8_t servo_angle, uint8_t temp_hot, uint8_t btn_toggle,
                                uint8_t servo_manual, int16_t thresh_temp_x10, uint8_t ldr_thresh_pct,
                                uint8_t ldr_pct)
{
  uint8_t d[12];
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
  d[10] = ldr_pct;
  d[11] = 0u;
  send_frame(CMD_TELEMETRY, d, 12u);
}

/**
 * @brief 消费一次 RTTTL 播放请求标志。
 * @param 无。
 * @return 1 表示存在待播放请求，0 表示无请求。
 */
uint8_t usart_proto_consume_rtttl_play(void)
{
  if (s_rtttl_play_pending == 0u) {
    return 0u;
  }
  s_rtttl_play_pending = 0u;
  return 1u;
}

/**
 * @brief 按周期发送遥测数据。
 * @param temp_x10 温度值，放大 10 倍。
 * @param hum_x10 湿度值，放大 10 倍。
 * @param presence 人体存在状态，0/1。
 * @param servo_angle 舵机角度（0~180）。
 * @param temp_hot 温度是否高于阈值，0/1。
 * @param btn_toggle 按键翻转状态，0/1。
 * @param servo_manual 舵机是否手动模式，0/1。
 * @param thresh_temp_x10 温度阈值，放大 10 倍。
 * @param ldr_thresh_pct 光照阈值百分比（0~100）。
 * @param ldr_pct 当前光照百分比（0~100）。
 * @param period_ms 上报周期，单位毫秒。
 * @return 无。
 */
void usart_proto_tick_telemetry(int16_t temp_x10, uint16_t hum_x10, uint8_t presence,
                                 uint8_t servo_angle, uint8_t temp_hot, uint8_t btn_toggle,
                                 uint8_t servo_manual, int16_t thresh_temp_x10, uint8_t ldr_thresh_pct,
                                 uint8_t ldr_pct,
                                 uint32_t period_ms)
{
  uint32_t t = HAL_GetTick();
  if ((t - s_last_telem_ms) >= period_ms) {
    s_last_telem_ms = t;
    usart_proto_send_telemetry(temp_x10, hum_x10, presence, servo_angle, temp_hot, btn_toggle,
                               servo_manual, thresh_temp_x10, ldr_thresh_pct, ldr_pct);
  }
}
