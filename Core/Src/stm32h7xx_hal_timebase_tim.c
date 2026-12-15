/**
 * @file stm32h7xx_hal_timebase_tim.c
 * @brief HAL 时基改由 TIM6 提供（SysTick 已被 FreeRTOS 独占）
 *
 * 原理: HAL_InitTick 是弱函数，HAL_Init / HAL_RCC_ClockConfig 都会调用它。
 *       这里重写它，用 TIM6 产生 1ms 中断驱动 HAL_GetTick。
 *
 * 定时器时钟计算: APB1 分频系数为 2 -> 定时器时钟倍频，TIM6 时钟 = 275MHz
 *                PSC=274 -> 1MHz 计数, ARR=999 -> 1ms 周期
 */
#include "main.h"
#include "h7_framework_peri_config.h"   /* 中断优先级表（全工程唯一来源） */

TIM_HandleTypeDef htim6;

HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority)
{
  __HAL_RCC_TIM6_CLK_ENABLE();

  htim6.Instance               = TIM6;
  htim6.Init.Prescaler         = 275 - 1;       /* 275MHz / 275 = 1MHz */
  htim6.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim6.Init.Period            = 1000 - 1;      /* 1MHz / 1000 = 1kHz (1ms) */
  htim6.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    return HAL_ERROR;
  }

  (void)TickPriority;
  HAL_NVIC_SetPriority(PRODUCT_IRQN_HAL_TICK, PRODUCT_IRQ_PRIO_HAL_TICK, PRODUCT_IRQ_SUB_HAL_TICK);
  HAL_NVIC_EnableIRQ(PRODUCT_IRQN_HAL_TICK);

  if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK)
  {
    return HAL_ERROR;
  }
  return HAL_OK;
}

/* HAL 时基中断回调（TIM6 = HAL tick；TIM7 转发给 bsp tim 设备） */
extern void h7_tim7_period_elapsed(void);   /* stm32h7/h7_tim.c */

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    HAL_IncTick();
  }
  else if (htim->Instance == TIM7)
  {
    h7_tim7_period_elapsed();
  }
}

void HAL_SuspendTick(void)
{
  __HAL_TIM_DISABLE_IT(&htim6, TIM_IT_UPDATE);
}

void HAL_ResumeTick(void)
{
  __HAL_TIM_ENABLE_IT(&htim6, TIM_IT_UPDATE);
}
