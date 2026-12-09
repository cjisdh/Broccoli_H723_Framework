/**
 * @file h7_key.c
 * @brief 用户按键 K1（PC13，按下为低电平），软件消抖
 */
#include "h7_board.h"

#define KEY_GPIO_PORT   GPIOC
#define KEY_GPIO_PIN    GPIO_PIN_13

#define KEY_DEBOUNCE_MS   20
#define KEY_LONG_IDLE     0
#define KEY_WAIT_RELEASE  1

static void h7_key_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOC_CLK_ENABLE();

  GPIO_InitStruct.Pin  = KEY_GPIO_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(KEY_GPIO_PORT, &GPIO_InitStruct);
}

/**
 * @brief 非阻塞按键扫描，建议在主循环中以 <=10ms 周期调用
 * @retval 1 = 检测到一次有效按下（边沿触发，松开后再按才重新触发）
 */
static uint8_t h7_key_scan(void)
{
  static uint8_t  state = KEY_LONG_IDLE;
  static uint32_t press_tick = 0;

  GPIO_PinState level = HAL_GPIO_ReadPin(KEY_GPIO_PORT, KEY_GPIO_PIN);

  if (state == KEY_LONG_IDLE)
  {
    if (level == GPIO_PIN_RESET)   /* 按下 */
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
    if (level == GPIO_PIN_SET)
    {
      state = KEY_LONG_IDLE;
    }
  }
  return 0;
}

const bsp_key_ops_t h7_key_ops = {
  .init = h7_key_init,
  .scan = h7_key_scan,
};
