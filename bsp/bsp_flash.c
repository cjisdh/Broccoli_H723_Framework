/**
 * @file bsp_flash.c
 * @brief SPI Flash 设备：块设备，pos 参数为字节地址
 *
 * 槽位语义：
 *   init()   SPI + CS 引脚初始化（开机自动执行）
 *   open/close  NULL（Flash 常驻可用，无需使能）
 *   read(pos, buf, size)  从地址 pos 读取 size 字节
 *   control(READ_ID)      读 JEDEC ID
 */
#include "bsp_flash.h"
#include "h7_board.h"
#include "bsp_init.h"

static const bsp_flash_ops_t *flash_ops(const bsp_device_t *dev)
{
  return (const bsp_flash_ops_t *)dev->platform;
}

static int32_t flash_init(const bsp_device_t *dev)
{
  flash_ops(dev)->init();
  return 0;
}

static int32_t flash_read(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size)
{
  return flash_ops(dev)->read(pos, (uint8_t *)buf, size);
}

static int32_t flash_control(const bsp_device_t *dev, uint32_t cmd, void *arg)
{
  switch ((flash_ctrl_e)cmd)
  {
  case FLASH_CTRL_READ_ID:
    if (arg == NULL) return -1;
    *(uint32_t *)arg = flash_ops(dev)->read_id();
    return 0;
  default:
    return -1;
  }
}

BSP_DEVICE_REGISTER(s_flash_device) = {
  .name     = "flash",
  .platform = &h7_flash_ops,
  .init     = flash_init,
  .open     = NULL,
  .close    = NULL,
  .read     = flash_read,
  .write    = NULL,
  .control  = flash_control,
};

/* ---- 自动初始化（level 2 DEVICE）：bsp_init 按等级执行 ---- */
static int flash_auto_init(void)
{
  return (int)bsp_device_init("flash");
}
BSP_DEVICE_INIT(flash_auto_init);
