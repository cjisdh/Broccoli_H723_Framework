/**
 * @file bsp_led.c
 * @brief LED 设备：init 只配硬件，open/close 是点亮/熄灭（使能语义）
 *
 * 槽位语义：
 *   init()          GPIO 初始化（开机由 initcall 自动执行）
 *   open()          点亮（使能）
 *   close()         熄灭（失能）
 *   write(buf)      写电平：buf[0] = 1 点亮，0 熄灭（pos 忽略）
 *   control(TOGGLE) 翻转（设备特有功能）
 */
#include "bsp_led.h"
#include "h7_board.h"   /* 平台 ops 绑定：换板子时改这个 include 即可 */
#include "bsp_init.h"

static const bsp_led_ops_t *led_ops(const bsp_device_t *dev)
{
  return (const bsp_led_ops_t *)dev->platform;
}

static int32_t led_init(const bsp_device_t *dev)
{
  led_ops(dev)->init();
  return 0;
}

static int32_t led_open(const bsp_device_t *dev)
{
  led_ops(dev)->on();
  return 0;
}

static int32_t led_close(const bsp_device_t *dev)
{
  led_ops(dev)->off();
  return 0;
}

static int32_t led_write(const bsp_device_t *dev, uint32_t pos, const void *buf, uint32_t size)
{
  const bsp_led_ops_t *ops = led_ops(dev);
  (void)pos;

  if (buf == NULL || size < 1)
  {
    return -1;
  }

  if (*(const uint8_t *)buf)
  {
    ops->on();
  }
  else
  {
    ops->off();
  }
  return (int32_t)size;
}

static int32_t led_control(const bsp_device_t *dev, uint32_t cmd, void *arg)
{
  (void)arg;

  switch ((led_ctrl_e)cmd)
  {
  case LED_CTRL_TOGGLE:
    led_ops(dev)->toggle();
    return 0;
  default:
    return -1;
  }
}

BSP_DEVICE_REGISTER(s_led_device) = {
  .name     = "led",
  .platform = &h7_led_ops,
  .init     = led_init,
  .open     = led_open,
  .close    = led_close,
  .read     = NULL,
  .write    = led_write,
  .control  = led_control,
};

/* ---- 自动初始化（level 2 DEVICE）：只做硬件 init，点亮由应用 open 决定 ---- */
static int led_auto_init(void)
{
  return (int)bsp_device_init("led");
}
BSP_DEVICE_INIT(led_auto_init);
