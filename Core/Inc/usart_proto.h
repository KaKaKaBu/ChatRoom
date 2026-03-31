/**
 * 二进制帧协议（USART1，与环形发送 DMA+空闲接收 配合）
 *
 * 帧格式（全帧 CRC8）：
 *   [0] 0xAA 帧头1
 *   [1] 0x55 帧头2
 *   [2] 0x01 版本
 *   [3] CMD  命令字节
 *   [4] LEN  数据区长度 N（0..PROTO_MAX_DATA）
 *   [5 .. 5+N-1] DATA
 *   [5+N] CRC8 — 校验区间 [2 .. 5+N-1]（即 VER+CMD+LEN+DATA）
 *
 * CRC8：多项式 0x07，初值 0x00，无输入反射；与 Dallas/1-Wire 不同，以本实现为准。
 *
 * 主机→设备 CMD：
 *   0x01 SET_TEMP_THRESHOLD  DATA: int16 LE，温度阈值×10（如 280=28.0℃）
 *   0x02 SET_LDR_THRESHOLD    DATA: uint8 亮度阈值 0~100（低于=“暗”）
 *   0x03 SET_SERVO_ANGLE      DATA: uint8 角度 0~180（手动模式生效）
 *   0x04 SET_SERVO_MODE       DATA: uint8 0=自动(温湿度+按键) 1=手动角度
 *   0x10 RTTTL_APPEND         DATA: RTTTL 文本片段，拼接到内部缓冲
 *   0x11 RTTTL_CLEAR          DATA: 空
 *   0x12 RTTTL_PLAY           DATA: 空，主循环中阻塞播放缓冲区内 RTTTL
 *
 * 设备→主机 CMD：
 *   0x80 TELEMETRY  DATA: 见 usart_proto_telemetry_pack 布局（12 字节）
 */
#ifndef USART_PROTO_H
#define USART_PROTO_H

#include <stdint.h>

#define PROTO_SOF0       0xAAu
#define PROTO_SOF1       0x55u
#define PROTO_VER        0x01u
#define PROTO_MAX_DATA   240u

#define CMD_SET_TEMP_THRESHOLD 0x01u
#define CMD_SET_LDR_THRESHOLD  0x02u
#define CMD_SET_SERVO_ANGLE    0x03u
#define CMD_SET_SERVO_MODE     0x04u
#define CMD_RTTTL_APPEND       0x10u
#define CMD_RTTTL_CLEAR        0x11u
#define CMD_RTTTL_PLAY         0x12u

#define CMD_TELEMETRY          0x80u

uint8_t proto_crc8(const uint8_t *data, uint16_t len);

void usart_proto_feed(const uint8_t *data, uint16_t len);
void usart_proto_send_ack(uint8_t for_cmd, uint8_t err);
void usart_proto_send_telemetry(int16_t temp_x10, uint16_t hum_x10, uint8_t presence,
                                uint8_t servo_angle, uint8_t temp_hot, uint8_t btn_toggle,
                                uint8_t servo_manual, int16_t thresh_temp_x10, uint8_t ldr_thresh_pct,
                                uint8_t ldr_pct);

/** 主循环中调用：若收到 RTTTL_PLAY，则返回 1（由应用调用 Buzzer_PlayRtttl） */
uint8_t usart_proto_consume_rtttl_play(void);

/** 定时上报（内部用 HAL_GetTick，间隔 ms） */
void usart_proto_tick_telemetry(int16_t temp_x10, uint16_t hum_x10, uint8_t presence,
                                uint8_t servo_angle, uint8_t temp_hot, uint8_t btn_toggle,
                                uint8_t servo_manual, int16_t thresh_temp_x10, uint8_t ldr_thresh_pct,
                                uint8_t ldr_pct,
                                uint32_t period_ms);

extern volatile int16_t g_proto_temp_threshold_x10;
extern volatile uint8_t g_proto_ldr_threshold_pct;
extern volatile uint8_t g_proto_servo_manual;
extern volatile uint8_t g_proto_servo_manual_angle;

#endif
