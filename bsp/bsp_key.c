/**
 * @file bsp_key.c
 * @brief 按键设备：扫描事件通过 read() 返回
 *
 * 按键是 GPIO 类板级外设，平台层不需要单独驱动：引脚定义在本文件，
 * 功能（含软件消抖状态机）直接基于平台层通用 GPIO ops（h7_gpio_ops）实现。
 *
 * 槽位语义：
 *   open/close  NULL（按键无需使能，随时可读）
 *   read()  非阻塞扫描，返回 1 表示检测到一次按下
 */
#include "bsp_key.h"
#include "h7_board.h"   /* h7_gpio_ops + GPIO 宏：换板子时改下面的引脚定义即可 */
#include "bsp_init.h"

/* 用户按键 K1（PC13，按下为低电平） */
#define KEY_GPIO_PORT   GPIOC
#define KEY_GPIO_PIN    GPIO_PIN_13

#define KEY_DEBOUNCE_MS   20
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
  static uint32_t press_tick = 0;
  (void)pos; (void)buf; (void)size;

  uint8_t level = key_gpio(dev)->read(KEY_GPIO_PORT, KEY_GPIO_PIN);

  if (state == KEY_LONG_IDLE)
  {
    if (level == 0)   /* 按下 */
    {
      if (press_tick == 0)
      {
        press_tick = HAL_GetTick();
      }
      else if ((HAL_GetTick() - press_tick) >= KEY_DEBOUNCE_MS)
      {
        state = KEY_WAIT_RELEASE;
        press_tick = 0;
        return 1;
      }
    }
    else
    {
      press_tick = 0;
    }
  }
  else /* KEY_WAIT_RELEASE */
  {
    if (level == 1)   /* 松开 */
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
 * 按键的初始化就是"配 GPIO"。无需 open，随时可读。 */
static int key_auto_init(void)
{
  h7_gpio_ops.init_input(KEY_GPIO_PORT, KEY_GPIO_PIN);   /* 时钟使能 + 上拉输入 */
  return 0;
}
BSP_DEVICE_INIT(key_auto_init);
