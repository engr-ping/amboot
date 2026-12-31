# （auto MCU boot）

`` 是一个面向 Cortex-M / RISC-V MCU 的平台化 Bootloader 方案，提供：

- **职责分离**：PBL（常驻 Flash）持有全部 UDS 服务；SBL 只提供 Flash 驱动与 Flash 表，独立编译、独立生成 BIN，经 PBL 下载到 RAM 后被调用；擦写 Flash 时不在被擦写的分区取指（C1、C9、C10）。
- **零外设初始化的正常启动路径**：无升级需求时仅操作内核寄存器，不初始化时钟、引脚、通信或中断；唯一的外设访问是入口处关闭看门狗（复位默认使能，见 C2）。
- **多 App 分区与优先级回退**：由 App 描述符表管理 APP0/APP1/APP2，连续启动失败 3 次后切换候选（C6/C7）。
- **BootManager 共享区**：PBL 与 App 通过成对“值 + 反码”字段共享升级请求、当前 App 与尝试计数，抗撕裂写和随机 RAM（C4/C5）。
- **UDS over ISO-TP**：支持会话控制、安全访问、读写/刷写服务与例程控制，默认经典 CAN 500 kbps，可选 CAN-FD。
- **可移植分层**：平台无关核心（L3）只依赖 HAL 接口，平台差异封装在 PAL（L2）（C8）；提供主机模拟 PAL 用于无硬件测试。

---

## 职责划分（摘要）

| 组件 | 职责 | 不负责 |
|---|---|---|
| PBL（Flash 0x0） | 启动决策与 App 跳转；**全部 UDS 服务**与 ISO-TP；下载 SBL 到 RAM、校验并调用 SBL | 不含 Flash 驱动，不擦写或编程 Flash |
| SBL（RAM 0x1FFF8000） | **Flash 驱动**（段擦除、编程、回读校验、写有效标记）；**Flash 表**（BootTable） | 不实现 UDS，不处理 ISO-TP，不接管通信，不跳转 App |
| App（`amboot/app`） | 业务功能；启动确认与升级请求（`amboot_app_*`） | 不实现刷写服务，不擦写 Flash |

完整定义见 [架构设计 §0](../doc/architecture.md)；SBL 独立构建与 BIN 见 [SBL 独立编译方案](../doc/sbl-build.md)，其中 §1.3 列出了当前代码与目标的差距。

---

## 1. 目录结构

```
amboot/
├── app/src/              # 应用工程（分层见下）
│   ├── app/              # 应用层：App_Main / App_Led / App_Diag
│   ├── svc/              # 服务层：UDS / COM / CanIf 及配置
│   ├── drv/              # 驱动层：VHAL / CAN 驱动及配置
│   ├── bsp/              # 板级支持：Platform、启动文件、链接脚本、S32DS 配置
│   ├── os/               # OS 隔离：osal（FreeRTOS+OSAL）、osif
│   └── hal/              # 硬件抽象：cmsis、mcal（厂商 RTD，只读 PascalCase）
├── boot/src/             # Bootloader 工程（分层见 §2 下方目录树）
├── security/             # UDS 0x27 SecurityAccess DLL 工程
└── doc/                  # 项目统一文档
```

统一文档位于项目根目录 [doc/](../doc/README.md)。

---

## 2. S32K144 内存布局摘要

S32K144 参考配置：P-Flash 512 KB（4 KB 扇区、8 字节编程对齐），SRAM_L 32 KB @ `0x1FFF8000`，SRAM_U 32 KB @ `0x20000000`。

| 区域 | 起始地址 | 大小 | 说明 |
|---|---|---|---|
| PBL | `0x00000000` | 48 KB（`0xC000`） | 含向量表，占据 P-Flash 起始扇区；复位后首先运行 |
| APP0 | `0x0000C000` | 384 KiB（`0x60000`） | 最高优先级，末尾 8 字节为有效标记 |
| APP1 | `0x0006C000` | 36 KiB（`0x9000`） | 次优先级应用 |
| APP2 | `0x00075000` | 36 KiB（`0x9000`） | 最低优先级应用 |
| F107 | `0x0007E000` | 4 KiB | 编程指纹专用扇区 |
| 持久化扇区（可选） | `0x0007F000` | 4 KB（`0x1000`） | 掉电保存 BootManager 镜像；默认不启用 |
| BootManager 共享区 | `0x20000000`（SRAM_U 头部） | 64 B | PBL 与 App 链接脚本共同保留，`.boot_mgr` `NOLOAD` |
| SBL 执行区 | `0x1FFF8000`（SRAM_L 内） | 16 KB（`0x4000`） | 仅刷写模式使用，PBL 接收后直接写入 RAM |
| 栈顶 | `0x20008000` | — | SRAM_U 末端，栈向低地址增长 |

```text
boot/
├── src/
│   ├── app/
│   │   ├── pbl/                 # PBL：boot_main、app_table、boot_jump、sbl_loader、boot_persist
│   │   └── include/amboot/      # PBL 应用层头文件
│   ├── svc/
│   │   ├── protocol/            # PBL 协议层：ISO-TP、UDS、flash_service、boot_protocol
│   │   ├── boot_table.c         # SBL 内嵌刷写段表（SBL 专用）
│   │   ├── crc32.c              # 软件 CRC32
│   │   └── include/amboot/      # 服务层契约头文件
│   ├── drv/
│   │   └── sbl/                 # SBL：flash_engine、sbl_api、boot_persist
│   │   └── include/amboot/      # Flash 引擎 / SBL API / 持久化头文件
│   ├── bsp/
│   │   ├── pbl/                 # PBL 启动文件与链接脚本
│   │   ├── sbl/                 # SBL 链接脚本
│   │   ├── s32ds/Can_S32K144/   # S32DS 生成的 board/generate 配置
│   │   └── include/amboot/      # ambootcfg*.h 平台配置
│   ├── os/                      # osal / osif（当前无 OS，保留隔离目录）
│   └── hal/
│       ├── hal_*.h              # L1 平台无关 HAL 接口头
│       ├── pal/                 # common / sim / s32k144 平台适配层
│       └── mcal/                # 厂商 MCAL/RTD（只读，保持 PascalCase）
├── tests/                       # 主机模拟单元/集成测试
├── tools/                       # 构建/烧录/调试工具
└── CMakeLists.txt               # CMake + GCC：主机测试（CTest）与可选 ARM 交叉目标
```

App 固件有效性契约：在槽位末尾 4 字节（`slot_end - 4`）存放有效魔法 `0x55AA55AA`；`mark_app_valid` 在 `slot_end - 8` 处以 8 字节短语 `{0xFFFFFFFF, 0x55AA55AA}` 原子写入。槽位前 8 字节为 Cortex-M 向量表（初始 MSP、复位 PC），启动前会校验 MSP 对齐/落在 RAM 且 PC 落在槽位内。

---

## 3. 硬约束 C1–C8

| 编号 | 约束 | 设计落实 |
|---|---|---|
| C1 | **PBL 常驻 Flash，SBL 运行于 RAM** | Flash 擦写只由 RAM SBL 执行；PBL 不在执行 Flash 代码时擦写 Flash；SBL 固定链接到 `0x1FFF8000`（SRAM_L 16 KB） |
| C2 | **正常启动路径零外设初始化** | 无升级请求且 App 有效时不触碰 PCC/SCG/PORT/CAN/NVIC；只允许写内核寄存器（VTOR/MSP/IRQ 屏蔽）及 `hal_retention_prepare()`；唯一例外是入口 `hal_wdog_disable()` 关闭复位默认使能的 WDOG，否则 WDOG 会在 20 ms 启动窗口内复位 MCU |
| C3 | **外设初始化仅在刷写模式入口执行** | 所有外设配置集中在 `boot_flash_mode_init()`：`hal_clock_init`、`hal_pinmux_init`、`hal_time_init`、`hal_irq_init`、`hal_comm_init`、`hal_wdog_init`、`hal_flash_init` |
| C4 | **控制标志必须双字** | BootManager 每个控制字段保存 `value` 与 `~value`；写顺序为反码 → DMB → 原值 → DMB；读取校验异或为 `0xFFFFFFFF` |
| C5 | **启动失败计数用单字段** | 仅用 `attempt_count` 表示连续失败次数，跳转前递增，App 成功运行后清零；不引入第二个成功/失败标志 |
| C6 | **连续 3 次启动失败后停留 Bootloader** | `attempt_count >= 3` 时将该 App 标为耗尽并切换下一候选；无候选则进入刷写模式 |
| C7 | **支持多 APP 分区与按优先级跳转** | 描述符表按优先级排列（索引越小优先级越高），最多 8 个槽位；耗尽位图记录本次上电期间已失败槽位 |
| C8 | **分层可移植** | L3 核心不包含任何平台头文件；寄存器访问只存在于 L1/L2；主机模拟与 S32K144 共用同一份核心逻辑 |

---

## 4. 快速构建与测试

### 4.1 主机模拟（CMake + GCC/CC，无独立 Makefile）

```bash
cd boot
cmake -S . -B build
cmake --build build
cd build && ctest --output-on-failure
```

- 主机目标使用系统 C 编译器（GCC/Clang），CMake 配置 `AMBOOT_PLATFORM_SIM`，**不依赖独立的 Makefile**。
- 主机模拟通过 `AMBOOT_PLATFORM_SIM` 启用，地址布局与 S32K144 保持一致，测试可直接驱动模拟 CAN、Flash、RAM 与时间。
- 测试覆盖：BootManager、候选选择、SBL 加载/校验/调用、Flash 范围保护、ISO-TP/UDS 刷写与持久化。完整报文、镜像和模拟验收命令见 [PBL 刷写协议 §4](../doc/pbl-flash-requirements.md)。
- PBL 与 SBL 主机测试分别使用裁剪后的源码库：SBL 目标链接 `src/svc/boot_table.c`，不链接 PBL 的 App 表/跳转/SBL 加载器。

### 4.2 可选 ARM 交叉目标

```bash
cd boot
cmake -S . -B build -DAMBOOT_BUILD_ARM=ON
cmake --build build --target arm-pbl
cmake --build build --target arm-sbl
```

- 需要本机已安装 `arm-none-eabi-gcc`/`arm-none-eabi-objcopy`；若未找到会自动跳过 ARM 自定义目标。
- 使用 `AMBOOT_PLATFORM_S32K144` 编译；PBL 与 SBL 各自的源文件位于 `pbl/` 与 `sbl/`，启动文件与链接脚本也分别位于这两个目录。
- SBL 为独立镜像：只链接 `boot/src/drv/sbl/*` 与 `boot/src/svc/amboot/boot_manager.c`、`boot/src/svc/crc32.c`；不包含 `pbl/*`（协议、应用表、跳转、SBL 加载器）。
- 若未安装交叉工具链，仅执行主机 CTest 即可完成协议与核心逻辑验证。S32K144 交叉镜像仍需在真实硬件上验证 Flash 擦写时序、CAN 收发与链接脚本布局。

### 4.3 S32DS 工程

`boot/s32ds/` 提供 PBL 与 SBL 两个 S32DS（NXP GCC 10.2，S32DS 3.6.x）工程，RTD 3.0.0 SDK 已挂载；App 工程位于仓库根目录 `amboot/app`。导入与编译步骤见 [s32ds/README.md](s32ds/README.md)。

---

## 5. App 集成示例

参考实现位于仓库根目录 `amboot/app`（已在 `app/src/svc/amboot/` 保留 `boot_manager.c`、`amboot_app.c` 本地副本）；本节说明接口契约。App 需要：

1. 在工程内包含/链接 `boot_manager.c` 与 `amboot_app.c`（`boot/src/svc/amboot/` 为 Bootloader 侧副本，`app/src/svc/amboot/` 为 App 侧副本）以及平台的 `boot/src/hal/pal/<platform>` HAL 实现；头文件包含对应工程的 `src/svc/include` 与 `boot/src/hal`。
2. 链接脚本声明与 PBL 相同的 `BOOT_MGR` 区域（`0x20000000`，64 B）并以 `NOLOAD` 段放置 `g_boot_mgr`，从 `.bss`/栈中排除。
3. 启动文件把 `SCB->VTOR` 设置为自身 App 槽位基址（例如 APP0 为 `0x0000C000`），不得写 0 后不恢复。
4. 集成两个 API（声明在 `amboot/amboot_app.h`）：

```c
#include "amboot/amboot_app.h"

/* 1) 启动并稳定运行 1 s 后调用一次（例如周期任务中只执行一次）。
 *    清零 attempt_count，表示本次启动成功。 */
void app_startup_task_1s(void)
{
    amboot_app_boot_confirm();
}

/* 2) 收到升级指令时调用，然后执行软复位。
 *    下一次启动 PBL 将看到 upgrade_request 并进入刷写模式。
 *    注意：App 不得自行擦写 Flash 或持久化扇区。 */
void app_request_firmware_upgrade(void)
{
    amboot_app_request_upgrade();
    /* 调用平台软复位，例如 NVIC_SystemReset() 或 hal_system_reset() */
}

/* 3) 收到 UDS 0x11 ECUReset 时调用，然后软复位。
 *    默认由 PBL 在进入刷写模式后发送一次 0x51 <sub>；reset_type 取
 *    AMBOOT_BOOT_RESET_RSP_HARD / AMBOOT_BOOT_RESET_RSP_SOFT。 */
void app_handle_ecu_reset(uint32_t reset_type)
{
    amboot_app_request_reset_to_boot(reset_type);
    /* 调用平台软复位 */
}
```

App 参考实现见仓库根目录 `amboot/app`：`App_Main.c` 调用 `amboot_app_boot_confirm()`；`uds/Uds_Reset.c` 根据 `UDS_RESET_RESPONSE_IN_BOOT`（默认 `1`）调用 `amboot_app_request_reset_to_boot()` 或 `amboot_app_request_upgrade()`。

时序语义：PBL 跳转前把 `attempt_count` 加 1；App 若在 1 s 内 HardFault、看门狗复位或死机重启，计数保持递增；连续 3 次失败后该槽位耗尽，PBL 尝试下一候选或停留刷写模式。App 在 1 s 后调用 `amboot_app_boot_confirm()` 将计数清零。

---

## 6. 进一步阅读

项目文档统一位于根目录 `doc/`：

- [文档中心](../doc/README.md)：文档索引、快速构建与目录概览。
- [架构设计](../doc/architecture.md)：职责划分（§0）、分层边界、内存与链接契约、BootManager、BootTable、启动决策、Flash 引擎、SBL 下载与调用、UDS/ISO-TP 服务与刷写时序。
- [API 参考](../doc/api.md)：核心 API、HAL 接口、协议 API、配置宏与 App 集成接口。
- [移植指南](../doc/porting-guide.md)：新 MCU/平台的配置、PAL 实现、链接脚本、S32K144 专项参数与验证清单。
- [S32K144 内存方案](../doc/s32k144-memory.md)：Flash/RAM 布局、链接脚本、BootManager、BootTable 与 Retention。
- [SBL 独立编译与生产 BIN 方案](../doc/sbl-build.md)：SBL 源码归属、函数表头、CMake `arm-sbl` 目标、生产 `.bin` 生成与校验，以及当前代码的改造待办。
- [方案评估](../doc/solution-evaluation.md)：两阶段架构、HAL/PAL、Retention 与持久化、多 App、轮询 CAN、软件 CRC、安全占位算法等选型权衡与风险缓解。
