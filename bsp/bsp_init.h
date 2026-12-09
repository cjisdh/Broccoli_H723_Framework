#ifndef __BSP_INIT_H
#define __BSP_INIT_H

/**
 * 自动初始化框架（链接期注册 + 等级排序）
 *
 * 与 RT-Thread 的 INIT_BOARD/DEVICE/COMPONENT/APP_EXPORT、
 * Linux 的 initcall 等级同款机制：
 *   初始化函数用宏放进以等级数字命名的链接段（.bsp_initcall_b1~b4），
 *   armlink 对段按名字字典序排布（b1 < b2 < b3 < b4），bsp_init() 按序
 *   遍历执行。因此初始化顺序只由"等级数字"决定，与链接/编译顺序无关。
 *
 * 宏原理（两段式展开）：
 *   BSP_INIT_EXPORT(fn, 2)
 *     → __BSP_INIT_EXPORT(fn, 2)                 （外层先把参数宏展开成数字）
 *     → section(".bsp_initcall_b" "2")           （#level 字符串化后拼接段名）
 *     → 变量名 _bsp_initcall_fn_2                （## 拼接保证符号唯一）
 *   即 RT-Thread INIT_EXPORT(fn, level) 的同款写法。
 */

typedef int (*bsp_initcall_fn)(void);

/* 等级常量：数字即执行顺序，小的先跑 */
#define BSP_INIT_LEVEL_BOARD     1   /* 板级基础（osal、CmBacktrace） */
#define BSP_INIT_LEVEL_DEVICE    2   /* 外设硬件 init（不使能） */
#define BSP_INIT_LEVEL_SERVICE   3   /* 中间件/服务（依赖设备就绪） */
#define BSP_INIT_LEVEL_APP       4   /* 应用任务创建（依赖服务就绪） */

#define __BSP_INIT_EXPORT(fn, level) \
  __attribute__((used, section(".bsp_initcall_b" #level))) \
  static const bsp_initcall_fn _bsp_initcall_##fn##_##level = fn

/** 通用形式：BSP_INIT_EXPORT(my_init_fn, 等级数字或等级常量) */
#define BSP_INIT_EXPORT(fn, level)   __BSP_INIT_EXPORT(fn, level)

/* 语义化封装（推荐用这组，等级数字已内置） */
#define BSP_BOARD_INIT(fn)     BSP_INIT_EXPORT(fn, BSP_INIT_LEVEL_BOARD)
#define BSP_DEVICE_INIT(fn)    BSP_INIT_EXPORT(fn, BSP_INIT_LEVEL_DEVICE)
#define BSP_SERVICE_INIT(fn)   BSP_INIT_EXPORT(fn, BSP_INIT_LEVEL_SERVICE)
#define BSP_APP_INIT(fn)       BSP_INIT_EXPORT(fn, BSP_INIT_LEVEL_APP)

/* 头尾哨兵（在 bsp_init.c 定义）：迭代器宏的边界。
 * 全局符号（非 static），与 RT-Thread 暴露边界符号的做法一致。 */
extern const bsp_initcall_fn _bsp_initcall_first;
extern const bsp_initcall_fn _bsp_initcall_last;

/**
 * 迭代器宏：把"哨兵边界 + 指针运算"藏进宏里，调用处只写业务。
 * 用法：
 *   const bsp_initcall_fn *fn;
 *   BSP_INIT_FOREACH(fn)
 *   {
 *     if (*fn != NULL) (*fn)();
 *   }
 */
#define BSP_INIT_FOREACH(fn) \
  for (fn = &_bsp_initcall_first + 1; fn < &_bsp_initcall_last; fn++)

/** 按等级顺序（1->4）执行所有链接期注册的初始化函数 */
void bsp_init(void);

#endif /* __BSP_INIT_H */
