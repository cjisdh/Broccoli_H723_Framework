/**
 * @file h7_gpio.c
 * @brief 通用 GPIO 平台实现：按 bsp_gpio_cfg_t 表项初始化/读写
 *
 * 引脚属性（模式/上下拉/速度/AF/默认电平）全部来自产品层
 * h7_framework_gpio_config.h 的 X 宏表；本文件展开表生成全局唯一实例，
 * 并做"属性枚举 -> HAL 常量 / 端口基址 -> 指针"的翻译，不含业务引脚名。
 */
#include "h7_board.h"
#include "bsp_gpio.h"
#include "h7_framework_gpio_config.h"   /* BOARD_GPIO_TABLE */

/* 产品引脚表实例（全局唯一，表内容在产品层头文件里改） */
const bsp_gpio_cfg_t g_board_pins[BOARD_PIN_COUNT] = {
#define X(id, base, pin, mode, pull, speed, lvl, act, af) \
  { base, pin, mode, pull, speed, lvl, act, af },
  BOARD_GPIO_TABLE(X)
#undef X
};

/* 端口基址 -> GPIO_TypeDef*（表项以整数基址存储，见 bsp_gpio.h） */
#define H7_PORT(base)  ((GPIO_TypeDef *)(uintptr_t)(base))

/* 按端口使能对应 AHB4 时钟（H723: GPIO 挂在 AHB4）。
 * 非 static：经 h7_board.h 导出，表初始化以外的特殊场合（如低功耗
 * 重配引脚）可直接用。 */
void h7_gpio_clk_enable(void *port)
{
  if      (port == GPIOA) __HAL_RCC_GPIOA_CLK_ENABLE();
  else if (port == GPIOB) __HAL_RCC_GPIOB_CLK_ENABLE();
  else if (port == GPIOC) __HAL_RCC_GPIOC_CLK_ENABLE();
  else if (port == GPIOD) __HAL_RCC_GPIOD_CLK_ENABLE();
  else if (port == GPIOE) __HAL_RCC_GPIOE_CLK_ENABLE();
  else if (port == GPIOF) __HAL_RCC_GPIOF_CLK_ENABLE();
  else if (port == GPIOG) __HAL_RCC_GPIOG_CLK_ENABLE();
  else if (port == GPIOH) __HAL_RCC_GPIOH_CLK_ENABLE();
  else if (port == GPIOJ) __HAL_RCC_GPIOJ_CLK_ENABLE();
  else if (port == GPIOK) __HAL_RCC_GPIOK_CLK_ENABLE();
}

static uint32_t h7_gpio_mode(uint8_t mode)
{
  switch ((bsp_gpio_mode_e)mode)
  {
  case BSP_GPIO_OUT_PP: return GPIO_MODE_OUTPUT_PP;
  case BSP_GPIO_AF_PP:  return GPIO_MODE_AF_PP;
  case BSP_GPIO_INPUT:
  default:              return GPIO_MODE_INPUT;
  }
}

static uint32_t h7_gpio_pull(uint8_t pull)
{
  switch ((bsp_gpio_pull_e)pull)
  {
  case BSP_GPIO_PULL_UP:   return GPIO_PULLUP;
  case BSP_GPIO_PULL_DOWN: return GPIO_PULLDOWN;
  case BSP_GPIO_PULL_NONE:
  default:                 return GPIO_NOPULL;
  }
}

static uint32_t h7_gpio_speed(uint8_t speed)
{
  switch ((bsp_gpio_speed_e)speed)
  {
  case BSP_GPIO_SPEED_MEDIUM:    return GPIO_SPEED_FREQ_MEDIUM;
  case BSP_GPIO_SPEED_HIGH:      return GPIO_SPEED_FREQ_HIGH;
  case BSP_GPIO_SPEED_VERY_HIGH: return GPIO_SPEED_FREQ_VERY_HIGH;
  case BSP_GPIO_SPEED_LOW:
  default:                       return GPIO_SPEED_FREQ_LOW;
  }
}

static void h7_gpio_init(const bsp_gpio_cfg_t *cfg)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  h7_gpio_clk_enable(H7_PORT(cfg->port));

  /* 输出模式先写默认电平再切模式：复位后 ODR=0，若先 Init 引脚会
   * 先驱动一小段低电平（对低有效的片选就是一次误选中）。
   * 与 CubeMX 生成的 MX_GPIO_Init 顺序一致：先 WritePin 后 Init。 */
  if (cfg->mode == BSP_GPIO_OUT_PP)
  {
    HAL_GPIO_WritePin(H7_PORT(cfg->port), cfg->pin,
                      cfg->init_level ? GPIO_PIN_SET : GPIO_PIN_RESET);
  }

  GPIO_InitStruct.Pin       = cfg->pin;
  GPIO_InitStruct.Mode      = h7_gpio_mode(cfg->mode);
  GPIO_InitStruct.Pull      = h7_gpio_pull(cfg->pull);
  GPIO_InitStruct.Speed     = h7_gpio_speed(cfg->speed);
  GPIO_InitStruct.Alternate = cfg->alternate;
  HAL_GPIO_Init(H7_PORT(cfg->port), &GPIO_InitStruct);
}

static void h7_gpio_write(const bsp_gpio_cfg_t *cfg, uint8_t level)
{
  HAL_GPIO_WritePin(H7_PORT(cfg->port), cfg->pin,
                    level ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint8_t h7_gpio_read(const bsp_gpio_cfg_t *cfg)
{
  return (uint8_t)(HAL_GPIO_ReadPin(H7_PORT(cfg->port), cfg->pin) == GPIO_PIN_SET);
}

static void h7_gpio_toggle(const bsp_gpio_cfg_t *cfg)
{
  HAL_GPIO_TogglePin(H7_PORT(cfg->port), cfg->pin);
}

const bsp_gpio_ops_t h7_gpio_ops = {
  .init   = h7_gpio_init,
  .write  = h7_gpio_write,
  .read   = h7_gpio_read,
  .toggle = h7_gpio_toggle,
};

/* 表驱动批量初始化：驱动只写一次循环，新增引脚只改产品表 */
void h7_gpio_init_table(const bsp_gpio_cfg_t *table, uint32_t count)
{
  for (uint32_t i = 0; i < count; i++)
  {
    h7_gpio_init(&table[i]);
  }
}
