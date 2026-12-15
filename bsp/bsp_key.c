/**
 * @file bsp_key.c
 * @brief 按键设备：扫描事件通过 read() 返回
 *
 * 按键是 GPIO 类板级外设，平台层不需要单独驱动：功能（含软件消抖
 * 状态机）基于平台层通用 GPIO ops 实现，引脚属性在
 * h7_framework/h7_framework_gpio_config.h 的引脚表。
 *
 * 槽位语义：
 *   open/close  NULL（按键无需使能，随时可读）
 *   read()  非阻塞扫描，返回 1 表示检测到一次按下
 */
#include "bsp_key.h"
#include "bsp_gpio.h"      /* GPIO ops 契约（平台实例绑定） */
#include "h7_framework_gpio_config.h"  /* 产品 GPIO 表（含 PRODUCT_PERI_KEY_EN） */
#include "bsp_init.h"
#include "osal.h"          /* osal_tick_get：bsp 层不直接依赖 HAL_GetTick */

#if PRODUCT_PERI_KEY_EN

#define KEY_LONG_IDLE     0
#define KEY_WAIT_RELEASE  1

static const bsp_gpio_ops_t *key_gpio(const bsp_device_t *dev)
{
  return (const bsp_gpio_ops_t *)dev->platform;
}

/**
 * @brief 非阻塞按键扫描，建议以 <=10ms 周期调用
 * @retval 1 = 检测到一次有效按下（边沿触发，松开后再按才重新触发）
 */
static int32_t key_read(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size)
{
  static uint8_t  state = KEY_LONG_IDLE;
  static uint8_t  pressing = 0;      /* "正在等消抖"标志：tick 可能为 0，不能用作哨兵 */
  static uint32_t press_tick = 0;
  (void)pos; (void)buf; (void)size;

  uint8_t level = key_gpio(dev)->read(BOARD_KEY_PIN);
  uint8_t pressed = (level == BOARD_KEY_PIN->active_level);   /* 极性在引脚表配置 */

  if (state == KEY_LONG_IDLE)
  {
    if (pressed)   /* 按下 */
    {
      if (!pressing)
      {
        pressing = 1;
        press_tick = osal_tick_get();
      }
      else if ((osal_tick_get() - press_tick) >= PRODUCT_KEY_DEBOUNCE_MS)
      {
        pressing = 0;
        state = KEY_WAIT_RELEASE;
        return 1;
      }
    }
    else
    {
      pressing = 0;
    }
  }
  else /* KEY_WAIT_RELEASE */
  {
    if (!pressed)   /* 松开 */
    {
      state = KEY_LONG_IDLE;
    }
  }
  return 0;
}

BSP_DEVICE_REGISTER(s_key_device) = {
  .name     = "key",
  .platform = &h7_gpio_ops,
  .open     = NULL,
  .close    = NULL,
  .read     = key_read,
  .write    = NULL,
  .control  = NULL,
};

/* ---- 开机自动初始化（level 2 DEVICE） ----
 * 按键的初始化就是"配 GPIO"。无需 open，随时可读。
 * 平台实例统一从设备结构体的 platform 槽取，不硬引用全局符号。 */
static int key_auto_init(void)
{
  key_gpio(&s_key_device)->init(BOARD_KEY_PIN);   /* 时钟使能 + 上拉输入 */
  return 0;
}
BSP_DEVICE_INIT(key_auto_init);

#endif /* PRODUCT_PERI_KEY_EN */
