/**
 * @file h7_gpio.c
 * @brief 通用 GPIO 平台实现（按 port/pin 操作，时钟自动识别使能）
 */
#include "h7_board.h"

/* 按端口字母使能对应 AHB4 时钟（H723: GPIO 挂在 AHB4）。
 * 非 static：各平台驱动 init（h7_uart/h7_flash）配置复用引脚时也要用。 */
void h7_gpio_clk_enable(void *port)
{
  if      (port == GPIOA) __HAL_RCC_GPIOA_CLK_ENABLE();
  else if (port == GPIOB) __HAL_RCC_GPIOB_CLK_ENABLE();
  else if (port == GPIOC) __HAL_RCC_GPIOC_CLK_ENABLE();
  else if (port == GPIOD) __HAL_RCC_GPIOD_CLK_ENABLE();
  else if (port == GPIOE) __HAL_RCC_GPIOE_CLK_ENABLE();
}

static void h7_gpio_init_output(void *port, uint16_t pin)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  h7_gpio_clk_enable(port);

  GPIO_InitStruct.Pin   = pin;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init((GPIO_TypeDef *)port, &GPIO_InitStruct);
}

static void h7_gpio_init_input(void *port, uint16_t pin)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  h7_gpio_clk_enable(port);

  GPIO_InitStruct.Pin  = pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;   /* 按键类输入默认上拉 */
  HAL_GPIO_Init((GPIO_TypeDef *)port, &GPIO_InitStruct);
}

static void h7_gpio_write(void *port, uint16_t pin, uint8_t level)
{
  HAL_GPIO_WritePin((GPIO_TypeDef *)port, pin,
                    level ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint8_t h7_gpio_read(void *port, uint16_t pin)
{
  return (uint8_t)(HAL_GPIO_ReadPin((GPIO_TypeDef *)port, pin) == GPIO_PIN_SET);
}

static void h7_gpio_toggle(void *port, uint16_t pin)
{
  HAL_GPIO_TogglePin((GPIO_TypeDef *)port, pin);
}

const bsp_gpio_ops_t h7_gpio_ops = {
  .init_output = h7_gpio_init_output,
  .init_input  = h7_gpio_init_input,
  .write       = h7_gpio_write,
  .read        = h7_gpio_read,
  .toggle      = h7_gpio_toggle,
};
