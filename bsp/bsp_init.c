/**
 * @file bsp_init.c
 * @brief 自动初始化框架核心 + 板级（level 1）初始化
 *
 * 注册表原理与设备框架一致：
 *   各初始化函数通过 BSP_xxx_INIT 宏放进 .bsp_initcall_b<等级> 段，
 *   头尾哨兵在 .bsp_initcall_a/.c 段，armlink 字典序排布后
 *   [&first + 1, &last) 即按等级 1->4 排序的全部初始化函数。
 */
#include "bsp_init.h"
#include "bsp_device.h"
#include "h7_framework_board_config.h"   /* 产品身份（PRODUCT_NAME/HW/FW） */
#include "osal.h"
#include "cm_backtrace.h"
#include "xlog.h"

/* 头尾哨兵（内容为 NULL，遍历时跳过）。
 * 非 static：头文件 extern 导出给 BSP_INIT_FOREACH 迭代器宏使用。 */
__attribute__((used, section(".bsp_initcall_a")))
const bsp_initcall_fn _bsp_initcall_first = NULL;

__attribute__((used, section(".bsp_initcall_c")))
const bsp_initcall_fn _bsp_initcall_last = NULL;

/**
 * 板级初始化（level 1）：OS 抽象层 + 异常追踪。
 * 是最早执行的一档，后续设备/服务/应用都依赖它。
 */
static int board_init(void)
{
  osal_init();
  /* CmBacktrace：HardFault 时自动打印寄存器与调用栈，产品身份来自 product 层 */
  cm_backtrace_init(PRODUCT_NAME, PRODUCT_HW_VERSION, PRODUCT_FW_VERSION);
  return 0;
}
BSP_BOARD_INIT(board_init);

void bsp_init(void)
{
  const bsp_initcall_fn *fn;
  uint32_t total = 0, failed = 0;

  /* 遍历"函数指针数组"：Flash 里连续排布的 4 字节函数地址，
   * (*fn)() 即通过函数指针调用。哨兵内容是 NULL，跳过。 */
  BSP_INIT_FOREACH(fn)
  {
    if (*fn != NULL)
    {
      total++;
      if ((*fn)() != 0)
      {
        failed++;
      }
    }
  }

  /* 初始化结果统一在此打印（level 1/2 期间调试串口可能还没就绪，
   * 打印放最后保证 uart 已初始化；uart 自身失败时本行丢失，属极端情况） */
  if (failed != 0)
  {
    BSP_RECORD_ERROR("bsp init: %lu of %lu initcall(s) FAILED",
                     (unsigned long)failed, (unsigned long)total);
  }
  else
  {
    BSP_RECORD_INFO("bsp init done: %lu initcalls ok", (unsigned long)total);
  }
}

/* ---- FreeRTOS 钩子（内核回调，集中放在这里） ---- */

void vApplicationMallocFailedHook(void)
{
  XLOGE("OSAL", "malloc failed! increase configTOTAL_HEAP_SIZE");
  while (1) {}
}

void vApplicationStackOverflowHook(void *xTask, char *pcTaskName)
{
  (void)xTask;
  XLOGE("OSAL", "stack overflow in task: %s", pcTaskName);
  while (1) {}
}
