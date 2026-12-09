/*
 * CmBacktrace 配置文件 —— MiniH723_Framework
 * 平台: FreeRTOS + Cortex-M7, 输出走 printf（已重定向到 USART1）
 */
#ifndef _CMB_CFG_H_
#define _CMB_CFG_H_

#include <stdio.h>

/* 打印接口 */
#define cmb_println(...)               printf(__VA_ARGS__); printf("\r\n")

/* OS 平台 */
#define CMB_USING_OS_PLATFORM
#define CMB_OS_PLATFORM_TYPE           CMB_OS_PLATFORM_FREERTOS

/* CPU 平台 */
#define CMB_CPU_PLATFORM_TYPE          CMB_CPU_ARM_CORTEX_M7

/* 导出异常时栈内容（配合 addr2line 分析） */
#define CMB_USING_DUMP_STACK_INFO

/* 打印语言：英文（避免串口助手编码问题） */
#define CMB_PRINT_LANGUAGE             CMB_PRINT_LANGUAGE_ENGLISH

#endif /* _CMB_CFG_H_ */
