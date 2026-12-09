/**
 * @file bsp_uart.c
 * @brief 串口设备：init 只配硬件，open/close 使能/失能接收
 *
 * 槽位语义（流设备，pos 忽略）：
 *   init()   硬件初始化（句柄/GPIO/DMA/环形缓冲），开机自动执行
 *   open()   使能接收（DMA + 空闲中断）
 *   close()  停止接收
 *   read()   从环形缓冲读数据，返回实际字节数
 *   write()  阻塞发送
 */
#include "bsp_uart.h"
#include "h7_board.h"
#include "bsp_init.h"

static const bsp_uart_ops_t *uart_ops(const bsp_device_t *dev)
{
  return (const bsp_uart_ops_t *)dev->platform;
}

static int32_t uart_init(const bsp_device_t *dev)
{
  uart_ops(dev)->init();
  return 0;
}

static int32_t uart_open(const bsp_device_t *dev)
{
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
  (void)pos;
  return uart_ops(dev)->read((uint8_t *)buf, size);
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
  .init     = uart_init,
  .open     = uart_open,
  .close    = uart_close,
  .read     = uart_read,
  .write    = uart_write,
  .control  = NULL,
};

/* ---- 自动初始化（level 2 DEVICE）：只配硬件，使能接收由应用 open ---- */
static int uart_auto_init(void)
{
  return (int)bsp_device_init("uart");
}
BSP_DEVICE_INIT(uart_auto_init);
