# aboot 移植指南

本文档说明如何把 `aboot` 移植到新的 MCU/硬件平台。核心原则：**只改 L1/L2（配置、PAL、链接脚本、启动文件），不修改 L3 核心逻辑**；所有寄存器访问限制在 `hal/pal/<platform>/`；移植完成后必须验证约束 C1–C8。S32K144 作为参考平台给出具体参数。

---

## 1. 移植检查清单（对应 agent.md 8.3）

在开始移植前逐项确认并勾选：

- [ ] 实现 `hal_flash_*`：确认扇区粒度、编程对齐、擦除/编程命令时序、擦写时取指约束（是否需要 RAM 执行）
- [ ] 确定 PBL / APP 分区基址与大小（4 KB 或本芯片扇区对齐、互不重叠、位于 Flash 内），更新 PBL 启动候选配置宏与 SBL `sbl/boot_table.c` 的 BootTable 条目
- [ ] 确认 RAM 中可跨复位保留的区域（Retention 或备份域），确认 `BOOT_MGR` 地址与 PBL/App 双方链接脚本一致
- [ ] 确认 SBL 执行区满足取指性能要求（S32K144 使用 SRAM_L `0x1FFF8000`，16 KB）
- [ ] 实现 `hal_set_vtor` / `hal_set_msp` / `hal_branch_to` 跳转契约
- [ ] 提供刷写模式外设初始化序列（`hal_clock_init`、`hal_pinmux_init`、`hal_time_init`、`hal_irq_init`、`hal_comm_init`、`hal_wdog_init`、`hal_flash_init`）
- [ ] 验证正常启动路径下所有外设寄存器保持复位值（零外设初始化）
- [ ] 提供 CRC32 与可选签名校验实现（可复用 `hal/pal/common/hal_crc_sw.c` 或覆盖为硬件 CRC）
- [ ] 链接脚本双端保留 `BOOT_MGR`（`.boot_mgr` `NOLOAD`），启动文件不把 VTOR 写 0 后不恢复
- [ ] 掉电场景启用持久化扇区，并实现 PBL 启动读取 / RAM SBL 跳转前保存写回
- [ ] 主机模拟测试全部通过；交叉编译 PBL 与 SBL 镜像并检查尺寸/向量表/链接地址

---

## 2. 创建平台配置头文件 `aboot_config_<platform>.h`

在 `aboot/include/aboot/` 新建 `aboot_config_<platform>.h`，至少定义以下宏（参考 `aboot_config_s32k144.h` / `aboot_config_sim.h`）：

```c
#ifndef ABOOT_CONFIG_<PLATFORM>_H
#define ABOOT_CONFIG_<PLATFORM>_H

#define ABOOT_PLATFORM_NAME              "<PLATFORM>"

/* Flash 几何信息：hal_flash_info() 与 app_table 校验的基础 */
#define ABOOT_FLASH_BASE                 0x00000000UL
#define ABOOT_FLASH_SIZE                 0x00080000UL
#define ABOOT_FLASH_SECTOR_SIZE          0x00001000UL  /* 必须与实际擦除粒度一致 */
#define ABOOT_FLASH_WRITE_ALIGN          8U           /* 必须与编程短语/字对齐一致 */

/* PBL 区 */
#define ABOOT_PBL_BASE                   0x00000000UL
#define ABOOT_PBL_SIZE                   0x0000C000UL

/* App 槽位：按优先级排列，index 0 最高；地址/大小需满足扇区对齐 */
#define ABOOT_APP_COUNT                  3U
#define ABOOT_APP0_BASE                  0x0000C000UL
#define ABOOT_APP0_SIZE                  0x00028000UL
#define ABOOT_APP0_ENABLED               1U
#define ABOOT_APP1_BASE                  0x00034000UL
#define ABOOT_APP1_SIZE                  0x00028000UL
#define ABOOT_APP1_ENABLED               1U
#define ABOOT_APP2_BASE                  0x0005C000UL
#define ABOOT_APP2_SIZE                  0x00023000UL
#define ABOOT_APP2_ENABLED               1U

/* 可选持久化扇区：必须与所有 App 槽位不重叠 */
#define ABOOT_PERSIST_ADDR               0x0007F000UL
#define ABOOT_PERSIST_SIZE               0x00001000UL

/* 共享 BootManager 区：PBL 与 App 链接脚本必须完全一致 */
#define ABOOT_BOOT_MGR_ADDR              0x20000000UL
#define ABOOT_BOOT_MGR_SIZE              64U

/* RAM 区域：按实际物理/ECC 区域分别声明 */
#define ABOOT_RAM_L_BASE                 0x1FFF8000UL
#define ABOOT_RAM_L_SIZE                 0x00008000UL
#define ABOOT_RAM_U_BASE                 0x20000000UL
#define ABOOT_RAM_U_SIZE                 0x00008000UL
#define ABOOT_RAM_REGION_COUNT           2U

/* SBL 执行窗口：必须位于可执行 RAM 内，且不与 BootManager/栈冲突 */
#define ABOOT_SBL_BASE                   0x1FFF8000UL
#define ABOOT_SBL_SIZE                   0x00004000UL

/* 时钟参考（供 CAN/时间实现使用） */
#define ABOOT_CPU_CLOCK_HZ               8000000UL
#define ABOOT_BUS_CLOCK_HZ               8000000UL

#endif
```

注意事项：

- `ABOOT_BOOT_MGR_ADDR` 必须是链接脚本中 `BOOT_MGR` 区域的起始地址，长度固定 `ABOOT_BOOT_MGR_SIZE = 64`；与 `include/aboot/boot_manager.h` 中 `BootManager_t` 大小一致（含 `reset_response` 成对字段，`reserved[6]` 填充）。
- `ABOOT_PERSIST_ADDR/SIZE` 即使不启用持久化也要定义合法值（且不与 App 槽位重叠），因为 `app_table_init()` 会用它们校验槽位范围；若不使用持久化，可将该区域从 App 槽位之外保留。
- `ABOOT_APP_COUNT` 当前 `app_table.c` 支持最多 3 个槽位（APP0/APP1/APP2，且 `<= ABOOT_MAX_APPS = 8`）；若需超过 3 个槽位，扩展 `app_table.c` 的静态表初始化并保持 `aboot_config.h` 的 `ABOOT_MAX_APPS` 限制。
- `ABOOT_RAM_L_*` / `ABOOT_RAM_U_*` 等 RAM 区域需在 `hal_ram_range_valid()` 中逐区校验，不假设区域连续。
- 可选功能宏通常位于 `aboot_config.h`，可在编译命令行覆盖：`ABOOT_CAN_FD_ENABLED`、`ABOOT_PERSIST_ENABLED`、`ABOOT_AUTO_ERASE_ON_DOWNLOAD`、`ABOOT_REQUIRE_DOWNLOAD_CRC`、`ABOOT_TP_BUFFER_SIZE`、`ABOOT_CAN_REQUEST_ID/RESPONSE_ID`、`ABOOT_WDOG_ENABLE`、`ABOOT_UDS_S3_TIMEOUT_MS` 等。

### 2.1 在 `aboot_config.h` 注册平台宏

在 `aboot/include/aboot/aboot_config.h` 的平台选择处新增分支：

```c
#if defined(ABOOT_PLATFORM_S32K144)
#include "aboot_config_s32k144.h"
#elif defined(ABOOT_PLATFORM_SIM)
#include "aboot_config_sim.h"
#elif defined(ABOOT_PLATFORM_<PLATFORM>)
#include "aboot_config_<platform>.h"
#else
#error "Define ABOOT_PLATFORM_S32K144 or ABOOT_PLATFORM_SIM"
#endif
```

并在 CMake 构建（`CMakeLists.txt`）中为对应目标添加 `-DABOOT_PLATFORM_<PLATFORM>`；SBL 目标还需 `-DABOOT_TARGET_SBL`（使 `ABOOT_IS_PBL == 0`，启用 SBL 侧服务行为），并按裁剪清单链接 `sbl/boot_table.c`。刷写段表只在 SBL `sbl/boot_table.c` 中维护，PBL 不链接/不解析它。

---

## 3. HAL 接口清单与实现职责

所有接口声明位于 `aboot/hal/`，平台实现放在 `aboot/hal/pal/<platform>/`。除 `hal_crc32` 外，下表接口的**唯一实现**应由目标 PAL 提供；主机模拟实现放在 `hal/pal/sim/`。

### 3.1 Flash：`hal_flash.h`

| 接口/类型 | 职责与约束 |
|---|---|
| `hal_flash_info_t { base, size, sector_size, write_align }` / `hal_flash_info()` | 返回 Flash 几何信息；`flash_engine` 与 `app_table_init()` 以此校验范围和对齐。必须与 `aboot_config_<platform>.h` 一致 |
| `int hal_flash_init(void)` | 初始化 Flash 控制器/驱动（仅刷写模式调用）；返回 0 成功 |
| `int hal_flash_erase(uint32_t addr, uint32_t len)` | 擦除指定范围（调用者已按 `sector_size` 对齐并完成范围检查）；必须先调用 `hal_flash_prepare()` 或在其内部处理预取/缓存；返回 0 成功 |
| `int hal_flash_program(uint32_t addr, const uint8_t *data, uint32_t len)` | 编程数据；要求地址/长度按 `write_align` 对齐（整短语）；返回 0 成功 |
| `int hal_flash_read(uint32_t addr, uint8_t *buf, uint32_t len)` | 读取 Flash（可用于正常启动路径读取向量/签名，不得产生副作用） |
| `void hal_flash_prepare(void)` | 可选钩子，在擦除/编程前调用；S32K144 用于关闭 OCMDR0/1 预取等 |

实现注意：擦除/编程期间不得从同一 Flash 分区取指（C1）；PBL 只做读与加载 SBL，真正擦写发生在 RAM SBL；若硬件有 ECC/等待周期/命令完成轮询，使用 `ABOOT_FLASH_TIMEOUT_LOOPS` 防止死等。

### 3.2 系统控制：`hal_system.h`

| 接口 | 职责与约束 |
|---|---|
| `hal_disable_irq()` / `hal_enable_irq()` | 关/开全局中断（跳转前关闭）；正常路径允许调用 `hal_disable_irq()` |
| `hal_set_vtor(uint32_t base)` | 设置向量表基址；Cortex-M 写 `SCB->VTOR = base`，随后由调用者 `hal_dmb(); hal_isb()` |
| `hal_set_msp(uint32_t msp)` | 设置主栈指针（跳转前） |
| `hal_branch_to(uint32_t pc)` | 跳转到复位入口（Thumb 位保持），`noreturn` |
| `hal_system_reset(void)` | 系统复位（软复位/延迟复位），`noreturn` |
| `hal_dmb()` / `hal_isb()` | 数据/指令同步屏障（Cortex-M 用 `__DMB()/__ISB()` 或内联汇编） |
| `hal_retention_prepare(void)` | 在正常路径也可安全调用；仅配置跨复位 SRAM 保留控制位，不触碰其他外设。S32K144：软复位前清零 `SIM->CHIPCTL.SRAMU_RETEN`（bit20） |

### 3.3 时钟与引脚：`hal_clock.h` / `hal_pinmux.h`

| 接口 | 职责与约束 |
|---|---|
| `void hal_clock_init(void)` | 仅刷写模式调用：配置/确认 CPU、总线、CAN 所需时钟（S32K144 默认 SIRC 8 MHz） |
| `uint32_t hal_clock_get_cpu_hz(void)` / `hal_clock_get_bus_hz(void)` | 返回当前时钟频率 |
| `void hal_pinmux_init(void)` | 仅刷写模式调用：配置通信引脚复用（CAN TX/RX、按需收发器控制引脚）；端口/PCC 时钟门控在此完成 |

### 3.4 通信：`hal_comm.h`

```c
typedef struct {
    uint32_t id;
    uint8_t  dlc;
    bool     extended;
    bool     fd;
    uint8_t  data[64];
} hal_comm_frame_t;

int hal_comm_init(void);
int hal_comm_send(const hal_comm_frame_t *frame, uint32_t timeout_ms);
int hal_comm_recv(hal_comm_frame_t *frame, uint32_t timeout_ms);
```

| 接口 | 职责与约束 |
|---|---|
| `hal_comm_init()` | 仅刷写模式调用：初始化 CAN（500 kbps 默认）或 UART 适配；返回 0 成功 |
| `hal_comm_send(frame, timeout_ms)` | 发送一帧；`dlc` 为数据长度，FD 时可达 64；返回 0 成功，非 0 超时/失败 |
| `hal_comm_recv(frame, timeout_ms)` | 接收一帧；`timeout_ms = 0` 时非阻塞立即返回（无帧返回非 0），供 `isotp_poll()` 使用；`timeout_ms > 0` 用于流控等待 |

注意：`isotp_send()` 是阻塞式发送并等待 FC；`isotp_poll()` 依赖 `hal_comm_recv(..., 0)` 非阻塞读。UART 等字节流可用单一虚拟 `id` 并自行分帧适配。

### 3.5 时间与看门狗：`hal_time.h` / `hal_wdog.h`

| 接口 | 职责与约束 |
|---|---|
| `hal_time_init()` | 仅刷写模式调用：启动毫秒时基（S32K144 可用 LPTMR/SysTick 等，注意默认时钟 8 MHz） |
| `hal_time_get_ms()` | 返回单调递增毫秒计数（溢出可按无符号差值处理）；用于 P2/S3/ISO-TP 超时与延时 |
| `hal_time_delay_ms(uint32_t ms)` | 毫秒忙等/阻塞延时；不能依赖中断（轮询实现） |
| `hal_wdog_init()` | 仅刷写模式调用：按 `ABOOT_WDOG_ENABLE` 决定是否启动/配置看门狗；PBL 正常路径禁止调用 |
| `hal_wdog_feed()` | 刷写主循环/阻塞发送期间喂狗；若看门狗未启用应安全无副作用 |

### 3.6 中断与内存：`hal_irq.h` / `hal_memory.h`

| 接口 | 职责与约束 |
|---|---|
| `hal_irq_init()` | 仅刷写模式调用；轮询方案可为空实现，不得在正常路径调用 |
| `hal_ram_write(addr, data, len)` | 写 RAM（SBL 加载器写 SRAM 执行区、测试/持久化加载等）；带范围检查，返回 0 成功 |
| `hal_ram_read(addr, buf, len)` | 读 RAM（读取 SBL 向量表等）；返回 0 成功 |
| `bool hal_ram_range_valid(addr, len)` | 校验 `[addr, addr+len)` 是否完全落在任一合法可写/可执行 RAM 区域（用于 App/SBL 初始 MSP 校验与 `hal_ram_*`）；必须分别检查配置的 RAM 区域（S32K144：SRAM_L 与 SRAM_U 分开校验，避免整数溢出和空洞误判） |

### 3.7 CRC：`hal_crc.h`

```c
uint32_t hal_crc32(const uint8_t *data, uint32_t len);
```

- 默认实现：`hal/pal/common/hal_crc_sw.c` 调用 `core/crc32.c` 软件 IEEE 802.3 CRC32（反射多项式 `0xEDB88320`，初值/终值 `0xFFFFFFFF`）。
- 移植时可直接复用；若平台有硬件 CRC 且结果与 IEEE 802.3 位序/初值/终值完全一致，可在 `hal/pal/<platform>/` 覆盖实现（并从构建中移除或弱化公共实现），主机模拟与目标平台必须通过相同测试向量。

---

## 4. 实现 PAL 文件

在 `aboot/hal/pal/<platform>/` 下按模块创建实现文件，例如：

```text
aboot/hal/pal/<platform>/
├── hal_flash_<platform>.c     # hal_flash_*
├── hal_system_<platform>.c    # hal_system_*（含跳转、屏障、Retention、复位）
├── hal_clock_<platform>.c     # hal_clock_*
├── hal_pinmux_<platform>.c    # hal_pinmux_*
├── hal_comm_<platform>.c      # hal_comm_*
├── hal_time_<platform>.c      # hal_time_*
├── hal_wdog_<platform>.c      # hal_wdog_*
├── hal_irq_<platform>.c       # hal_irq_*
├── hal_memory_<platform>.c    # hal_memory_*
└── hal_crc_<platform>.c       # 可选：若覆盖默认 hal_crc_sw.c
```

另外需要：

- 启动文件（汇编或 C）：最小化 Reset_Handler/向量表；配置栈顶符号（S32K144 为 `0x20008000`）；`SystemInit` 不为空时也只做 FPU/RAM 等内核级初始化；**不得**配置 SCG/PCC/PORT/WDOG，不得把 `VTOR` 写 0 后不恢复。
- 链接脚本：PBL、各 App、SBL 分别提供（见下节）。
- 平台层不得依赖 `core/` 的实现细节；核心不直接 `#include` 平台头文件；`hal/pal/` 内部可使用芯片头文件或寄存器定义。

### 4.1 `hal/pal/sim/` 主机模拟参考

主机模拟平台已经提供了可测试的 PAL 行为，可作为接口语义参考：

- `hal_flash_sim.c`：`g_flash[ABOOT_FLASH_SIZE]` 数组模拟擦除（写 `0xFF`）与编程（按位与，仅 1→0），未初始化时拒绝擦除/编程；`sim_flash_set/reset/ptr` 供测试注入与检查。
- `hal_memory_sim.c`：`g_ram[]` 模拟 SRAM，`sim_ram_set/reset/ptr`。
- `hal_comm_sim.c`：RX/TX 队列（深度 32），`sim_can_inject()` 注入测试帧，`sim_can_pop_tx()/sim_can_tx_count()` 检查响应；`hal_comm_init()` 与 $hal_comm_send/recv$ 记录初始化计数。
- `hal_system_sim.c`：记录 `vtor/msp/pc`、复位次数、关中断次数；`hal_branch_to()`/`hal_system_reset()` 通过 hook 可观察控制流并进入死循环模拟不返回。
- `hal_clock_sim.c`、`hal_pinmux_sim.c`（在 clock 文件内）、`hal_time_sim.c`、`hal_wdog_sim.c`、`hal_irq_sim.c`：记录初始化/喂狗计数，`sim_time_advance()` 推进毫秒时间；测试据此断言正常启动路径计数全为 0。
- `hal_crc_sw.c`：复用软件 CRC。

---

## 5. 链接脚本契约（PBL / App / SBL）

### 5.1 共享 `BOOT_MGR` 区域

PBL 与每个 App 的链接脚本都必须声明相同的 `BOOT_MGR` 区域，并以 `NOLOAD` 段承载 `g_boot_mgr`：

```ld
MEMORY
{
  /* PBL: ORIGIN = ABOOT_PBL_BASE；App N: ORIGIN = ABOOT_APPn_BASE */
  FLASH (rx)   : ORIGIN = 0x00000000, LENGTH = 0xC000
  RAM         : ORIGIN = 0x20000040, LENGTH = 0x7FC0   /* 排除前 64B 共享区 */
  BOOT_MGR (rw): ORIGIN = 0x20000000, LENGTH = 64
}

SECTIONS
{
  .boot_mgr (NOLOAD) :
  {
    KEEP(*(.boot_mgr))
  } > BOOT_MGR

  .text : { ... } > FLASH
  .data : { ... } > RAM AT > FLASH
  .bss  : { ... } > RAM
  /* 栈顶符号设为 0x20008000（向下增长），不得伸入 BOOT_MGR */
  _estack = 0x20008000;
}
```

要点：

- PBL 与 App 的 `BOOT_MGR` 必须 ORIGIN/LENGTH 完全一致；`g_boot_mgr` 位于 `.boot_mgr`，链接器不会在启动时对 `NOLOAD` 段清零。
- App 的 RAM 区域不能覆盖 `0x20000000..0x2000003F`；栈/堆同样排除。
- PBL 的 `FLASH` 起点为 `ABOOT_PBL_BASE`；App N 为对应 `ABOOT_APPn_BASE`；SBL 固定链接到 `ABOOT_SBL_BASE`（S32K144 为 `0x1FFF8000`，16 KB）。
- 启动文件约定：PBL 不改写 `SCB->VTOR`（保持复位默认 0 = PBL 基址）；App 启动时设置 `SCB->VTOR = APP_N_BASE` 并 `DSB/ISB`；SBL 由加载器设置 `VTOR = ABOOT_SBL_BASE`。
- 各镜像大小需检查：PBL <= 32 KB，App <= 对应槽位大小，SBL <= 16 KB；App 生成/后处理时需确保槽位末尾有效签名区域可写（由 SBL `mark_app_valid` 在 `slot_end - 8` 写 8 字节短语，固件本身不应占用末尾 8 字节或须保留为 `0xFF`）。

---

## 6. S32K144 平台专项说明

| 项目 | 说明 |
|---|---|
| 时钟 | 复位默认 SIRC 8 MHz；`ABOOT_CPU_CLOCK_HZ = 8000000`、`ABOOT_BUS_CLOCK_HZ = 8000000`；正常启动路径不切换时钟，仅刷写模式 `hal_clock_init()` 确认/配置 |
| CAN 位时序 | FlexCAN 默认 500 kbps，SIRC 8 MHz：`CTRL1` 配置 prescaler = 0，`PROPSEG`/`PSEG1`/`PSEG2` = 4，`RJW` = 3，`CLKSRC` = 1；实际写入需按参考手册字段位置与采样点核对 |
| 引脚 | CAN0 使用 PTE4（RX）/ PTE5（TX），复用 ALT5；收发器 TJA1050 的 STB 引脚由 PTD0 与 PTE0 控制（GPIO 输出，低电平=正常收发，高电平=待机） |
| Flash 控制器 | FTFC：扇区 4 KB（`ABOOT_FLASH_SECTOR_SIZE = 0x1000`），编程短语 8 字节（`ABOOT_FLASH_WRITE_ALIGN = 8`）；擦除扇区命令 `0x09`，编程短语命令 `0x07`；擦写前通过 `hal_flash_prepare()` 关闭 OCMDR0/1 预取并处理命令完成/错误标志（使用 `ABOOT_FLASH_TIMEOUT_LOOPS` 限时）；`mark_app_valid` 在 `slot_end - 8` 编程 8 字节 `{0xFFFFFFFF, 0x55AA55AA}` |
| RAM 区域 | SRAM_L 32 KB @ `0x1FFF8000..0x1FFFFFFF`，SRAM_U 32 KB @ `0x20000000..0x20007FFF`；`hal_ram_range_valid()` 按 `ABOOT_RAM_REGION_COUNT = 2` 分别校验，避免把非法地址/空洞当作有效 RAM；SBL 执行区为 SRAM_L 前 16 KB |
| Retention | 软复位前通过 `hal_retention_prepare()` 清零 `SIM->CHIPCTL.SRAMU_RETEN`（bit20）；S32K144 语义下该位清零使复位后 SRAM_U 不清除（以参考手册为准），确保 `0x20000000` BootManager 跨复位保留；该操作不触碰其他外设 |
| 看门狗 | WDOG 基址为 `0x40052000`（注意不是旧 `boot/` 中错误的 `0x40064000`）；PBL 正常路径不启动/不触碰看门狗，仅刷写模式 `hal_wdog_init()`/`hal_wdog_feed()` 访问 |
| SBL 跳转后 | SBL 重新初始化 CAN/时钟/时间/看门狗，初始处于编程会话且安全等级 1 已解锁；上位机需轮询 `0x3E` 直到 SBL 响应（参见架构文档 9.2 / 11.5） |

若启用 Flash 持久化：在链接布局中确认 APP2 末尾（`0x0007F000`）属于保留扇区，任何 App 链接脚本不得使用该地址；持久化写入只能在 RAM SBL 中进行（PBL 在 Flash 中执行，不得写该扇区）。

---

## 7. 构建与测试

### 7.1 主机模拟（CMake + GCC/CC）

```bash
cd aboot
cmake -S . -B build
cmake --build build
cd build && ctest --output-on-failure
```

- 使用 CMake + 系统 C 编译器构建主机测试，不再使用独立 Makefile；CTest 运行全部测试。
- 主机模拟平台通过 `-DABOOT_PLATFORM_SIM` 选择 `aboot_config_sim.h`（地址布局与 S32K144 一致）。
- PBL 与 SBL 主机测试分别使用裁剪后的源码库；移植新平台前建议先在主机模拟上跑通核心、协议与 BootTable 测试，再实现目标 PAL。

### 7.2 ARM 交叉编译（可选，CMake + arm-none-eabi-gcc）

```bash
cd aboot
cmake -S . -B build -DABOOT_BUILD_ARM=ON
cmake --build build --target arm-pbl
cmake --build build --target arm-sbl
```

- 工具链必须已安装（`arm-none-eabi-gcc`/`arm-none-eabi-objcopy` 在 `PATH` 中，或通过 `-DABOOT_ARM_GCC=...` 指定）；未安装时 CMake 自动跳过 ARM 目标，仅执行主机测试。
- 构建定义：PBL 目标 `-DABOOT_PLATFORM_S32K144`；SBL 目标额外加 `-DABOOT_TARGET_SBL`；SBL 源码清单独立裁剪，不含 `app_table.c`/`boot_jump.c`/`sbl_loader.c`/`aboot_app.c`，包含 `sbl/boot_table.c` 与 `flash_engine.c`。
- 检查生成的 ELF 向量表：初始 MSP 位于合法 RAM、复位 PC 位于对应区域且 Thumb 位为 1；SBL 链接地址为 `0x1FFF8000` 且大小 <= 16 KB；PBL 链接于 `0x00000000` 且 <= 32 KB。

---

## 8. 验证清单

### 8.1 正常启动路径零外设访问

- 主机模拟测试断言正常跳转路径上 `sim_get_clock_init_count()`、`sim_get_pinmux_init_count()`、`sim_get_time_init_count()`、`sim_get_irq_init_count()`、`sim_get_comm_init_count()`、`sim_get_wdog_init_count()` 全部保持 0，同时检查跳转记录 `vtor == app_base`、`msp`/`pc` 正确。
- 目标硬件上：用调试器/跟踪在 PBL 正常路径（无升级请求、App 有效）设断点，确认 PCC/SCG/PORT/FlexCAN/WDOG/NVIC 等寄存器未被写入；确认 PBL 启动文件未访问外设。
- 验证 App 1 s 后调用 `aboot_app_boot_confirm()` 使 `attempt_count` 归零；连续 3 次在 1 s 内复位后该槽位耗尽并切换下一候选或进入刷写模式。

### 8.2 C1–C8 约束验证

| 约束 | 验证方法 |
|---|---|
| C1 PBL 在 Flash、SBL 在 RAM | 正常/刷写模式断点确认 SBL 代码运行地址位于 `0x1FFF8000..0x1FFF8FFF`；SBL 擦写 App 时 PBL 不取指 Flash；PBL 对 `0x31 FF00/FF02` 返回 NRC `0x22` |
| C2 正常路径零外设初始化 | 8.1 的模拟计数为 0 + 目标寄存器检查；PBL 启动文件审查（无 WDOG/SCG/PCC/PORT/VTOR 写 0） |
| C3 外设初始化集中 | 代码审查确认外设初始化只在 `boot_flash_mode_init()`（及 SBL 的刷写模式初始化）；阶段 1 无外设访问 |
| C4 成对字段 | 测试构造原值/反码不匹配、撕裂值，验证 `boot_mgr_read_pair()` 拒绝、`boot_mgr_init_if_needed()` 修复；确认写入顺序反码→DMB→原值→DMB |
| C5 单 `attempt_count` | 审查 BootManager 无第二个成功/失败标志；测试跳转前计数 +1、App 确认清零、超过 3 修复为 0 |
| C6 3 次失败停留 Bootloader | 模拟连续 3 次启动未确认，验证当前槽位耗尽、切换候选；全部耗尽时进入刷写模式；验证 `FF01` 重置计数 |
| C7 多 App 优先级 | 配置多个有效 App，验证按索引从低到高选择；高优先级耗尽后回退；描述符重叠/越界/不齐/错误魔数时 `app_table_init()` 失败并进入刷写模式 |
| C8 分层可移植 | 核心/协议源文件不包含平台头文件；同一测试在 SIM 上通过；新平台只需新增配置/PAL/链接脚本 |

### 8.3 协议与可选功能验证

- **基础 UDS**：`0x10` 会话切换、`0x27` 仅编程会话可用且 placeholder seed/key 正确/错误分支、`0x22` 读取 DID `F180/F186/F189/F190/F195`、`0x3E` 保持会话、S3 5000 ms 超时恢复默认会话/锁定安全/中止下载。
- **下载流程**：PBL 下载 SBL 到 `0x1FFF8000`（`0x34` LFI=0x20、maxBlock=0x0402；`0x36` 多帧/`0x37` 可选 4 字节大端 CRC；`0x31 FF01` 校验后延迟跳转）；SBL 被跳转后重新初始化 CAN，无需重新 `0x10/0x27`，`0x3E` 可响应；SBL 按内嵌 BootTable 校验下载/擦除目标并下载 App 段，自动擦除（`ABOOT_AUTO_ERASE_ON_DOWNLOAD=1`，先发 NRC `0x78`）、尾部不足 8 字节补 `0xFF`、`FF01` 标记有效（`slot_end-8` 写 8 字节 `{0xFFFFFFFF, 0x55AA55AA}`）、清升级请求、清计数，再由 `0x11` 延迟复位后 PBL 跳转新 App。
- **例程与复位**：`0x31 FF00`（省略索引=所有 enabled 槽位；PBL 返回 NRC `0x22`）、`0x31 FF02`（PBL 返回 NRC `0x22`）、`0x31` 正响应 `[0x71, sub, ridHi, ridLo, 0x00]`；`0x11 0x01/0x02/0x03` 先正响应后延迟复位。
- **SBL 裁剪与 BootTable**：确认 SBL 目标不链接 `app_table.c`/`boot_jump.c`/`sbl_loader.c`/`aboot_app.c`，PBL 目标不链接 `flash_engine.c`/`sbl/boot_table.c`；`test_boot_table` 与 `test_uds_sbl` 验证 BootTable 范围保护及 SBL 刷写流程；修改 `sbl/boot_table.c` 无需修改 PBL。
- **边界与保护**：Flash 引擎拒绝擦写 PBL/持久化扇区/越界/非对齐/BootTable 外区域；`0x36` 超出声明长度或 `0x37` 未收满/CRC 错误返回负响应。
- **可选功能**：
  - CAN-FD：编译开启 `ABOOT_CAN_FD_ENABLED`，验证 64 字节帧、SF/FF/CF 长度与 `0xCC` 填充，经典 CAN 模式仍正常；S32K144 PAL 当前只实现经典 CAN 收发，启用 CAN-FD 需要扩展该 PAL 的 MB/CTRL 配置与收发路径。
  - 持久化：开启 `ABOOT_PERSIST_ENABLED`，验证仅 RAM SBL 保存、`0x7F000` 镜像有效；模拟掉电（清 RAM）后 PBL 能从持久化恢复 `active_app_index/attempt_count`；损坏镜像被忽略；App 不写持久化扇区。
  - 安全算法：替换占位 Seed/Key 后进行错误密钥/重放/次数限制/S3 锁定测试；生产构建中确认占位常量不再生效。
  - 新增 App 槽位：按配置增加 `ABOOT_APPn_*`、扩展 `app_table.c` 表初始化（<= 8 槽位）、为每个 App 提供起始地址对应的链接脚本、确认互不重叠且不与持久化扇区冲突。
