/**
 * @file bsp_iwdg.c
 * @brief 独立看门狗设备：open 启动（不可逆），write 喂狗
 *
 * 槽位语义：
 *   open()  启动看门狗（一旦启动无法关闭，须应用就绪后由 app_monitor 显式 open）
 *   write() 喂狗（写入即"报平安"，内容忽略）
 *
 * 看门狗没有"上电配置"阶段：配置和启动是同一个动作（HAL_IWDG_Init）
 * 且不可逆，所以开机不初始化，"开始使用"（open）的时机由应用决定。
 */
#include "bsp_iwdg.h"   /* 含平台 ops 契约（实例绑定） */
#include "h7_framework_peri_config.h"

#if PRODUCT_PERI_IWDG_EN

static const bsp_iwdg_ops_t *iwdg_ops(const bsp_device_t *dev)
{
  return (const bsp_iwdg_ops_t *)dev->platform;
}

static int32_t iwdg_open(const bsp_device_t *dev)
{
  iwdg_ops(dev)->start();   /* 注意：一旦启动无法关闭 */
  return 0;
}

static int32_t iwdg_write(const bsp_device_t *dev, uint32_t pos, const void *buf, uint32_t size)
{
  (void)pos; (void)buf; (void)size;
  iwdg_ops(dev)->feed();
  return 0;
}

BSP_DEVICE_REGISTER(s_iwdg_device) = {
  .name     = "iwdg",
  .platform = &h7_iwdg_ops,
  .open     = iwdg_open,
  .close    = NULL,
  .read     = NULL,
  .write    = iwdg_write,
  .control  = NULL,
};

#endif /* PRODUCT_PERI_IWDG_EN */