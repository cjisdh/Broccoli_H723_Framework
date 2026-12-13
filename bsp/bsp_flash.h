#ifndef __BSP_FLASH_H
#define __BSP_FLASH_H

#include "bsp_device.h"

/** SPI Flash 功能枚举（传给 bsp_device_control 的 cmd） */
typedef enum {
  FLASH_CTRL_READ_ID = 0,   /* arg = uint32_t *，返回 JEDEC ID */
} flash_ctrl_e;

/**
 * Flash 设备语义（块设备，pos = 字节地址）：
 *   open/close  NULL（Flash 常驻可用，无需使能）
 *   read(pos, buf, size)  从地址 pos 读取 size 字节，返回实际字节数
 *   后续移植 SFUD/FlashDB 时在此层对接写/擦除
 */

/* ---- 平台 ops 契约（只依赖 <stdint.h>，不含 HAL 类型） ----
 * 硬件初始化（SPI + CS 引脚）由平台层自己注册进 initcall 表，
 * 不经过本接口；这里只有运行时操作。 */
typedef struct {
  uint32_t (*read_id)(void);
  int32_t  (*read)(uint32_t addr, uint8_t *buf, uint32_t len);
} bsp_flash_ops_t;

/* 平台实例：stm32h7/h7_flash.c 提供 */
extern const bsp_flash_ops_t h7_flash_ops;

#endif /* __BSP_FLASH_H */
