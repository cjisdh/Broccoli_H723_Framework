/**
 * @file bsp_led.c
 * @brief LED 设备：open/close 是点亮/熄灭（使能语义）
 *
 * LED 是 GPIO 类板级外设，平台层不需要单独驱动：功能基于平台层
 * 通用 GPIO ops 实现，引脚属性在 h7_framework/h7_framework_gpio_config.h 的引脚表。
 *
 * 槽位语义：
 *   open()          点亮（使能）
 *   close()         熄灭（失能）
 *   write(buf)      写电平：buf[0] = 1 点亮，0 熄灭（pos 忽略）
 *   control(TOGGLE) 翻转（设备特有功能）
 */
#include "bsp_led.h"
#include "bsp_gpio.h"      /* GPIO ops 契约（平台实例绑定） */
#include "h7_framework_gpio_config.h"  /* 产品 GPIO 表（含 PRODUCT_PERI_LED_EN） */
#include "bsp_init.h"

#if PRODUCT_PERI_LED_EN

static const bsp_gpio_ops_t *led_gpio(const bsp_device_t *dev)
{
  return (const bsp_gpio_ops_t *)dev->platform;
}

static int32_t led_open(const bsp_device_t *dev)
{
  /* 点亮 = 写有效电平（极性在产品层引脚表 active_level 列配置） */
  led_gpio(dev)->write(BOARD_LED_PIN, BOARD_LED_PIN->active_level);
  return 0;
}

static int32_t led_close(const bsp_device_t *dev)
{
  led_gpio(dev)->write(BOARD_LED_PIN, !BOARD_LED_PIN->active_level);
  return 0;
}

static int32_t led_write(const bsp_device_t *dev, uint32_t pos, const void *buf, uint32_t size)
{
  (void)pos;

  if (buf == NULL || size < 1)
  {
    return -1;
  }

  uint8_t on = *(const uint8_t *)buf;
  led_gpio(dev)->write(BOARD_LED_PIN, on ? BOARD_LED_PIN->active_level
                                         : !BOARD_LED_PIN->active_level);
  return (int32_t)size;
}

static int32_t led_control(const bsp_device_t *dev, uint32_t cmd, void *arg)
{
  (void)arg;

  switch ((led_ctrl_e)cmd)
  {
  case LED_CTRL_TOGGLE:
    led_gpio(dev)->toggle(BOARD_LED_PIN);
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
 * 表项自带默认电平（LED 表项 init_level = 0），init 后即为熄灭，
 * 点亮（open）的时机由应用决定。
 * 平台实例统一从设备结构体的 platform 槽取，不硬引用全局符号。 */
static int led_auto_init(void)
{
  led_gpio(&s_led_device)->init(BOARD_LED_PIN);   /* 时钟使能 + 推挽输出 + 默认电平 */
  return 0;
}
BSP_DEVICE_INIT(led_auto_init);

#endif /* PRODUCT_PERI_LED_EN */
