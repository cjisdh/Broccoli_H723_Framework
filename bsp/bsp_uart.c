/**
 * @file bsp_uart.c
 * @brief 串口设备：open/close 使能/失能接收；接收环形缓冲等"功能代码"在本层
 *
 * 平台层（h7_uart.c）只放协议层：硬件配置、DMA/中断、原始收发，
 * 收到数据通过回调上抛；本文件持有环形缓冲，回调里写入，read() 读出。
 *
 * 槽位语义（流设备，pos 忽略）：
 *   open()   使能接收（DMA + 空闲中断）
 *   close()  停止接收
 *   read()   从环形缓冲读数据，返回实际字节数
 *   write()  阻塞发送
 */
#include "bsp_uart.h"   /* 含平台 ops 契约（实例绑定），NULL 经 bsp_device.h 提供 */
#include "h7_framework_peri_config.h"   /* PRODUCT_UART_RX_RB_SIZE */
#include "ring_buf.h"

/* 接收环形缓冲：平台层回调里写入，read() 读出。CPU 侧缓冲放普通 RAM 即可 */
static uint8_t    s_uart_rx_rb_mem[PRODUCT_UART_RX_RB_SIZE];
/* 直接静态初始化，无需 init 函数：head/tail 归零即空 */
static ring_buf_t s_uart_rx_rb = { s_uart_rx_rb_mem, PRODUCT_UART_RX_RB_SIZE, 0, 0 };

static const bsp_uart_ops_t *uart_ops(const bsp_device_t *dev)
{
  return (const bsp_uart_ops_t *)dev->platform;
}

/* 平台层 DMA 空闲中断上抛的原始数据，写入环形缓冲 */
static void uart_on_rx(const uint8_t *data, uint32_t len)
{
  ring_buf_write(&s_uart_rx_rb, data, len);
}

static int32_t uart_open(const bsp_device_t *dev)
{
  /* 把本层的接收回调注册给平台层，之后平台层每收到原始数据就上抛到这里 */
  uart_ops(dev)->set_rx_callback(uart_on_rx);
  uart_ops(dev)->rx_start();
  return 0;
}

static int32_t uart_close(const bsp_device_t *dev)
{
  uart_ops(dev)->rx_stop();
  return 0;
}

static int32_t uart_read(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size)
{
  (void)dev; (void)pos;
  return (int32_t)ring_buf_read(&s_uart_rx_rb, (uint8_t *)buf, size);
}

static int32_t uart_write(const bsp_device_t *dev, uint32_t pos, const void *buf, uint32_t size)
{
  (void)pos;
  uart_ops(dev)->write((const uint8_t *)buf, size);
  return (int32_t)size;
}

BSP_DEVICE_REGISTER(s_uart_device) = {
  .name     = "uart",
  .platform = &h7_uart_ops,
  .open     = uart_open,
  .close    = uart_close,
  .read     = uart_read,
  .write    = uart_write,
  .control  = NULL,
};

