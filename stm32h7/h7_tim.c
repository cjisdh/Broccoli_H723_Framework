/**
 * @file h7_tim.c
 * @brief TIM7 基础定时器：可配置频率的周期中断（TIM6 已被 HAL 时基占用）
 *
 * 时钟来源: APB1 timer clock = 137.5MHz * 2 = 275MHz
 * 分频方案: PSC=274 -> 1MHz 计数；ARR = 1MHz/hz - 1
 * 中断回调: 通过 set_callback 注册，TIM7 更新中断里调用
 */
#include "h7_board.h"
#include "bsp_init.h"
#include "h7_framework_peri_config.h"

TIM_HandleTypeDef htim7;

static tim_cb_t s_tim_cb = NULL;

static void h7_tim_set_hz(uint32_t hz)
{
  if (hz == 0 || hz > 500000U)
  {
    return;
  }

  /* 直接写寄存器改频率，UG 事件让 PSC/ARR 立即生效 */
  TIM7->PSC = 274;
  TIM7->ARR = (1000000U / hz) - 1U;
  TIM7->EGR = TIM_EGR_UG;
  TIM7->SR  = 0;   /* 清掉 UG 产生的挂起标志，防止立刻进一次中断 */
}

static void h7_tim_start(uint32_t hz)
{
  h7_tim_set_hz(hz);

  HAL_NVIC_SetPriority(PRODUCT_IRQN_TIM7, PRODUCT_IRQ_PRIO_TIM7, PRODUCT_IRQ_SUB_TIM7);
  HAL_NVIC_EnableIRQ(PRODUCT_IRQN_TIM7);

  HAL_TIM_Base_Start_IT(&htim7);
}

static void h7_tim_stop(void)
{
  HAL_TIM_Base_Stop_IT(&htim7);
  HAL_NVIC_DisableIRQ(PRODUCT_IRQN_TIM7);
}

static void h7_tim_set_callback(tim_cb_t cb)
{
  s_tim_cb = cb;
}

/* TIM7 周期事件分发（由全局 HAL_TIM_PeriodElapsedCallback 转发） */
static volatile uint32_t s_ticks = 0;

void h7_tim7_period_elapsed(void)
{
  s_ticks++;
  if (s_tim_cb != NULL)
  {
    s_tim_cb();
  }
}

static uint32_t h7_tim_ticks(void)
{
  return s_ticks;
}

const bsp_tim_ops_t h7_tim_ops = {
  .start        = h7_tim_start,
  .stop         = h7_tim_stop,
  .set_hz       = h7_tim_set_hz,
  .set_callback = h7_tim_set_callback,
  .ticks        = h7_tim_ticks,
};

/* ---- 开机自动初始化（level 2 DEVICE） ----
 * init 直接注册进 initcall 表。只配置计数器（不启动），
 * 启动/停止（open/close）由应用决定。 */
#if PRODUCT_PERI_TIM_EN
static int h7_tim_init(void)
{
  __HAL_RCC_TIM7_CLK_ENABLE();

  htim7.Instance               = TIM7;
  htim7.Init.Prescaler         = 274;
  htim7.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim7.Init.Period            = 999;          /* 默认 1kHz，启动前可用 set_hz 改 */
  htim7.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim7.Init.RepetitionCounter = 0;
  if (HAL_TIM_Base_Init(&htim7) != HAL_OK)
  {
    Error_Handler();
  }
  return 0;
}
BSP_DEVICE_INIT(h7_tim_init);
#endif /* PRODUCT_PERI_TIM_EN */
