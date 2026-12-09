/**
 * @file bsp_gpio.c
 * @brief 通用 GPIO 设备：电平读写归 read/write 槽，配置类归 control
 *
 * init/open/close 均为 NULL：GPIO 是"原料型"设备，没有全局的
 * 初始化/使能阶段，每个 pin 由 gpio_pin_t 描述符携带（port+pin），
 * 通过 buf 参数传入。led/key 这类有确定用途的引脚才有自己的 init。
 */
#include "bsp_gpio.h"
#include "h7_board.h"
#include "bsp_init.h"

static const bsp_gpio_ops_t *gpio_ops(const bsp_device_t *dev)
{
  return (const bsp_gpio_ops_t *)dev->platform;
}

/* buf = gpio_pin_t*（port/pin/level），写电平 */
static int32_t gpio_write(const bsp_device_t *dev, uint32_t pos, const void *buf, uint32_t size)
{
  const gpio_pin_t *p = (const gpio_pin_t *)buf;
  (void)pos;

  if (p == NULL || size < sizeof(gpio_pin_t) || p->port == NULL)
  {
    return -1;
  }

  gpio_ops(dev)->write(p->port, p->pin, p->level);
  return (int32_t)size;
}

/* buf = gpio_pin_t*（port/pin 入参），电平读回填入 level */
static int32_t gpio_read(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size)
{
  gpio_pin_t *p = (gpio_pin_t *)buf;
  (void)pos;

  if (p == NULL || size < sizeof(gpio_pin_t) || p->port == NULL)
  {
    return -1;
  }

  p->level = gpio_ops(dev)->read(p->port, p->pin);
  return (int32_t)size;
}

static int32_t gpio_control(const bsp_device_t *dev, uint32_t cmd, void *arg)
{
  const bsp_gpio_ops_t *ops = gpio_ops(dev);
  gpio_pin_t *p = (gpio_pin_t *)arg;

  if (p == NULL || p->port == NULL)
  {
    return -1;
  }

  switch ((gpio_ctrl_e)cmd)
  {
  case GPIO_CTRL_INIT_OUTPUT:
    ops->init_output(p->port, p->pin);
    return 0;
  case GPIO_CTRL_TOGGLE:
    ops->toggle(p->port, p->pin);
    return 0;
  default:
    return -1;
  }
}

BSP_DEVICE_REGISTER(s_gpio_device) = {
  .name     = "gpio",
  .platform = &h7_gpio_ops,
  .init     = NULL,
  .open     = NULL,
  .close    = NULL,
  .read     = gpio_read,
  .write    = gpio_write,
  .control  = gpio_control,
};

/* ---- 自动初始化（level 2 DEVICE）：init 槽为 NULL，占位保持结构统一 ---- */
static int gpio_auto_init(void)
{
  return (int)bsp_device_init("gpio");
}
BSP_DEVICE_INIT(gpio_auto_init);
