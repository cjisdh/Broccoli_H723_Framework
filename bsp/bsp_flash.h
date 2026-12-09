#ifndef __BSP_FLASH_H
#define __BSP_FLASH_H

#include "bsp_device.h"

/** SPI Flash 功能枚举（传给 bsp_device_control 的 cmd） */
typedef enum {
  FLASH_CTRL_READ_ID = 0,   /* arg = uint32_t *，返回 JEDEC ID */
} flash_ctrl_e;

/**
 * Flash 设备语义（块设备，pos = 字节地址）：
 *   init()  SPI + CS 引脚初始化（开机自动执行）
 *   open/close  NULL（Flash 常驻可用，无需使能）
 *   read(pos, buf, size)  从地址 pos 读取 size 字节，返回实际字节数
 *   后续移植 SFUD/FlashDB 时在此层对接写/擦除
 */

#endif /* __BSP_FLASH_H */
