/**
  ******************************************************************************
  * @file    main.c
  * @brief   MiniH723_Framework 入口
  *          板卡: WeAct MiniSTM32H723 (STM32H723VGT6)
  *          时钟: HSE 25MHz -> PLL -> SYSCLK 550MHz / AHB 275MHz / APB 137.5MHz
  *          电源: LDO 供电, VOS0
  *
  *  main 只做硬件最小化启动：MPU/Cache/时钟，然后交给两层框架：
  *    bsp_init()         按等级执行链接期注册的初始化（BOARD->DEVICE->SERVICE->APP）
  *    osal_kernel_start() 启动调度器（不返回）
  *  本文件不持有任何业务逻辑，只有 Error_Handler 和启动配置。
  ******************************************************************************
  */
#include "main.h"
#include "bsp_init.h"
#include "osal.h"

static void SystemClock_Config(void);
static void MPU_Config(void);
static void CPU_CACHE_Enable(void);

int main(void)
{
  /* MPU 必须先于 Cache 配置 */
  MPU_Config();

  /* 使能 I-Cache / D-Cache */
  CPU_CACHE_Enable();

  HAL_Init();

  __HAL_RCC_SYSCFG_CLK_ENABLE();   /* 原 HAL_MspInit 的内容，EXTI 等需要 */

  /* 550MHz */
  SystemClock_Config();

  /* 自动初始化：按等级 1->4 执行链接期注册的初始化函数 */
  bsp_init();

  /* 启动调度器，不返回 */
  osal_kernel_start();

  while (1)
  {
  }
}

/**
  * @brief  系统时钟配置: HSE 25MHz -> PLL1 -> 550MHz
  *         参数与 WeAct 官方例程一致 (PLLM=5, PLLN=110, PLLP=1)
  */
static void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /* 供电配置：本板为 LDO 供电（与官方例程一致；若是 SMPS 板子这里必须改） */
  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

  /* VOS0：550MHz 必需 */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);
  while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /* HSE 25MHz 晶体（非旁路） */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 5;                    /* 25/5 = 5MHz VCO 输入 */
  RCC_OscInitStruct.PLL.PLLN = 110;                  /* 5*110 = 550MHz VCO 输出 */
  RCC_OscInitStruct.PLL.PLLP = 1;                    /* -> SYSCLK 550MHz */
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_1; /* VCO 输入 4~8MHz */
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /* 总线分频：AHB=275MHz, APB1/2/3/4=137.5MHz */
  RCC_ClkInitStruct.ClockType = (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                                 RCC_CLOCKTYPE_D1PCLK1 | RCC_CLOCKTYPE_PCLK1 |
                                 RCC_CLOCKTYPE_PCLK2  | RCC_CLOCKTYPE_D3PCLK1);
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider  = RCC_SYSCLK_DIV1;   /* CPU 550MHz */
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  MPU 配置
  *         Region0: 4GB 背景区域（未覆盖区域按默认映射）
  *         Region1: AXI SRAM 整段 Cacheable（写回）
  *         Region2: AXI SRAM 起始 4KB 为 Non-Cacheable —— DMA 缓冲区
  *                  （分散加载把 .dma_buffer 段放在 0x24000000 起始处，
  *                    区域号大的配置优先，正好覆盖 Region1 的前 4KB）
  */
static void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  HAL_MPU_Disable();

  /* Region0: 背景区域，禁止访问（配合 MPU_PRIVILEGED_DEFAULT 使用默认映射） */
  MPU_InitStruct.Enable           = MPU_REGION_ENABLE;
  MPU_InitStruct.BaseAddress      = 0x00;
  MPU_InitStruct.Size             = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE;
  MPU_InitStruct.IsCacheable      = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsShareable      = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.Number           = MPU_REGION_NUMBER0;
  MPU_InitStruct.TypeExtField     = MPU_TEX_LEVEL0;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  /* Region1: AXI SRAM 0x24000000, 512KB（覆盖实际 320KB），Cacheable WB-WA */
  MPU_InitStruct.BaseAddress      = 0x24000000;
  MPU_InitStruct.Size             = MPU_REGION_SIZE_512KB;
  MPU_InitStruct.AccessPermission = MPU_REGION_FULL_ACCESS;
  MPU_InitStruct.IsBufferable     = MPU_ACCESS_BUFFERABLE;
  MPU_InitStruct.IsCacheable      = MPU_ACCESS_CACHEABLE;
  MPU_InitStruct.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
  MPU_InitStruct.Number           = MPU_REGION_NUMBER1;
  MPU_InitStruct.TypeExtField     = MPU_TEX_LEVEL1;
  MPU_InitStruct.SubRegionDisable = 0x00;
  MPU_InitStruct.DisableExec      = MPU_INSTRUCTION_ACCESS_ENABLE;
  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  /* Region2: 0x24000000 起始 4KB，Non-Cacheable —— DMA 专用（.dma_buffer 段） */
  MPU_InitStruct.BaseAddress      = 0x24000000;
  MPU_InitStruct.Size             = MPU_REGION_SIZE_4KB;
  MPU_InitStruct.IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE;
  MPU_InitStruct.IsCacheable      = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsShareable      = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.Number           = MPU_REGION_NUMBER2;
  MPU_InitStruct.TypeExtField     = MPU_TEX_LEVEL1;
  MPU_InitStruct.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

static void CPU_CACHE_Enable(void)
{
  SCB_EnableICache();
  SCB_EnableDCache();
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  (void)file; (void)line;
  while (1) {}
}
#endif
