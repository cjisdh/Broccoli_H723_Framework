#ifndef __BSP_DEVICE_H
#define __BSP_DEVICE_H

#include <stdint.h>

/**
 * 板级设备框架（链接期注册 + 统一 ops）
 *
 * 模型（RT-Thread rt_device / Linux file_operations 的简化版）：
 *   - 每个外设在 bsp/ 下有自己的 .c/.h，把平台层（stm32h7/）的 ops
 *     映射到 open/close/read/write/control 五个统一接口
 *   - 设备结构体用 section(".bsp_device") 放进链接段，
 *     链接完成即完成注册，无需中心绑定表
 *   - 上层只传 设备名 + 功能枚举/缓冲区，例如：
 *       bsp_device_control("led", LED_CTRL_TOGGLE, NULL);
 *       bsp_device_write("uart", 0, buf, len);
 *   - read/write 带 pos 参数（块设备用作地址，流设备忽略），
 *     与 RT-Thread 的 rt_device_read/write 语义一致
 */

typedef struct bsp_device bsp_device_t;

typedef int32_t (*bsp_dev_init_fn)(const bsp_device_t *dev);
typedef int32_t (*bsp_dev_open_fn)(const bsp_device_t *dev);
typedef int32_t (*bsp_dev_close_fn)(const bsp_device_t *dev);
typedef int32_t (*bsp_dev_read_fn)(const bsp_device_t *dev, uint32_t pos, void *buf, uint32_t size);
typedef int32_t (*bsp_dev_write_fn)(const bsp_device_t *dev, uint32_t pos, const void *buf, uint32_t size);
typedef int32_t (*bsp_dev_control_fn)(const bsp_device_t *dev, uint32_t cmd, void *arg);

struct bsp_device {
  const char            *name;       /* 设备名，find 的 key */
  const void            *platform;   /* 平台层私有数据（本工程为 h7_xxx_ops 指针） */
  bsp_dev_init_fn        init;       /* 硬件初始化（GPIO/UART/TIM 配置，开机自动执行） */
  bsp_dev_open_fn        open;       /* 使能/开始使用（串口开接收、定时器启动、看门狗开启） */
  bsp_dev_close_fn       close;      /* 失能/关闭（open 的反操作），可为 NULL */
  bsp_dev_read_fn        read;       /* 读，pos 语义由设备类定义；可为 NULL */
  bsp_dev_write_fn       write;      /* 写，同上；可为 NULL */
  bsp_dev_control_fn     control;    /* 设备特有功能，cmd 为该设备类的功能枚举 */
};

/**
 * 链接期注册宏：在设备 .c 里定义设备结构体时使用。
 * 结构体被放入 .bsp_device_b 段（b 是排序键：头哨兵 _a、设备 _b、尾哨兵 _z，
 * armlink 对匹配段按名字字典序排布），链接后自动进入注册表。
 * （GCC 移植时用 __start___/.bsp_device_b 符号替代哨兵，见 bsp_device.c 注释）
 */
#define BSP_DEVICE_REGISTER(dev) \
  __attribute__((used, section(".bsp_device_b"))) static const bsp_device_t dev

/* ---- 注册表 ---- */

/** 按名字查找设备，找不到返回 NULL */
const bsp_device_t *bsp_device_find(const char *name);

/* ---- 统一调用入口（上层唯一 API） ---- */

int32_t bsp_device_init(const char *name);
int32_t bsp_device_open(const char *name);
int32_t bsp_device_close(const char *name);
int32_t bsp_device_read(const char *name, uint32_t pos, void *buf, uint32_t size);
int32_t bsp_device_write(const char *name, uint32_t pos, const void *buf, uint32_t size);
int32_t bsp_device_control(const char *name, uint32_t cmd, void *arg);

#endif /* __BSP_DEVICE_H */
