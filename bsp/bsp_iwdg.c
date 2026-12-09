/**
 * @file bsp_iwdg.c
 * @brief 独立看门狗设备：open 启动（不可逆），write 喂狗
 *
 * 槽位语义：
 *   init    NULL（看门狗没有"上电配置"阶段）
 *   open()  启动看门狗（一旦启动无法关闭，须应用就绪后由 app_monitor 显式 open）
 *   write() 喂狗（写入即"报平安"，内容忽略）
 *
 * 这是 init/open 分离意义的最佳例子：硬件 init 可以在上电时自动跑，
 * 但"开始使用"（open）的时机应由应用自己决定。
 */
#include "bsp_iwdg.h"
#include "h7_board.h"
#include "bsp_init.h"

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
  .init     = NULL,
  .open     = iwdg_open,
  .close    = NULL,
  .read     = NULL,
  .write    = iwdg_write,
  .control  = NULL,
};

/* ---- 自动初始化（level 2 DEVICE） ----
 * init 槽为 NULL，此函数是空操作，只为保持各设备文件结构统一；
 * 真正的启动（open）在 app_monitor_init 显式调用。 */
static int iwdg_auto_init(void)
{
  return (int)bsp_device_init("iwdg");
}
BSP_DEVICE_INIT(iwdg_auto_init);
