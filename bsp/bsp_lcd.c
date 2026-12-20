/**
 * @file bsp_lcd.c
 * @brief SPI LCD 设备（ST7796，320×480 IPS）
 *
 * 槽位语义：
 *   open()                 点亮背光，使能显示
 *   close()                关闭显示，熄灭背光
 *   write(pos, buf, size)  向当前窗口写 RGB565 像素流（pos 忽略，size 单位字节）
 *                          调用前须先 LCD_CTRL_SET_WINDOW 设定窗口
 *   control(SET_WINDOW)    设置地址窗口（后续 write 有效）
 *   control(FILL_RECT)     纯色填充矩形（平台层实现，不经过 write）
 *   control(BACKLIGHT)     背光开关
 *   control(ROTATION)      旋转方向 0~3
 *   control(GET_SIZE)      读取当前分辨率
 */
#include "bsp_lcd.h"
#include "h7_framework_peri_config.h"
#include "bsp_init.h"

#if PRODUCT_PERI_LCD_EN

static const bsp_lcd_ops_t *lcd_ops(const bsp_device_t *dev)
{
  return (const bsp_lcd_ops_t *)dev->platform;
}

/* ---- 槽位实现 ---- */

static int32_t lcd_open(const bsp_device_t *dev)
{
  lcd_ops(dev)->set_backlight(1);
  return 0;
}

static int32_t lcd_close(const bsp_device_t *dev)
{
  lcd_ops(dev)->set_backlight(0);
  return 0;
}

/**
 * write：向当前已设好的地址窗口连续写像素。
 * buf  = uint16_t 数组（RGB565 大端），size = 字节数（须为偶数）。
 * 调用前须先通过 LCD_CTRL_SET_WINDOW 设好窗口；
 * 写完后地址指针由 ST7796 自动推进，可多次 write 拼接整帧。
 */
static int32_t lcd_write(const bsp_device_t *dev, uint32_t pos,
                         const void *buf, uint32_t size)
{
  (void)pos;
  if (buf == NULL || size < 2) return -1;
  lcd_ops(dev)->write_pixels((const uint16_t *)buf, size / 2);
  return (int32_t)size;
}

static int32_t lcd_control(const bsp_device_t *dev, uint32_t cmd, void *arg)
{
  const bsp_lcd_ops_t *ops = lcd_ops(dev);

  switch ((lcd_ctrl_e)cmd)
  {
  case LCD_CTRL_SET_WINDOW:
  {
    if (arg == NULL) return -1;
    const lcd_window_t *w = (const lcd_window_t *)arg;
    ops->set_window(w->x0, w->y0, w->x1, w->y1);
    return 0;
  }
  case LCD_CTRL_FILL_RECT:
  {
    if (arg == NULL) return -1;
    const lcd_fill_t *f = (const lcd_fill_t *)arg;
    ops->fill_rect(f->x0, f->y0, f->x1, f->y1, f->color);
    return 0;
  }
  case LCD_CTRL_BACKLIGHT:
    if (arg == NULL) return -1;
    ops->set_backlight(*(const uint8_t *)arg);
    return 0;

  case LCD_CTRL_ROTATION:
    if (arg == NULL) return -1;
    ops->set_rotation(*(const uint8_t *)arg);
    return 0;

  case LCD_CTRL_GET_SIZE:
  {
    if (arg == NULL) return -1;
    lcd_size_t *sz = (lcd_size_t *)arg;
    ops->get_size(&sz->width, &sz->height);
    return 0;
  }
  default:
    return -1;
  }
}

/* ---- 链接期注册 ---- */

BSP_DEVICE_REGISTER(s_lcd_device) = {
  .name     = "lcd",
  .platform = &h7_lcd_ops,
  .open     = lcd_open,
  .close    = lcd_close,
  .read     = NULL,
  .write    = lcd_write,
  .control  = lcd_control,
};

#endif /* PRODUCT_PERI_LCD_EN */
