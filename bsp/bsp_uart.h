#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "bsp_device.h"

/**
 * 调试串口设备语义（流设备，pos 忽略）：
 *   open()  注册接收回调到平台层并使能接收（DMA + 空闲中断）
 *   close() 停止接收
 *   read()  从接收环形缓冲读取，返回实际字节数，无数据返回 0
 *   write() 阻塞发送，返回发送的字节数
 *   printf 已重定向到此设备（平台层 h7_uart.c 实现）
 */

/* ---- 平台 ops 契约（只依赖 <stdint.h>，不含 HAL 类型） ----
 * 平台层只提供协议层能力：使能/失能接收、原始发送、RX 事件上抛。
 * 环形缓冲等"功能代码"在 bsp 设备层（bsp_uart.c）。 */

/* RX 事件回调：平台层收到原始数据时上抛（由 bsp 设备层注册） */
typedef void (*uart_rx_cb_t)(const uint8_t *data, uint32_t len);

typedef struct {
  void    (*rx_start)(void);  /* 使能接收（DMA + 空闲中断） */
  void    (*rx_stop)(void);   /* 停止接收 */
  void    (*write)(const uint8_t *buf, uint32_t len);
  void    (*set_rx_callback)(uart_rx_cb_t cb);  /* 注册 RX 事件回调 */
} bsp_uart_ops_t;

/* 平台实例：stm32h7/h7_uart.c 提供 */
extern const bsp_uart_ops_t h7_uart_ops;

#endif /* __BSP_UART_H */
