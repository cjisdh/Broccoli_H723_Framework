/**
 * @file bsp_tim.c
 * @brief 基础定时器设备（TIM7）：open 启动，close 停止
 *
 * 槽位语义：
 *   open()    按默认频率启动周期中断（使能）
 *   close()   停止计数（失能）
 *   read()    返回已流逝的周期数（运行状态查询，buf/pos 忽略）
 *   control() 设备特有配置：SET_HZ / SET_CALLBACK
 */
#include "bsp_tim.h"   /* 含平台 ops 契约（实例绑定） */
#include "h7_framework_peri_config.h"

#if PRODUCT_PERI_TIM_EN

static const bsp_tim_ops_t *tim_ops(const bsp_device_t *dev)
{
  return (const bsp_tim_ops_t *)dev->platform;
}

static int32_t tim_open(const bsp_device_t *dev)
{
  tim_ops(dev)->start(PRODUCT_TIM_DEFAULT_HZ);   /* 默认频率在 h7_framework_peri_config.h 配置 */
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
  .open     = tim_open,
  .close    = tim_close,
  .read     = tim_read,
  .write    = NULL,
  .control  = tim_control,
};

#endif /* PRODUCT_PERI_TIM_EN */
