#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "bsp_device.h"
#include "h7_framework_peri_config.h"

/* UART 设备类（流设备，pos 忽略）：
 *   open()  注册 RX 回调并使能接收
 *   close() 停止接收
 *   read()  从 RX 环形缓冲读，返回实际字节数（无数据返回 0）
 *   write() 阻塞发送，返回发送字节数
 * 同一实现注册多个实例（实例表见 bsp_uart.c），每路串口一项。 */

typedef void (*uart_rx_cb_t)(const uint8_t *data, uint32_t len);

typedef struct {
  void (*rx_start)(void);
  void (*rx_stop)(void);
  void (*write)(const uint8_t *buf, uint32_t len);
  void (*set_rx_callback)(uart_rx_cb_t cb);
} bsp_uart_ops_t;

extern const bsp_uart_ops_t h7_uart1_ops;   /* 设备 "uart1"，调试口 */
#if PRODUCT_PERI_GPS_EN
extern const bsp_uart_ops_t h7_uart3_ops;  /* 设备 "uart3" */
#endif

#endif /* __BSP_UART_H */
