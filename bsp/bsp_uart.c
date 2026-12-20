/* UART 设备类：一份实现 + 实例表。加一路串口 = 平台层提供 ops + 表里加一行。 */

#include "bsp_uart.h"
#include "ring_buf.h"

/* ---- 实例各自的 RX 环形缓冲与回调 ---- */

static uint8_t    s_uart_rb_mem[PRODUCT_UART_RX_RB_SIZE];
static ring_buf_t s_uart_rb = { s_uart_rb_mem, PRODUCT_UART_RX_RB_SIZE, 0, 0 };

static void uart_on_rx(const uint8_t *data, uint32_t len)
{
  ring_buf_write(&s_uart_rb, data, len);
}

#if PRODUCT_PERI_GPS_EN
static uint8_t    s_gps_rb_mem[PRODUCT_GPS_UART_RX_RB_SIZE];
static ring_buf_t s_gps_rb = { s_gps_rb_mem, PRODUCT_GPS_UART_RX_RB_SIZE, 0, 0 };

static void gps_on_rx(const uint8_t *data, uint32_t len)
{
  ring_buf_write(&s_gps_rb, data, len);
}
#endif

/* ---- 实例表：设备名 | 平台 ops | RX 环形缓冲 | RX 回调 ---- */

typedef struct {
  const char           *name;
  const bsp_uart_ops_t *ops;
  ring_buf_t           *rb;
  uart_rx_cb_t          rx_cb;
} uart_inst_t;

static const uart_inst_t s_inst[] = {
  { "uart1", &h7_uart1_ops, &s_uart_rb, uart_on_rx },
#if PRODUCT_PERI_GPS_EN
  { "uart3", &h7_uart3_ops, &s_gps_rb,  gps_on_rx  },
#endif
};

#define UART_INST_COUNT  (sizeof(s_inst) / sizeof(s_inst[0]))

/* 设备结构体的 platform 槽存 ops 指针，据此反查实例 */
static const uart_inst_t *inst_of(const bsp_device_t *dev)
{
  for (uint32_t i = 0; i < UART_INST_COUNT; i++)
  {
    if (s_inst[i].ops == (const bsp_uart_ops_t *)dev->platform)
    {
      return &s_inst[i];
    }
  }
  return NULL;
}

/* ---- 槽位实现（全部实例共用） ---- */

static int32_t uart_open(const bsp_device_t *dev)
{
  const uart_inst_t *in = inst_of(dev);
  if (in == NULL) return -1;
  in->ops->set_rx_callback(in->rx_cb);
  in->ops->rx_start();
  return 0;
}

static int32_t uart_close(const bsp_device_t *dev)
{
  const uart_inst_t *in = inst_of(dev);
  if (in == NULL) return -1;
  in->ops->rx_stop();
  return 0;
}

static int32_t uart_read(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size)
{
  const uart_inst_t *in = inst_of(dev);
  (void)pos;
  if (in == NULL) return -1;
  return (int32_t)ring_buf_read(in->rb, (uint8_t *)buf, size);
}

static int32_t uart_write(const bsp_device_t *dev, uint32_t pos, const void *buf, uint32_t size)
{
  const uart_inst_t *in = inst_of(dev);
  (void)pos;
  if (in == NULL) return -1;
  in->ops->write((const uint8_t *)buf, size);
  return (int32_t)size;
}

/* ---- 实例注册（链接期进注册表） ---- */

BSP_DEVICE_REGISTER(s_uart1_device) = {
  .name     = "uart1",
  .platform = &h7_uart1_ops,
  .open     = uart_open,
  .close    = uart_close,
  .read     = uart_read,
  .write    = uart_write,
  .control  = NULL,
};

#if PRODUCT_PERI_GPS_EN
BSP_DEVICE_REGISTER(s_uart3_device) = {
  .name     = "uart3",
  .platform = &h7_uart3_ops,
  .open     = uart_open,
  .close    = uart_close,
  .read     = uart_read,
  .write    = uart_write,
  .control  = NULL,
};
#endif
