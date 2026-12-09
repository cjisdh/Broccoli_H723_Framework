/**
 * @file bsp_tim.c
 * @brief 基础定时器设备（TIM7）：init 配硬件，open 启动，close 停止
 *
 * 槽位语义：
 *   init()    硬件初始化（开机自动执行，不启动）
 *   open()    按默认频率启动周期中断（使能）
 *   close()   停止计数（失能）
 *   read()    返回已流逝的周期数（运行状态查询，buf/pos 忽略）
 *   control() 设备特有配置：SET_HZ / SET_CALLBACK
 */
#include "bsp_tim.h"
#include "h7_board.h"
#include "bsp_init.h"

#define BSP_TIM_DEFAULT_HZ   1000   /* open 时的默认频率 */

static const bsp_tim_ops_t *tim_ops(const bsp_device_t *dev)
{
  return (const bsp_tim_ops_t *)dev->platform;
}

static int32_t tim_init(const bsp_device_t *dev)
{
  tim_ops(dev)->init();
  return 0;
}

static int32_t tim_open(const bsp_device_t *dev)
{
  tim_ops(dev)->start(BSP_TIM_DEFAULT_HZ);
  return 0;
}

static int32_t tim_close(const bsp_device_t *dev)
{
  tim_ops(dev)->stop();
  return 0;
}

static int32_t tim_read(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size)
{
  (void)pos; (void)buf; (void)size;
  return (int32_t)tim_ops(dev)->ticks();   /* 已流逝的周期数 */
}

static int32_t tim_control(const bsp_device_t *dev, uint32_t cmd, void *arg)
{
  const bsp_tim_ops_t *ops = tim_ops(dev);

  switch ((tim_ctrl_e)cmd)
  {
  case TIM_CTRL_SET_HZ:
    if (arg == NULL) return -1;
    ops->set_hz(*(const uint32_t *)arg);
    return 0;
  case TIM_CTRL_SET_CALLBACK:
    if (arg == NULL) return -1;
    ops->set_callback((tim_cb_t)arg);
    return 0;
  default:
    return -1;
  }
}

BSP_DEVICE_REGISTER(s_tim_device) = {
  .name     = "tim",
  .platform = &h7_tim_ops,
  .init     = tim_init,
  .open     = tim_open,
  .close    = tim_close,
  .read     = tim_read,
  .write    = NULL,
  .control  = tim_control,
};

/* ---- 自动初始化（level 2 DEVICE）：只配硬件，启动由应用 open ---- */
static int tim_auto_init(void)
{
  return (int)bsp_device_init("tim");
}
BSP_DEVICE_INIT(tim_auto_init);
