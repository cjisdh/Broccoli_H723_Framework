/**
 * @file h7_iwdg.c
 * @brief 独立看门狗 IWDG1
 *        时钟: LSI ~32kHz。分频 64 -> 500Hz 计数，reload=999 -> 约 2s 超时。
 *        注意: IWDG 一旦启动无法关闭；start 里配置 DBGMCU 冻结位，
 *              调试器打断点停下时看门狗暂停计数，不会误复位。
 */
#include "h7_board.h"
#include "main.h"

static IWDG_HandleTypeDef hiwdg;

/* 启动看门狗：对应设备框架的 open（一旦启动无法关闭） */
static void h7_iwdg_start(void)
{
  /* 调试器连接时冻结看门狗（H7 宏名带后缀 1，区别于 F1/F4 的 FREEZE_IWDG） */
  __HAL_DBGMCU_FREEZE_IWDG1();

  hiwdg.Instance       = IWDG1;
  hiwdg.Init.Prescaler = IWDG_PRESCALER_64;   /* 32kHz / 64 = 500Hz */
  hiwdg.Init.Reload    = 999;                 /* 1000 / 500Hz = 2s 超时 */
  hiwdg.Init.Window    = IWDG_WINDOW_DISABLE;
  if (HAL_IWDG_Init(&hiwdg) != HAL_OK)
  {
    Error_Handler();
  }
}

static void h7_iwdg_feed(void)
{
  HAL_IWDG_Refresh(&hiwdg);
}

const bsp_iwdg_ops_t h7_iwdg_ops = {
  .start = h7_iwdg_start,
  .feed  = h7_iwdg_feed,
};
