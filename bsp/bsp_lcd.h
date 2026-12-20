#ifndef __BSP_LCD_H
#define __BSP_LCD_H

#include "bsp_device.h"

/**
 * LCD 设备语义（帧缓冲写入模型）：
 *   open()                 点亮背光，使能显示
 *   close()                关闭显示，熄灭背光
 *   write(pos, buf, size)  向当前窗口连续写像素数据（RGB565 大端，pos 忽略）
 *                          调用前须先通过 LCD_CTRL_SET_WINDOW 设定窗口
 *   control(cmd, arg)      见 lcd_ctrl_e
 *
 * 像素格式：RGB565（按 uint16_t 数值直接传，字节序转换由平台层负责）。
 * 旋转方向：0 竖屏 320×480，1 横屏 480×320，2/3 对应 180°/270°。
 */

/* ---- 控制命令枚举 ---- */
typedef enum {
  LCD_CTRL_SET_WINDOW = 0, /* arg = const lcd_window_t *，设定后续 write 的像素窗口 */
  LCD_CTRL_FILL_RECT  = 1, /* arg = const lcd_fill_t *，硬件填充矩形（无需 write） */
  LCD_CTRL_BACKLIGHT  = 2, /* arg = const uint8_t *，0=关，1=开 */
  LCD_CTRL_ROTATION   = 3, /* arg = const uint8_t *，0~3 旋转方向 */
  LCD_CTRL_GET_SIZE   = 4, /* arg = lcd_size_t *，读取当前分辨率（随旋转变化） */
} lcd_ctrl_e;

/** 坐标窗口（包含 x1/y1，即 [x0,x1]×[y0,y1] 闭区间） */
typedef struct {
  uint16_t x0, y0;
  uint16_t x1, y1;
} lcd_window_t;

/** 填充矩形（color 为 RGB565 大端值） */
typedef struct {
  uint16_t x0, y0;
  uint16_t x1, y1;
  uint16_t color;
} lcd_fill_t;

/** 当前分辨率（旋转后宽×高） */
typedef struct {
  uint16_t width;
  uint16_t height;
} lcd_size_t;

/* ---- 平台 ops 契约（只依赖 <stdint.h>，不含 HAL 类型） ----
 * 硬件初始化（SPI2 + GPIO + ST7796 上电时序）由平台层自己注册进 initcall 表，
 * 不经过本接口；这里只有运行时操作。 */
typedef struct {
  /** 设置地址窗口并发出写像素命令（CASET + RASET + RAMWR），后续可连续 write 像素 */
  void (*set_window)(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
  /** 向已设好的窗口连续写 count 个 RGB565 像素（本机字节序，平台层转大端） */
  void (*write_pixels)(const uint16_t *pixels, uint32_t count);
  /** 以单色填充矩形（平台层内部循环，无需 BSP 层额外缓冲） */
  void (*fill_rect)(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
  /** 背光控制：0=关，1=开 */
  void (*set_backlight)(uint8_t on);
  /** 旋转：0~3，改变 MADCTL 寄存器并刷新内部宽高 */
  void (*set_rotation)(uint8_t rot);
  /** 读取当前分辨率（旋转后），out 参数 */
  void (*get_size)(uint16_t *w, uint16_t *h);
} bsp_lcd_ops_t;

/* 平台实例：stm32h7/h7_lcd.c 提供 */
extern const bsp_lcd_ops_t h7_lcd_ops;

#endif /* __BSP_LCD_H */
