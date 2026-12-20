#ifndef __LCD_FONT_H
#define __LCD_FONT_H

#include <stdint.h>

/**
 * 轻量 LCD 文字渲染（8×8 点阵字体纵向 2 倍拉伸成 8×16）
 *
 * - 字符前进宽度 8 px，字形/行高 16 px
 * - 颜色用 RGB565 数值（本机字节序），字节序转换由平台层负责
 * - 直接操作 bsp 设备 "lcd"，无需调用方持有设备指针
 *
 * 用法：
 *   lcd_draw_str(8, 100, "FIXED", 0x07E0, 0x0000);
 *   lcd_draw_char(8, 120, 'A', 0xFFFF, 0x0000);
 *
 * 数字等格式化内容建议调用方 snprintf 成整行字符串后一次 draw_str。
 */

#define LCD_FONT_ADV_W    8    /* 字符前进宽度（px） */
#define LCD_FONT_ADV_H   16    /* 行高（px） */
#define LCD_FONT_GLYPH_H 16    /* 字形实际高度（8 行 ×2 拉伸） */

/** 在 (x, y) 绘制单个 ASCII 字符（32~126，越界按空格处理），fg/bg 均为 RGB565 */
void lcd_draw_char(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg);

/** 绘制 '\0' 结尾字符串，每字符前进 8px；越界字符由设备层窗口裁剪 */
void lcd_draw_str(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg);

#endif /* __LCD_FONT_H */
