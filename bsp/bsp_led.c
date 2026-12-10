/**
 * @file bsp_led.c
 * @brief LED 设备：open/close 是点亮/熄灭（使能语义）
 *
 * LED 是 GPIO 类板级外设，平台层不需要单独驱动：引脚定义在本文件，
 * 功能直接基于平台层通用 GPIO ops（h7_gpio_ops）实现。
 *
 * 槽位语义：
 *   open()          点亮（使能）
 *   close()         熄灭（失能）
 *   write(buf)      写电平：buf[0] = 1 点亮，0 熄灭（pos 忽略）
 *   control(TOGGLE) 翻转（设备特有功能）
 */
#include "bsp_led.h"
#include "h7_board.h"   /* h7_gpio_ops + GPIO 宏：换板子时改下面的引脚定义即可 */
#include "bsp_init.h"

/* 板载 LED（WeAct MiniH723: PE3，高电平点亮） */
#define LED_GPIO_PORT   GPIOE
#define LED_GPIO_PIN    GPIO_PIN_3

static const bsp_gpio_ops_t *led_gpio(const bsp_device_t *dev)
{
  return (const bsp_gpio_ops_t *)dev->platform;
}

static int32_t led_open(const bsp_device_t *dev)
{
  led_gpio(dev)->write(LED_GPIO_PORT, LED_GPIO_PIN, 1);
  return 0;
}

static int32_t led_close(const bsp_device_t *dev)
{
  led_gpio(dev)->write(LED_GPIO_PORT, LED_GPIO_PIN, 0);
  return 0;
}

static int32_t led_write(const bsp_device_t *dev, uint32_t pos, const void *buf, uint32_t size)
{
  (void)pos;

  if (buf == NULL || size < 1)
  {
    return -1;
  }

  led_gpio(dev)->write(LED_GPIO_PORT, LED_GPIO_PIN, *(const uint8_t *)buf);
  return (int32_t)size;
}

static int32_t led_control(const bsp_device_t *dev, uint32_t cmd, void *arg)
{
  (void)arg;

  switch ((led_ctrl_e)cmd)
  {
  case LED_CTRL_TOGGLE:
    led_gpio(dev)->toggle(LED_GPIO_PORT, LED_GPIO_PIN);
    return 0;
  default:
    return -1;
  }
}

BSP_DEVICE_REGISTER(s_led_device) = {
  .name     = "led",
  .platform = &h7_gpio_ops,
  .open     = led_open,
  .close    = led_close,
  .read     = NULL,
  .write    = led_write,
  .control  = led_control,
};

/* ---- 开机自动初始化（level 2 DEVICE） ----
 * LED 的初始化就是"配 GPIO"，一行一行写清楚：
 * 只配置，点亮（open）的时机由应用决定。 */
static int led_auto_init(void)
{
  h7_gpio_ops.init_output(LED_GPIO_PORT, LED_GPIO_PIN);   /* 时钟使能 + 推挽输出 */
  h7_gpio_ops.write(LED_GPIO_PORT, LED_GPIO_PIN, 0);      /* 默认熄灭 */
  return 0;
}
BSP_DEVICE_INIT(led_auto_init);
