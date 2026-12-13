/**
 * @file h7_flash.c
 * @brief 板载 SPI Flash: PY25Q64（老批次 W25Q64），8MB
 *        接 SPI1 (PB3=SCK, PB4=MISO, PD7=MOSI)，片选 PD6 软件控制
 *        JEDEC ID = 0x852017
 *
 * 后续移植 SFUD + FlashDB 时，SFUD 的 spi_xfer 移植接口在这一层对接。
 */
#include "h7_board.h"
#include "bsp_init.h"
#include "h7_framework_peri_config.h"
#include "h7_framework_gpio_config.h"   /* 片选引脚只认产品层逻辑名 */

SPI_HandleTypeDef hspi1;

#define FLASH_CS_LOW()    HAL_GPIO_WritePin(FLASH_CS_PORT, FLASH_CS_PIN, GPIO_PIN_RESET)
#define FLASH_CS_HIGH()   HAL_GPIO_WritePin(FLASH_CS_PORT, FLASH_CS_PIN, GPIO_PIN_SET)

#define CMD_READ_JEDEC_ID   0x9F
#define CMD_READ_DATA       0x03

static uint32_t h7_flash_read_id(void)
{
  uint8_t cmd = CMD_READ_JEDEC_ID;
  uint8_t id[3] = {0};

  FLASH_CS_LOW();
  HAL_SPI_Transmit(&hspi1, &cmd, 1, 100);
  HAL_SPI_Receive(&hspi1, id, 3, 100);
  FLASH_CS_HIGH();

  return ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | id[2];
}

static int32_t h7_flash_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
  uint8_t header[4] = {
    CMD_READ_DATA,
    (uint8_t)(addr >> 16),
    (uint8_t)(addr >> 8),
    (uint8_t)(addr)
  };

  FLASH_CS_LOW();
  if (HAL_SPI_Transmit(&hspi1, header, sizeof(header), 100) != HAL_OK)
  {
    FLASH_CS_HIGH();
    return -1;
  }
  if (HAL_SPI_Receive(&hspi1, buf, len, 1000) != HAL_OK)
  {
    FLASH_CS_HIGH();
    return -1;
  }
  FLASH_CS_HIGH();
  return (int32_t)len;
}

const bsp_flash_ops_t h7_flash_ops = {
  .read_id = h7_flash_read_id,
  .read    = h7_flash_read,
};

/* ---- 开机自动初始化（level 2 DEVICE） ----
 * init 直接注册进 initcall 表。配置 SPI + CS 引脚，
 * Flash 常驻可用，无需 open。 */
#if PRODUCT_PERI_FLASH_EN
static int h7_flash_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_SPI1_CLK_ENABLE();
  h7_gpio_clk_enable(SPI1_SCK_PORT);
  h7_gpio_clk_enable(SPI1_MISO_PORT);
  h7_gpio_clk_enable(SPI1_MOSI_PORT);
  h7_gpio_clk_enable(FLASH_CS_PORT);

  /* SCK/MISO/MOSI 复用引脚（AF5），每个引脚单独配置，端口可不同 */
  GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull      = GPIO_NOPULL;
  GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = SPI1_AF;

  GPIO_InitStruct.Pin = SPI1_SCK_PIN;
  HAL_GPIO_Init(SPI1_SCK_PORT, &GPIO_InitStruct);
  GPIO_InitStruct.Pin = SPI1_MISO_PIN;
  HAL_GPIO_Init(SPI1_MISO_PORT, &GPIO_InitStruct);
  GPIO_InitStruct.Pin = SPI1_MOSI_PIN;
  HAL_GPIO_Init(SPI1_MOSI_PORT, &GPIO_InitStruct);

  /* 片选，软件控制，默认拉高 */
  GPIO_InitStruct.Pin   = FLASH_CS_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(FLASH_CS_PORT, &GPIO_InitStruct);
  FLASH_CS_HIGH();

  /* SPI1: 模式0, 8bit, MSB。内核时钟 275MHz / 8 = 34.3MHz */
  hspi1.Instance                       = SPI1;
  hspi1.Init.Mode                      = SPI_MODE_MASTER;
  hspi1.Init.Direction                 = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize                  = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity               = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase                  = SPI_PHASE_1EDGE;
  hspi1.Init.NSS                       = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler         = SPI_BAUDRATEPRESCALER_8;
  hspi1.Init.FirstBit                  = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode                    = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation            = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.FifoThreshold             = SPI_FIFO_THRESHOLD_01DATA;
  hspi1.Init.MasterKeepIOState         = SPI_MASTER_KEEP_IO_STATE_ENABLE;
  hspi1.Init.MasterReceiverAutoSusp    = SPI_MASTER_RX_AUTOSUSP_DISABLE;
  hspi1.Init.MasterSSIdleness          = SPI_MASTER_SS_IDLENESS_00CYCLE;
  hspi1.Init.MasterInterDataIdleness   = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  return 0;
}
BSP_DEVICE_INIT(h7_flash_init);
#endif /* PRODUCT_PERI_FLASH_EN */
