/**
 * @file h7_lcd.c
 * @brief SPI LCD 平台层：SPI2 + ST7796 (3.5" 320×480 IPS)
 *
 * 硬件连接（默认，可在 h7_framework_gpio_config.h 修改）：
 *   SPI2_SCK  → PB13 (AF5)
 *   SPI2_MOSI → PB15 (AF5)   单向发送，无 MISO
 *   LCD_CS    → PC8  (GPIO OUT，低有效)
 *   LCD_DC    → PC9  (GPIO OUT，0=命令，1=数据；模组丝印为 RS，同一信号)
 *   LCD_RST   → PC10 (GPIO OUT，低有效)
 *   LCD_BLK   → PC11 (GPIO OUT，高有效；open 点亮，close 熄灭)
 *
 * SPI 时钟：H723 内核 275 MHz / PRODUCT_LCD_SPI_PRESCALER（默认 /16 ≈ 17 MHz）。
 * ST7796 最大 SPI 速率 50 MHz，可将分频降至 /8（≈34 MHz）。
 *
 * 本文件负责：
 *   1. SPI2 外设 + GPIO 初始化（BSP_DEVICE_INIT，level 2）
 *   2. ST7796 上电复位 + 寄存器初始化序列
 *   3. 运行时操作（set_window / write_pixels / fill_rect / 旋转 / 背光）
 *   4. 导出 h7_lcd_ops 给 bsp_lcd.c 使用
 */
#include "h7_board.h"
#include "bsp_lcd.h"
#include "bsp_init.h"
#include "bsp_device.h"   /* BSP_RECORD_ERROR：初始化失败时串口可见 */
#include "h7_framework_peri_config.h"
#include "h7_framework_gpio_config.h"

#if PRODUCT_PERI_LCD_EN

/* ---- SPI2 句柄（h7_board.h extern 声明，bsp 层不直接用） ---- */
SPI_HandleTypeDef hspi2;

/* ---- 控制引脚操作（取 active_level 保证极性与产品表一致） ---- */
#define LCD_CS_LOW()   h7_gpio_ops.write(BOARD_LCD_CS_PIN,  BOARD_LCD_CS_PIN->active_level)
#define LCD_CS_HIGH()  h7_gpio_ops.write(BOARD_LCD_CS_PIN,  !BOARD_LCD_CS_PIN->active_level)
#define LCD_DC_CMD()   h7_gpio_ops.write(BOARD_LCD_DC_PIN,  !BOARD_LCD_DC_PIN->active_level)  /* DC=0：命令 */
#define LCD_DC_DATA()  h7_gpio_ops.write(BOARD_LCD_DC_PIN,   BOARD_LCD_DC_PIN->active_level)  /* DC=1：数据 */
#define LCD_RST_LOW()  h7_gpio_ops.write(BOARD_LCD_RST_PIN,  BOARD_LCD_RST_PIN->active_level)
#define LCD_RST_HIGH() h7_gpio_ops.write(BOARD_LCD_RST_PIN, !BOARD_LCD_RST_PIN->active_level)
#define LCD_BLK_ON()   h7_gpio_ops.write(BOARD_LCD_BLK_PIN,  BOARD_LCD_BLK_PIN->active_level)
#define LCD_BLK_OFF()  h7_gpio_ops.write(BOARD_LCD_BLK_PIN, !BOARD_LCD_BLK_PIN->active_level)

/* ---- 当前分辨率（随旋转变化） ---- */
#define LCD_WIDTH_NATIVE   320U
#define LCD_HEIGHT_NATIVE  480U

static uint16_t s_lcd_width  = LCD_WIDTH_NATIVE;
static uint16_t s_lcd_height = LCD_HEIGHT_NATIVE;

/* ---- 底层 SPI 发送 ---- */

static void spi2_write_byte(uint8_t b)
{
  HAL_SPI_Transmit(&hspi2, &b, 1, 10);
}

static void spi2_write_buf(const uint8_t *buf, uint32_t len)
{
  HAL_SPI_Transmit(&hspi2, (uint8_t *)buf, (uint16_t)len, len / 10 + 10);
}

/* ---- 轻量延时（DWT 周期计数器，不依赖 HAL tick） ---- */
/* 使用 Cortex-M7 的 DWT->CYCCNT 寄存器，精度为单个 CPU 周期（550MHz）。
 * 首次调用时若 DWT 未使能则自动使能。                              */
static void lcd_delay_ms(uint32_t ms)
{
  /* 使能 DWT 计数器（CoreDebug 和 DWT 寄存器在 Cortex-M7 上始终可访问） */
  if (!(CoreDebug->DEMCR & CoreDebug_DEMCR_TRCENA_Msk))
  {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
  }
  uint32_t cycles = ms * (SystemCoreClock / 1000UL);   /* 550000 周期/ms */
  uint32_t start  = DWT->CYCCNT;
  while ((DWT->CYCCNT - start) < cycles) {}
}

/* ---- ST7796 寄存器访问 ---- */

static void h7_lcd_write_cmd(uint8_t cmd)
{
  LCD_DC_CMD();
  LCD_CS_LOW();
  spi2_write_byte(cmd);
  LCD_CS_HIGH();
}

static void h7_lcd_write_data(uint8_t data)
{
  LCD_DC_DATA();
  LCD_CS_LOW();
  spi2_write_byte(data);
  LCD_CS_HIGH();
}

/* ---- MADCTL 值（依旋转方向，BGR 位始终置 1 匹配 IPS 模组） ---- */
static uint8_t madctl_for_rotation(uint8_t rot)
{
  /* ST7796 MADCTL：
   *   bit7 MY，bit6 MX，bit5 MV，bit4 ML，bit3 BGR，bit2 MH
   * 表格按顺时针旋转 0/90/180/270 给出 MX/MY/MV 组合，BGR 固定。 */
  switch (rot & 0x03)
  {
  case 0:  return 0x48;   /* 竖屏 320×480，BGR=1 */
  case 1:  return 0x28;   /* 横屏 480×320，MV=1  */
  case 2:  return 0x88;   /* 竖屏 180°           */
  case 3:  return 0xE8;   /* 横屏 270°           */
  default: return 0x48;
  }
}

/* ---- ST7796 初始化序列（3.5" IPS 320×480 典型配置） ---- */
static void st7796_init_seq(void)
{
  /* 硬件复位 */
  LCD_RST_LOW();
  lcd_delay_ms(10);
  LCD_RST_HIGH();
  lcd_delay_ms(120);

  /* 软件复位 */
  h7_lcd_write_cmd(0x01);
  lcd_delay_ms(120);

  /* Sleep Out */
  h7_lcd_write_cmd(0x11);
  lcd_delay_ms(120);

  /* 解锁扩展命令集（Command Set Control，部分批次需要） */
  h7_lcd_write_cmd(0xF0); h7_lcd_write_data(0xC3);
  h7_lcd_write_cmd(0xF0); h7_lcd_write_data(0x96);

  /* MADCTL：方向 + BGR */
  h7_lcd_write_cmd(0x36);
  h7_lcd_write_data(madctl_for_rotation(PRODUCT_LCD_ROTATION));

  /* Pixel Format：16-bit RGB565 */
  h7_lcd_write_cmd(0x3A); h7_lcd_write_data(0x05);

  /* Inversion control（IPS 模组需开启） */
  h7_lcd_write_cmd(0xB4); h7_lcd_write_data(0x01);

  /* Interface Mode Control */
  h7_lcd_write_cmd(0xB7); h7_lcd_write_data(0xC6);

  /* Display Output Ctrl Adjust */
  h7_lcd_write_cmd(0xE8);
  h7_lcd_write_data(0x40); h7_lcd_write_data(0x8A);
  h7_lcd_write_data(0x00); h7_lcd_write_data(0x00);
  h7_lcd_write_data(0x29); h7_lcd_write_data(0x19);
  h7_lcd_write_data(0xA5); h7_lcd_write_data(0x33);

  /* Power Control 1 */
  h7_lcd_write_cmd(0xC0);
  h7_lcd_write_data(0x80); h7_lcd_write_data(0x64);

  /* Power Control 2 */
  h7_lcd_write_cmd(0xC1); h7_lcd_write_data(0x13);

  /* Power Control 3 */
  h7_lcd_write_cmd(0xC2); h7_lcd_write_data(0xA7);

  /* VCOM Control */
  h7_lcd_write_cmd(0xC5); h7_lcd_write_data(0x09);

  /* Positive Gamma */
  h7_lcd_write_cmd(0xE0);
  h7_lcd_write_data(0xF0); h7_lcd_write_data(0x06);
  h7_lcd_write_data(0x0B); h7_lcd_write_data(0x07);
  h7_lcd_write_data(0x06); h7_lcd_write_data(0x05);
  h7_lcd_write_data(0x2E); h7_lcd_write_data(0x33);
  h7_lcd_write_data(0x47); h7_lcd_write_data(0x3A);
  h7_lcd_write_data(0x17); h7_lcd_write_data(0x16);
  h7_lcd_write_data(0x2D); h7_lcd_write_data(0x31);

  /* Negative Gamma */
  h7_lcd_write_cmd(0xE1);
  h7_lcd_write_data(0xF0); h7_lcd_write_data(0x09);
  h7_lcd_write_data(0x0D); h7_lcd_write_data(0x09);
  h7_lcd_write_data(0x08); h7_lcd_write_data(0x23);
  h7_lcd_write_data(0x2F); h7_lcd_write_data(0x33);
  h7_lcd_write_data(0x46); h7_lcd_write_data(0x38);
  h7_lcd_write_data(0x13); h7_lcd_write_data(0x13);
  h7_lcd_write_data(0x29); h7_lcd_write_data(0x32);

  /* 重新锁定扩展命令集 */
  h7_lcd_write_cmd(0xF0); h7_lcd_write_data(0x3C);
  h7_lcd_write_cmd(0xF0); h7_lcd_write_data(0x69);

  lcd_delay_ms(10);

  /* Display Inversion On（IPS 颜色正常） */
  h7_lcd_write_cmd(0x21);

  /* Normal Display Mode On */
  h7_lcd_write_cmd(0x13);

  /* Display On */
  h7_lcd_write_cmd(0x29);
  lcd_delay_ms(20);
}

/* ---- 运行时 ops 实现 ---- */

static void h7_lcd_set_window(uint16_t x0, uint16_t y0,
                               uint16_t x1, uint16_t y1)
{
  /* Column Set */
  h7_lcd_write_cmd(0x2A);
  LCD_DC_DATA(); LCD_CS_LOW();
  uint8_t ca[4] = { (uint8_t)(x0 >> 8), (uint8_t)x0,
                    (uint8_t)(x1 >> 8), (uint8_t)x1 };
  spi2_write_buf(ca, 4);
  LCD_CS_HIGH();

  /* Row Set */
  h7_lcd_write_cmd(0x2B);
  LCD_DC_DATA(); LCD_CS_LOW();
  uint8_t ra[4] = { (uint8_t)(y0 >> 8), (uint8_t)y0,
                    (uint8_t)(y1 >> 8), (uint8_t)y1 };
  spi2_write_buf(ra, 4);
  LCD_CS_HIGH();

  /* Write to RAM */
  h7_lcd_write_cmd(0x2C);
}

static void h7_lcd_write_pixels(const uint16_t *pixels, uint32_t count)
{
  /* 上层传本机字节序 RGB565 数值；ST7796 要求大端，这里按块转换后发送 */
  static uint8_t chunk[512];   /* 256 像素/块 */

  LCD_DC_DATA(); LCD_CS_LOW();
  while (count > 0)
  {
    uint32_t n = (count > 256) ? 256 : count;
    for (uint32_t i = 0; i < n; i++)
    {
      chunk[i * 2]     = (uint8_t)(pixels[i] >> 8);
      chunk[i * 2 + 1] = (uint8_t)(pixels[i]);
    }
    spi2_write_buf(chunk, n * 2);
    count   -= n;
    pixels  += n;
  }
  LCD_CS_HIGH();
}

static void h7_lcd_fill_rect(uint16_t x0, uint16_t y0,
                              uint16_t x1, uint16_t y1, uint16_t color)
{
  uint32_t total = (uint32_t)(x1 - x0 + 1) * (y1 - y0 + 1);
  static uint8_t chunk[512];   /* 256 像素/块：[hi,lo] 重复模式 */
  uint8_t hi = (uint8_t)(color >> 8);
  uint8_t lo = (uint8_t)(color);

  /* 逐字节 HAL 调用太慢（整屏要数秒）；先填一块重复模式再整块发送 */
  for (uint32_t i = 0; i < 256; i++)
  {
    chunk[i * 2]     = hi;
    chunk[i * 2 + 1] = lo;
  }

  h7_lcd_set_window(x0, y0, x1, y1);

  LCD_DC_DATA(); LCD_CS_LOW();
  while (total >= 256)
  {
    spi2_write_buf(chunk, sizeof(chunk));
    total -= 256;
  }
  if (total > 0)
  {
    spi2_write_buf(chunk, total * 2);   /* 剩余偶数字节，块首即模式起点 */
  }
  LCD_CS_HIGH();
}

/* 背光硬接电源常亮，无软件控制；保留 ops 槽位维持 bsp 契约 */
static void h7_lcd_set_backlight(uint8_t on)
{
  if (on)
    LCD_BLK_ON();
  else
    LCD_BLK_OFF();
}

static void h7_lcd_set_rotation(uint8_t rot)
{
  h7_lcd_write_cmd(0x36);
  h7_lcd_write_data(madctl_for_rotation(rot));

  /* 旋转后宽高互换（奇数方向是横屏） */
  if (rot & 0x01)
  {
    s_lcd_width  = LCD_HEIGHT_NATIVE;
    s_lcd_height = LCD_WIDTH_NATIVE;
  }
  else
  {
    s_lcd_width  = LCD_WIDTH_NATIVE;
    s_lcd_height = LCD_HEIGHT_NATIVE;
  }
}

static void h7_lcd_get_size(uint16_t *w, uint16_t *h)
{
  *w = s_lcd_width;
  *h = s_lcd_height;
}

/* ---- 平台 ops 实例（bsp_lcd.c 通过 extern 引用） ---- */
const bsp_lcd_ops_t h7_lcd_ops = {
  .set_window   = h7_lcd_set_window,
  .write_pixels = h7_lcd_write_pixels,
  .fill_rect    = h7_lcd_fill_rect,
  .set_backlight= h7_lcd_set_backlight,
  .set_rotation = h7_lcd_set_rotation,
  .get_size     = h7_lcd_get_size,
};

/* ---- 开机自动初始化（level 2 DEVICE） ---- */
static int h7_lcd_init(void)
{
  /* SPI2 时钟 */
  __HAL_RCC_SPI2_CLK_ENABLE();

  /* SCK + MOSI 复用引脚 */
  h7_gpio_init_table(BOARD_LCD_SPI_PINS, BOARD_LCD_SPI_PIN_COUNT);

  /* 控制引脚：CS / DC(RS) / RST / BLK */
  h7_gpio_ops.init(BOARD_LCD_CS_PIN);
  h7_gpio_ops.init(BOARD_LCD_DC_PIN);
  h7_gpio_ops.init(BOARD_LCD_RST_PIN);
  h7_gpio_ops.init(BOARD_LCD_BLK_PIN);

  /* 初始状态：CS 高（释放），背光关（open 时点亮） */
  LCD_CS_HIGH();
  LCD_BLK_OFF();

  /* SPI2 配置：模式 0，8-bit，MSB，单工发送（不接 MISO，纯写屏） */
  hspi2.Instance                     = SPI2;
  hspi2.Init.Mode                    = SPI_MODE_MASTER;
  hspi2.Init.Direction               = SPI_DIRECTION_2LINES_TXONLY;
  hspi2.Init.DataSize                = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity             = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase                = SPI_PHASE_1EDGE;
  hspi2.Init.NSS                     = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler       = PRODUCT_LCD_SPI_PRESCALER;
  hspi2.Init.FirstBit                = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode                  = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation          = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.FifoThreshold           = SPI_FIFO_THRESHOLD_01DATA;
  hspi2.Init.MasterKeepIOState       = SPI_MASTER_KEEP_IO_STATE_ENABLE;
  hspi2.Init.MasterReceiverAutoSusp  = SPI_MASTER_RX_AUTOSUSP_DISABLE;
  hspi2.Init.MasterSSIdleness        = SPI_MASTER_SS_IDLENESS_00CYCLE;
  hspi2.Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
  if (HAL_SPI_Init(&hspi2) != HAL_OK)
  {
    BSP_RECORD_ERROR("lcd: SPI2 init failed");
    return -1;
  }

  /* 初始化旋转尺寸 */
  if (PRODUCT_LCD_ROTATION & 0x01)
  {
    s_lcd_width  = LCD_HEIGHT_NATIVE;
    s_lcd_height = LCD_WIDTH_NATIVE;
  }

  /* ST7796 上电初始化 */
  st7796_init_seq();

  /* 以黑色清屏（避免显示乱码） */
  h7_lcd_fill_rect(0, 0,
                   (uint16_t)(s_lcd_width  - 1),
                   (uint16_t)(s_lcd_height - 1),
                   0x0000);

  return 0;
}
BSP_DEVICE_INIT(h7_lcd_init);

#endif /* PRODUCT_PERI_LCD_EN */
