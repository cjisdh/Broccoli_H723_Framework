#ifndef __MINI_BUS_H
#define __MINI_BUS_H

#include <stdint.h>

/**
 * 迷你消息总线（发布/订阅）
 *
 * 与 DDS / uORB 同思想：发布者只管 publish，订阅者注册回调，
 * 模块间不直接互相 include，靠 topic 解耦。
 * 数据不拷贝进队列，回调在 publish 的上下文里同步执行 —— 零开销，
 * 注意中断上下文里 publish 时回调也要保持中断安全。
 *
 * 典型用法（SoC<->MCU 接收转发场景）：
 *   帧解析层解出一帧 -> bus_publish(BUS_TOPIC_UART_RX, payload, len)
 *   各业务模块订阅自己关心的 topic 处理。
 */

typedef enum
{
  BUS_TOPIC_UART_RX = 0,   /* 串口收到数据 (data=字节流) */
  BUS_TOPIC_KEY,           /* 按键按下事件 */
  BUS_TOPIC_MAX
} bus_topic_t;

typedef void (*bus_cb_t)(bus_topic_t topic, const void *data, uint16_t len);

int32_t bus_subscribe(bus_topic_t topic, bus_cb_t cb);
int32_t bus_publish(bus_topic_t topic, const void *data, uint16_t len);

#endif
