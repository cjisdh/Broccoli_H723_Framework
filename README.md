# MiniH723_Framework

基于 **WeAct MiniSTM32H723**（STM32H723VGT6）的 HAL 分层工程模板，MDK-ARM（Keil V5）格式，手写生成，不依赖 CubeMX。

## 硬件配置（与 WeAct 官方例程一致）

| 项目 | 配置 |
|---|---|
| 主控 | STM32H723VGT6，Cortex-M7 @ 550MHz（AHB 275M / APB 137.5M） |
| 时钟 | HSE 25MHz → PLL1 (M=5, N=110, P=1)，LDO 供电，VOS0，FLASH_LATENCY_3 |
| 调试串口 | USART1，PA9(TX)/PA10(RX)，115200-8-N-1，RX 用 DMA1 Stream0 + 空闲中断 |
| SPI Flash | SPI1：PB3(SCK)/PB4(MISO)/PD7(MOSI)，CS=PD6，芯片 PY25Q64（ID 0x852017） |
| LED / 按键 | LED=PE3（若点亮逻辑相反，改 stm32h7/h7_led.c 的 SET/RESET），K1=PC13 按下为低 |
| MPU/Cache | I/D-Cache 开启；AXI SRAM 前 4KB 标为 Non-Cacheable 作 DMA 区 |

## 目录结构（分层）

```
Core/        系统级：时钟、MPU、中断、FreeRTOSConfig、HAL 时基(TIM6)
             （无 MSP 文件：外设时钟/引脚/DMA/NVIC 收在 stm32h7/ 各驱动 init）
bsp/         设备框架层：bsp_device.h/.c 是核心（统一 open/close/read/
             write/control + 链接期注册表），bsp_init.h/.c 是自动初始化框架
             （四级等级排序），bsp_led/key/uart/flash/iwdg/tim 各一个
             .c/.h，负责把平台 ops 映射到统一接口、承载功能代码（如串口
             环形缓冲）并链接期注册
stm32h7/     平台层：h7_uart/flash/tim/gpio，HAL 句柄、DMA 通道、
             SPI 时序等"和这颗芯片强相关"的协议层代码都收口在这里
             （引脚分配在产品层 h7_framework_gpio_config.h 的引脚表，驱动按表循环初始化），
             每个文件末尾导出一张 ops 表，并注册自己的硬件 initcall
osal/        OS 抽象层：当前为 FreeRTOS 后端（任务/信号量/互斥量/队列全套接口）
service/     中间件：ring_buf（环形缓冲）、msgbus（消息总线：统一编址+队列+
             路由表+路由任务）、msgbus_link_uart（UART 链路层：线上帧协议+
             ACK 重传+心跳）、xlog（日志）
tools/       PC 侧工具：msgbus_pc.py（模拟对端板，测试链路层协议）
app/         业务层：每个任务一个文件（app_led/app_comm/app_monitor），
             只允许调用 service/osal/bsp
Middlewares/ FreeRTOS V10.3.1 内核（GCC ARM_CM7/r0p1 移植层 + heap_4）+ CmBacktrace
Drivers/     STM32 HAL + CMSIS（来自 STM32Cube_FW_H7_V1.11.2）
h7_framework/ 产品层（当前产品，纯头文件）：h7_framework_board_config.h（产品身份+平台选择）、
             h7_framework_gpio_config.h（本产品全部 IO 引脚表：X 宏定义，
             表实例由平台层 h7_gpio.c 展开生成，驱动按表循环初始化）、
             h7_framework_peri_config.h（外设使能开关与参数）、
             MDK-ARM/ Keil 工程（MiniH723_Framework.uvprojx +
             分散加载文件 h723_flash.sct）。
             新增产品：整个目录复制一份，Keil include 路径指向新目录
```

## 设备框架（链接期注册，面试可讲）

模型与 RT-Thread rt_device / Linux file_operations 一致：

- **统一接口，init/open 语义分离**：每个设备映射到六个函数——
  `init`（硬件初始化：GPIO/UART/TIM 配置，上电由 initcall 自动执行）、
  `open`（使能/开始使用：串口开接收、定时器启动、看门狗开启、LED 点亮）、
  `close`（失能，open 的反操作）、`read` / `write` / `control`。
  分离的意义：硬件初始化可以自动跑，但"开始使用"的时机由应用决定
  （典型例子：看门狗必须等应用就绪后才 open，否则启动延迟会误复位）。
  read/write 带 pos 参数（块设备用作地址，流设备忽略）；control 只放
  设备特有功能（配置/查询类，如 SET_HZ、READ_ID、TOGGLE）。
- **各设备槽位分配**：

| 设备 | init | open | close | read | write | control |
|---|---|---|---|---|---|---|
| led | GPIO 配置 | 点亮 | 熄灭 | — | 写电平 | TOGGLE |
| key | GPIO 配置 | — | — | 扫描 | — | — |
| uart | 句柄/DMA/缓冲 | 使能接收 | 停止接收 | 读环形缓冲 | 阻塞发送 | — |
| flash | SPI+CS 初始化 | — | — | 按地址读 | — | READ_ID |
| iwdg | — | 启动（不可逆） | — | — | 喂狗 | — |
| tim | TIM 配置 | 启动（默认1kHz） | 停止 | 周期计数 | — | SET_HZ / SET_CALLBACK |
| rtc | 时钟源/分频 | — | — | 读日历时间 | — | SET_TIME |
| gpio | 表驱动按属性配置 | — | — | 读电平 | 写电平 | TOGGLE |

- **链接期注册**：设备结构体用 `BSP_DEVICE_REGISTER` 放进 `.bsp_device_b` 段，
  头尾哨兵在 `.bsp_device_a/.z` 段。armlink 对匹配到的段按名字**字典序**排布
  （这是用 a/b/z 命名的原因），`[&first+1, &last)` 就是注册表。
  无需中心绑定表，新增设备 = 新增一个文件，链接完成即注册。
  —— 即 Linux __initcall / RT-Thread auto-init 同款机制。
- **防链接器误删**：设备结构体只被链接段引用，armlink 的 unused section
  elimination 会把它优化掉，`__attribute__((used))` 管编译器管不了链接器，
  必须在链接 Misc 里加 `--keep xxx.o(.bsp_device_b)`（见 uvprojx LDads/Misc）。
- **调用方式**：上层只传设备名 + 枚举/缓冲区：
  `bsp_device_open("uart")`、`bsp_device_control("led", LED_CTRL_TOGGLE, NULL)`、
  `bsp_device_read("uart", 0, buf, 64)`。

**新增一个外设**：在 bsp/ 下加 bsp_xxx.c/.h（定义枚举 + 映射 + 注册），
在 stm32h7/ 加 h7_xxx.c（实现平台 ops），工程里加文件、Misc 里加两条 --keep
（设备表 + initcall），完事。上层要用就 `bsp_device_xxx("名字", ...)`。

## 自动初始化（链接期注册 + 等级排序，面试可讲）

与 RT-Thread `INIT_BOARD/DEVICE/COMPONENT/APP_EXPORT`、Linux initcall 等级同款：

- 初始化函数用 `BSP_BOARD/DEVICE/SERVICE/APP_INIT` 宏放进 `.bsp_initcall_b1~b4` 段，
  头尾哨兵 `.bsp_initcall_a/.c`。armlink 字典序排布保证 b1<b2<b3<b4<c，
  `bsp_init()` 按等级顺序执行，**初始化顺序只由等级决定，与链接顺序无关**。
- 等级约定：1 BOARD（osal+CmBacktrace，在 bsp_init.c）→ 2 DEVICE（各设备硬件
  init，不使能）→ 3 SERVICE（xlog）→ 4 APP（任务创建 + 按需 open）。
- 遍历用迭代器宏 `BSP_INIT_FOREACH(fn)`（bsp_init.h），把哨兵边界和指针运算
  藏进宏里，调用处只写业务；哨兵是非 static 全局符号，与 RT-Thread 一致。
- main.c 极简：MPU/Cache/时钟后 `bsp_init(); osal_kernel_start();`，
  不持有任何业务逻辑。
- 每个任务一个 app 文件，文件内完成"open 使能/订阅/建任务"三件事并
  `BSP_APP_INIT` 导出——新增任务 = 新增一个文件，不需要改任何已有代码。

**换板子/换芯片**：新增平台目录（如 stm32f4/）实现同名 ops 实例，
bsp/ 设备文件只改 include，上层零改动。

## RTOS 集成要点（重要，面试可讲）

- **SysTick 归 FreeRTOS 独占**：SVC/PendSV 由内核接管（FreeRTOSConfig.h 宏映射），
  SysTick 中断在 `stm32h7xx_it.c` 里转发给 `xPortSysTickHandler`。
- **HAL 的 1ms 时基改由 TIM6 提供**（`stm32h7xx_hal_timebase_tim.c` 重写 `HAL_InitTick`），
  这是 CubeMX 集成 FreeRTOS 的标准做法——否则 HAL_Delay 和内核 tick 会打架。
- **中断优先级**：0~4 高于内核管理范围（不能调 FromISR API），5~15 可以。
  全工程优先级以 X 宏表集中定义在 `h7_framework_peri_config.h`，驱动只引用
  表展开的常量（IRQn/抢占/子优先级）；本工程 UART/DMA/TIM7 为 5，TIM6 时基为 15。
- **OSAL 双后端**：`osal_freertos.c`（当前）实现全套接口；换回裸机时只需重新
  提供 osal_bare.c（tick/延时/临界区），上层代码零改动。

## GPIO 表驱动（产品层只有数据）

- `h7_framework_gpio_config.h`：X 宏引脚表（port 基址/pin/模式/上下拉/速度/
  默认电平/有效电平/AF）+ 访问宏（`BOARD_LED_PIN` 等）；产品层纯头文件，
  表实例由平台层 `h7_gpio.c` 展开生成（全局唯一，无多定义问题）。
- 驱动不再出现具体引脚名：`h7_gpio_ops.init(cfg)` 按表配置；
  UART/SPI 的复用引脚用 `h7_gpio_init_table()` 循环初始化。
- 新增引脚只改表，驱动代码不动。
- `PRODUCT_PERI_xxx_EN` 默认值均可 `-D` 覆盖；运行参数（波特率、DMA/环形缓冲
  大小、消抖窗口、默认频率等）集中在 `h7_framework_peri_config.h` 参数表。

## 关键设计

- **DMA + Cache**：`uart_rx_dma_buf` 用 `__attribute__((section(".dma_buffer")))` 放到
  AXI SRAM 起始 4KB，MPU Region2 标为 Non-Cacheable，不需要手动维护 D-Cache。
  注意 DMA1/DMA2 访问不了 DTCM，DMA buffer 别放默认数据区。
- **串口接收**：`HAL_UARTEx_ReceiveToIdle_DMA` + 空闲中断 → 中断里搬进环形缓冲，
  UART 链路层任务取出后做帧重组，收发与解析解耦。
- **msgbus 消息总线**：地址 = 板号 + 端点号（`msgbus_addr_t`），端点用 X-macro
  表登记（`MSGBUS_EP_TABLE`，枚举和日志名字同源生成）。投递方把消息打包成帧
  （`[dst][src][cmd][ctrl][len][payload][crc16]`）入队；路由器任务（level 3
  自动创建）用专属解码缓冲区解码 + CRC 校验后按目的地址分发——dst 是本板就调
  本地端点处理函数，是外板就查路由表（`msgbus_route_add`）交给出口链路层。
  异常统一上报：坏帧（长度/CRC 错）、端点未注册、跨板无路由、cmd 未被处理
  （回调返回非 0）。投递方只入队不执行，中断与业务解耦。
  每 60s（`MSGBUS_STATS_PERIOD_MS`）按端点统计上报 tx/rx/drop 字节与帧数，
  串口发 `s` 可立即查询。
- **UART 链路层**（`msgbus_link_uart.c`）：线上帧 = 同步头 `0xAA 0x55` + 总线帧，
  接收状态机支持半包续拼、粘包切分；不属于帧的裸字节（人敲的调试命令）转给
  控制台回调，调试命令和协议帧在同一串口共存。带 `NEED_ACK` 的消息走
  seq + ACK + 超时重传（300ms × 3 次，4 个在途槽位）；每 60s 发心跳帧，
  180s 收不到对端任何帧判链路 down。PC 侧用 `tools/msgbus_pc.py` 模拟对端板测试。

## 使用

1. 用 Keil 打开 `h7_framework/MDK-ARM/MiniH723_Framework.uvprojx`
2. Options → Debug 里把调试器切换为 **J-LINK**（模板默认 ST-LINK）
3. 编译下载，串口助手接 PA9/PA10（115200）即可看到日志
4. 需要 Keil 安装 **Keil.STM32H7xx_DFP** 器件包

## 上电现象

- LED（PE3）每 500ms 闪烁
- 串口打印启动日志和 Flash JEDEC ID（应为 `0x852017`）
- 串口发什么回显什么；按 K1 打印按键事件日志；发 `t` 查看 RTC 时间，
  发 `T`+14 位数字同步时间（如 `T20261215174000`）；发 `s` 立即打印总线+
  链路统计；发 `f` 故意触发异常测试 CmBacktrace
- 上电约 3 分钟后若没接对端，会打一次 `link: peer board 0x02 lost`（UART 链路
  心跳超时，属正常现象）；跑 `tools/msgbus_pc.py` 模拟对端板后显示 online
- 日志格式：`[系统 tick ms] [RTC 时间] [级别] 标签: 内容`
  （RTC 未使能/未就绪时显示 `[rtc n/a]`）

## 看门狗（IWDG）

- `stm32h7/h7_iwdg.c`：IWDG1，LSI 32kHz / 64 分频 = 500Hz，reload 999，**超时约 2 秒**。
- `__HAL_DBGMCU_FREEZE_IWDG1()`：调试器连接、内核 halted（打断点）时自动冻结看门狗，
  防止调试时反复复位。注意 H7 的宏名带后缀 `1`（有 IWDG1/IWDG2 两个）。
- **启动时机**：iwdg 设备的 init 槽为 NULL、open 槽是启动。上电时 initcall 不会
  开启它；`app_monitor_init`（level 4）在所有任务创建完成后才
  `bsp_device_open("iwdg")` 显式启动——这是 init/open 分离意义的最佳例子。
- **多任务喂狗策略**（`app/app_monitor.c`）：led_task / comm_task 每轮循环
  翻转自己的心跳标志，monitor 每 500ms 检查所有任务心跳都活着才喂狗——
  单个任务卡死（哪怕中断和调度器还正常）2 秒后整机复位，比"一个高优任务定时喂狗"可靠得多。
- 验证方法：把某个任务的循环里加 `while(1);`，观察 2 秒后串口重新打印启动日志。

## RTC（实时时钟）

- `stm32h7/h7_rtc.c`：时钟源由 `PRODUCT_RTC_USE_LSE` 选择，默认 LSI（片内 ~32kHz，
  无需外部晶振，精度约 ±2%）；板子焊了 32.768kHz 晶振就改成 1 用 LSE。
- 备用域（VBAT）有电时跨复位走时；`HAL_RTC_Init` 只重配分频不清时间，上电 init 不丢时间。
- 读时间：`bsp_device_read("rtc", 0, &t, sizeof(t))`（`bsp_rtc_time_t`，完整年份）；
  设时间：`bsp_device_control("rtc", RTC_CTRL_SET_TIME, &t)`。
- 串口同步（app_comm）：发 `T` + 14 位数字设置时间（如 `T20261215174000`），
  发 `t` 打印当前 RTC 时间。数字字符串解析是 RTC 领域的纯转换，
  收在 `bsp_rtc_parse()`（bsp_rtc.c），命令路由和日志留在 app 层。
- 星期字段不维护（HAL 侧固定占位），需要时按日期自行推算。

## CmBacktrace（异常追踪）

- 位置：`Middlewares/CmBacktrace/`，`HardFault_Handler` 由 `fault_handler/cmb_fault.S` 提供
  （已接管 `stm32h7xx_it.c` 里的默认空转实现）。
- `cmb_cfg.h` 配置：FreeRTOS 平台、Cortex-M7、英文输出、`cmb_println` 映射到 printf。
- **对 tasks.c 的补丁**（官方要求）：文件末尾新增 `vTaskStackAddr / vTaskStackSize / vTaskName`
  三个函数，并在 `FreeRTOSConfig.h` 打开 `configRECORD_STACK_HIGH_ADDRESS`，
  否则 TCB 里没有 `pxEndOfStack` 字段。
- AC6（armclang）适配：`cmb_def.h` 的 `__CLANG_ARM` 分支补了 `__ARMCC_VERSION >= 6000000` 判断。
- **测试**：串口发送字符 `f`，触发故意写入非法地址 0x60000000，串口会打印：
  异常原因（precise data access violation 等）、全部寄存器、压栈信息、函数调用栈地址。
- **调用栈还原成函数名**：用 addr2line 对照 axf 符号：
  `arm-none-eabi-addr2line -e h7_framework/MDK-ARM/Objects/MiniH723_Framework.axf -a -f <打印出的地址>`；
  或者在 Keil 里用 fromelf/disassembly 窗口按地址查。
