/**
 * @file h7_led.c
 * @brief 板载 LED（WeAct MiniH723: PE3，高电平点亮）
 */
#include "h7_board.h"

#define LED_GPIO_PORT   GPIOE
#define LED_GPIO_PIN    GPIO_PIN_3

static void h7_led_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOE_CLK_ENABLE();

  GPIO_InitStruct.Pin   = LED_GPIO_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED_GPIO_PORT, &GPIO_InitStruct);

  HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_RESET);
}

static void h7_led_on(void)
{
  HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_SET);
}

static void h7_led_off(void)
{
  HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_RESET);
}

static void h7_led_toggle(void)
{
  HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_GPIO_PIN);
}

const bsp_led_ops_t h7_led_ops = {
  .init   = h7_led_init,
  .on     = h7_led_on,
  .off    = h7_led_off,
  .toggle = h7_led_toggle,
};
