/**
 * @file bsp_key.c
 * @brief 按键设备：init 配 GPIO，扫描事件通过 read() 返回
 *
 * 槽位语义：
 *   init()  GPIO 初始化（开机自动执行）
 *   open/close  NULL（按键无需使能，随时可读）
 *   read()  非阻塞扫描，返回 1 表示检测到一次按下
 */
#include "bsp_key.h"
#include "h7_board.h"
#include "bsp_init.h"

static const bsp_key_ops_t *key_ops(const bsp_device_t *dev)
{
  return (const bsp_key_ops_t *)dev->platform;
}

static int32_t key_init(const bsp_device_t *dev)
{
  key_ops(dev)->init();
  return 0;
}

static int32_t key_read(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size)
{
  (void)pos; (void)buf; (void)size;
  return (int32_t)key_ops(dev)->scan();   /* 1 = 检测到一次按下 */
}

BSP_DEVICE_REGISTER(s_key_device) = {
  .name     = "key",
  .platform = &h7_key_ops,
  .init     = key_init,
  .open     = NULL,
  .close    = NULL,
  .read     = key_read,
  .write    = NULL,
  .control  = NULL,
};

/* ---- 自动初始化（level 2 DEVICE）：bsp_init 按等级执行 ---- */
static int key_auto_init(void)
{
  return (int)bsp_device_init("key");
}
BSP_DEVICE_INIT(key_auto_init);
