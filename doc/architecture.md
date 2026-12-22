# aboot 架构设计

本文档定义 `aboot` 的分层边界、内存与链接契约、核心数据结构、启动/刷写流程以及 UDS 协议行为。设计目标是在满足硬约束 C1–C8 的前提下，使核心逻辑与 MCU 平台解耦，并支持主机模拟验证。

> 当前实现状态：L3 核心、HAL 接口、ISO-TP、UDS/刷写服务、主机模拟 PAL、S32K144 PAL、启动/链接脚本与主机测试均已落地；行为契约以 `include/aboot/`、`hal/` 头文件及本文档为准。

---

## 0. 职责划分（需求基线，权威定义）

本节定义 PBL、SBL、App 的职责边界。后续章节与本节冲突时以本节为准，相关章节已同步修订。

### 0.1 三个组件的职责

| 组件 | 运行位置 | 负责 | 不负责 |
|---|---|---|---|
| **PBL** | P-Flash `0x00000000`，常驻，48 KB | 上电决策与 App 候选选择、跳转；**全部 UDS 服务**（`0x10`、`0x11`、`0x22`、`0x27`、`0x31`、`0x34`、`0x36`、`0x37`、`0x3E`）与 ISO-TP 传输；把 SBL 镜像下载到 RAM 并校验后**调用** SBL；`app_table`、BootManager | 不直接擦写或编程 Flash；不链接 Flash 驱动；不持有刷写段表 |
| **SBL** | 由 PBL 下载到 SRAM_L `0x1FFF8000`，最大 16 KB，PBL 以函数表调用 | **Flash 驱动**：段擦除、8 字节短语编程、回读校验、写 App 有效标记；**Flash 表**：BootTable（允许擦写的段、段边界、段有效魔数）；可选持久化镜像保存 | 不实现 UDS，不处理 ISO-TP，不直接驱动 CAN；不做启动决策；不跳转 App；不接管通信 |
| **App** | APP0/APP1/APP2 槽位（P-Flash） | 业务功能与应用层诊断（如 `0x11`、`0x22`、`0x31`、`0x3E`）；启动稳定 1 s 后 `aboot_app_boot_confirm()`；收到升级/复位请求后写 BootManager 并软复位，默认由 PBL 在复位后发送 `0x11` 正响应 `0x51 <sub>` | 不实现刷写服务（`0x34`、`0x36`、`0x37`，以及 `0x31` 的 `FF00`/`FF01`/`FF02`）；不擦写 Flash；不写持久化扇区 |

### 0.2 调用关系

- **PBL 是唯一控制方**：所有刷写事务由上位机经 PBL 的 UDS 发起，PBL 决定是否调用 SBL。
- **SBL 是被调用的服务例程**：以 RAM 中的函数表（§9.2）暴露接口，执行完毕返回状态码，**不回调 PBL，不接管通信**。
- **执行域分离（C1）**：Flash 擦除和编程只在 SBL 执行期间进行；PBL 所在扇区（`0x00000000`–`0x00007FFF`）永不被擦写，PBL 正在执行的代码永不位于被擦写的段内。
- **中断窗口（C11）**：SBL 每次 FTFC 命令前屏蔽中断、命令完成后恢复；PBL 的中断服务在该窗口内不得取指。

刷写一个 App 段的典型调用序列：

1. 上位机 `0x34`（App 段）→ PBL 检查会话与安全、地址和长度，调用 SBL `table_query()` 判定段，调用 SBL `erase_segment()` 擦除；
2. 上位机 `0x36` 块 → PBL 写入 RAM 暂存缓冲，凑满 8 字节短语后调用 SBL `program_phrase(addr, data8)`；
3. 上位机 `0x37`、`0x31 FF01` → PBL 校验 CRC，调用 SBL `mark_app_valid()`，清 `upgrade_request`，`attempt_count = 0`；
4. 上位机 `0x11` → PBL 请求 SBL 保存持久化镜像（若启用），然后复位。

### 0.3 构建与输出（三份独立镜像）

| 镜像 | 源工程 / CMake 目标 | 输出 | 链接地址 | 约束 |
|---|---|---|---|---|
| PBL | `aboot/s32ds/aboot_pbl`，`arm-pbl` | `aboot-pbl.elf`、`.bin` | Flash `0x0`，48 KB | 代码 + FCF（`0x400`）≤ 48 KB |
| SBL | `aboot/s32ds/aboot_sbl`，`arm-sbl` | `aboot-sbl.elf`、`.bin`（**独立 BIN**） | RAM `0x1FFF8000`，16 KB | text + data + bss ≤ 16 KB；无 UDS、无 CAN 协议栈 |
| App | `amboot/app`（独立工程，通过 `../aboot` 链接 `core/boot_manager.c`、`core/aboot_app.c`） | App 镜像（按槽位） | APP0 `0xC000` 起 | 按槽位大小；App 不包含刷写服务 |

- SBL 独立编译，独立生成 `.bin`；PBL 不内嵌 SBL 镜像。
- SBL 镜像由上位机经 PBL 的 `0x34`、`0x36`、`0x37` 下载到 `0x1FFF8000`，随后 PBL 执行 `0x31 FF01` 校验。
- 三份镜像各自维护链接脚本与启动文件，不共享链接清单。

### 0.4 源文件归属

| 归属 | PBL 链接 | SBL 链接 | 说明 |
|---|---|---|---|
| 启动决策 | `core/boot_main.c`（决策部分）、`core/app_table.c`、`core/boot_jump.c`、`core/boot_manager.c` | `core/boot_manager.c`（仅刷写模式所需部分） | SBL 不跳转、不选 App |
| UDS / ISO-TP | `protocol/uds_server.c`、`protocol/isotp.c`、`protocol/boot_protocol.c`、`protocol/flash_service.c`（PBL 侧） | 无 | SBL 不链接 `protocol/*` |
| SBL 镜像下载 | `core/sbl_loader.c` | 无 | |
| Flash 驱动 | 无 | `core/flash_engine.c`、`hal/pal/s32k144/hal_flash_s32k144.c`、`sbl/sbl_api.c` | PBL 不链接 |
| Flash 表 | 无 | `sbl/boot_table.c` | PBL 不链接，只通过 API 查询 |
| 持久化 | `core/boot_persist.c`（只读加载） | `core/boot_persist.c`（保存 / 擦除） | 同一源文件按 `ABOOT_TARGET_SBL` 裁剪 |
| 公共 | `core/crc32.c`、`include/*`、`hal/pal/s32k144`（时钟、引脚、CAN、时基、看门狗、系统） | `core/crc32.c`、`include/*` | |

> 当前代码尚未完全对齐本节：SBL 仍链接 `protocol/*`，`sbl/sbl_main.c` 仍运行 UDS。对齐改造见 `aboot/README.md` 的待办说明。

### 0.5 新增约束

| 编号 | 约束 |
|---|---|
| C9 | SBL 不含任何 UDS、ISO-TP 或 CAN 协议栈代码；对外只暴露 §9.2 函数表 |
| C10 | PBL 不含 Flash 驱动；所有擦除、编程、有效标记写入都经 SBL 函数表完成 |
| C11 | SBL 在 FTFC 命令期间屏蔽中断；PBL 的中断服务不得在擦写期间取指（SBL 在 RAM 执行即满足） |
| C12 | App 不实现刷写服务；App 只通过 `aboot_app_*` 接口与 PBL 交互 |

---

## 1. 分层架构（L0–L5）与依赖方向

```text
┌──────────────────────────────────────────────────────────────┐
│ L5  Application (App0 / App1 / App2 ...)                     │
│   - 启动并稳定运行 1 s 后调用 aboot_app_boot_confirm()       │
│   - 升级/0x11 复位时写 BootManager 后软复位（默认延迟 0x51）│
├──────────────────────────────────────────────────────────────┤
│ L4  Protocol Layer (protocol/)                               │
│   - ISO-TP (ISO 15765-2)：SF/FF/CF/FC，经典 CAN / 可选 FD     │
│   - UDS 服务：0x10/0x11/0x22/0x27/0x31/0x34/0x36/0x37/0x3E  │
│   - 会话、S3 超时、安全访问、下载暂存与刷写例程              │
│   - 仅在刷写模式激活（PBL 与 RAM SBL 各运行一份配置）        │
├──────────────────────────────────────────────────────────────┤
│ L3  Boot Core (core/) —— 平台无关                            │
│   - 正常启动决策、多 App 优先级选择、耗尽位图、失败计数      │
│   - BootManager 共享区读写（成对校验）                       │
│   - Range-checked Flash 引擎、SBL RAM 加载器、跳转契约       │
│   - 软件 CRC32、可选持久化镜像逻辑、App 侧集成辅助           │
├──────────────────────────────────────────────────────────────┤
│ L2  Platform Adaptation Layer (hal/pal/)                         │
│   - Sim PAL：内存模拟 Flash/RAM、CAN 队列、初始化计数器      │
│   - S32K144 PAL：寄存器实现、启动文件、链接脚本、Retention   │
│   - 平台专用头文件与寄存器宏只允许出现在本层                  │
├──────────────────────────────────────────────────────────────┤
│ L1  Hardware Abstraction Layer (hal/)                        │
│   - hal_flash_* / hal_system_* / hal_clock_* / hal_pinmux_*  │
│   - hal_comm_* / hal_time_* / hal_wdog_* / hal_irq_*         │
│   - hal_memory_* / hal_crc32                                 │
├──────────────────────────────────────────────────────────────┤
│ L0  MCU Hardware                                             │
└──────────────────────────────────────────────────────────────┘
```

**依赖方向**：`L5 → L4 → L3 → L2 → L1 → L0`。实现上：

- L3 核心通过 `hal/*.h` 声明的抽象接口访问硬件，不直接访问任何寄存器，也不 `#include` 平台芯片头文件（如 `S32K144.h`）。
- L1 是接口头文件集合；具体实现位于 L2（`hal/pal/sim/`、`hal/pal/s32k144/`），由构建时选择的平台宏决定链接哪一份。
- L4 只调用 L3 的 `flash_engine_*`、`sbl_loader_*`、`boot_mgr_*`、`boot_persist_*` 等接口与 L1 通信/时间接口。
- App 侧只需集成 `boot_manager`/`aboot_app` 与 HAL 实现（以及自己的链接脚本），不依赖协议层。
- 编译器扩展（`__attribute__`、内联汇编等）集中在 `include/aboot/compiler.h` 与 PAL 中，核心保持 GCC/Clang 可编译（这是相对严格 MISRA-C:2012 的显式偏差）。

---

## 2. 模块职责

| 层 | 模块/文件 | 职责 |
|---|---|---|
| L3 | `core/boot_main.c` | `boot_decide()` 纯决策：判断升级请求、选择候选、更新计数与当前 App；`boot_main()` 总入口；`boot_main_step()` 状态机；`boot_flash_mode_init()`/`boot_flash_mode_step()` 刷写入口；弱定义 `boot_protocol_init/poll` 便于无协议单元测试 |
| L3 | `core/boot_manager.c` | 定义 `.boot_mgr` 段中的 `g_boot_mgr`；成对读写（反码优先 + DMB）；结构体有效性与逐字段修复；升级请求/当前 App/尝试计数/待发 `0x51` 响应访问 |
| L3 | `core/app_table.c` | PBL 专用：静态 `g_app_table`（优先级顺序）；初始化校验（4 KB 对齐、范围、不与 PBL/持久化扇区重叠、槽位互不重叠）；签名与向量表校验；候选选择；RAM 耗尽位图 |
| L3/SBL | `sbl/boot_table.c` | SBL 专用：内嵌 `BootTable`，定义 SBL 允许擦写的 Flash 段；提供表有效性、条目查找和地址范围匹配；PBL 不链接该文件 |
| L3 | `core/boot_jump.c` | 再次校验 App 向量表（MSP/PC），关中断、写 VTOR、DMB/ISB、设 MSP、跳转；不初始化任何外设 |
| L3 | `core/flash_engine.c` | Flash 访问范围策略：只允许 App 槽位擦写，PBL 与持久化扇区保护；擦除扇区对齐；编程 8 字节对齐；校验/CRC 分块；`flash_engine_mark_app_valid()` 写有效短语 |
| L3 | `core/sbl_loader.c` | 接收 SBL 镜像到 SRAM_L 执行窗口；顺序写校验；CRC 与函数表头校验；校验后交由 SBL 函数表调用（不跳转） |
| L3 | `core/boot_persist.c` | 可选持久化镜像（默认关闭）：有效性校验、读到 RAM 镜像、从 RAM SBL 保存、擦除 |
| L3 | `core/crc32.c` | 软件按位 CRC32（IEEE 802.3 反射多项式 `0xEDB88320`），代码体积小、无查表 |
| L3 | `core/aboot_app.c` | App 侧 `aboot_app_boot_confirm()`（清零 `attempt_count`）、`aboot_app_request_upgrade()`（置升级请求并清除待发响应）与 `aboot_app_request_reset_to_boot()`（置升级请求并登记延迟 `0x51 <sub>`） |
| L4 | `protocol/isotp.c` | ISO 15765-2 传输层：单帧/首帧/连续帧/流控；接收非阻塞状态机；发送阻塞；经典 CAN 与 CAN-FD |
| L4 | `protocol/flash_service.c` | 下载会话状态：RequestDownload 参数、TransferData 8 字节短语暂存与补齐、完整性/CRC 校验、擦除与例程动作 |
| L4 | `protocol/uds_server.c` | UDS 服务分发、会话与安全状态、S3 定时、负响应/NRC 0x78、延迟动作（复位） |
| L1 | `hal/*.h` | Flash、系统控制、时钟、引脚、通信、时间、看门狗、中断、RAM、CRC 抽象接口 |
| L2 | `hal/pal/common/hal_crc_sw.c` | 软件 CRC HAL 默认实现（可被平台硬件 CRC 覆盖） |
| L2 | `hal/pal/sim/*` | 主机模拟：`g_flash[]`/`g_ram[]`、CAN 收发队列、时间可推进、控制转移 hook、外设初始化计数器（验证正常路径零初始化） |
| L2 | `hal/pal/s32k144/*` | S32K144 实现：FTFC Flash、CAN、时钟/引脚、Retention、启动文件、PBL/SBL/App 链接脚本 |
| L2 | `pbl/`、`sbl/` | PBL 启动/链接入口；SBL 入口与链接脚本（固定链接到 `0x1FFF8000`） |
| App | `amboot/app`（独立工程） | App 参考实现：1 s 后确认启动、请求升级后复位；不含刷写服务 |
| 测试 | `tests/` | 主机模拟测试，覆盖 BootManager、App 选择、零外设路径、Flash 保护、SBL、ISO-TP/UDS |

---

## 3. 内存布局与链接契约

### 3.1 Flash 布局（S32K144 参考配置）

| 区域 | 起始地址 | 大小 | 说明 |
|---|---|---|---|
| PBL | `0x00000000` | 48 KB（`0xC000`） | 含初始向量表；复位向量指向 PBL 入口；首个 4 KB 扇区永不被运行期擦除 |
| APP0 | `0x0000C000` | 160 KB（`0x28000`） | 优先级最高；4 KB 对齐 |
| APP1 | `0x00034000` | 160 KB（`0x28000`） | 次优先级 |
| APP2 | `0x0005C000` | 140 KB（`0x23000`） | 最低优先级 |
| 持久化扇区（可选） | `0x0007F000` | 4 KB（`0x1000`） | 仅当 `ABOOT_PERSIST_ENABLED=1` 时使用，归属 `boot_persist.c` |
| P-Flash 末尾 | `0x00080000` | — | 512 KB 总容量 |

约束：

- 每个 App 槽位起止地址均按 Flash 扇区大小（S32K144 为 4 KB）对齐。
- 槽位必须位于 PBL 之后、完全落在 Flash 范围内、不得跨越或重叠持久化扇区、彼此不得重叠。
- App 固件末尾 `slot_end - 4` 必须为有效魔法 `0x55AA55AA`；槽位大小至少覆盖向量表和签名位置。

### 3.2 RAM 布局

| 区域 | 地址（S32K144） | 大小 | 属性 |
|---|---|---|---|
| BootManager 共享区 | `0x20000000`（SRAM_U 头部） | 64 B | `.boot_mgr` `NOLOAD`；PBL 与 App 双方链接脚本共同保留，复位后 SRAM_U 保留 |
| SBL 执行区 | `0x1FFF8000`（SRAM_L 内） | 16 KB（`0x4000`） | 仅刷写模式使用；PBL 通过 UDS 接收写入后调用 SBL，SBL 不被跳转接管 |
| SRAM_L 其余 | `0x1FFFC000`–`0x1FFFFFFF` | 16 KB | PBL/App 可用；SBL 不用区域不得覆盖 |
| SRAM_U 其余 | `0x20000040`–`0x20007FFF` | — | PBL/App 栈、堆、通信缓冲；栈顶 `0x20008000` |
| SRAM_L 整体 | `0x1FFF8000` | 32 KB | `ABOOT_RAM_L_BASE/SIZE` |
| SRAM_U 整体 | `0x20000000` | 32 KB | `ABOOT_RAM_U_BASE/SIZE` |

> S32K144 配置把 SRAM_L 与 SRAM_U 作为两个独立 RAM 区域声明（`ABOOT_RAM_REGION_COUNT = 2U`），PAL 的 `hal_ram_range_valid()` 需分别校验，不得依赖两区在地址上相邻。

### 3.3 链接脚本契约

PBL 与每个 App 的链接脚本**必须**同时满足：

1. **共享区保留**：声明相同的 `BOOT_MGR` 内存区域（ORIGIN `0x20000000`，LENGTH `64`），并把 `g_boot_mgr` 放入 `NOLOAD` 的 `.boot_mgr` 段；该区域必须从 `.bss`、`.data`、栈和堆中排除，且 PBL 与 App 都不对其进行启动清零。
2. **各自 Flash 起点**：PBL 的 `FLASH ORIGIN = ABOOT_PBL_BASE (0x00000000)`；App N 的 `FLASH ORIGIN = APP_N_BASE`（如 `0xC000`/`0x34000`/`0x5C000`）。
3. **启动文件 VTOR 约定**：
   - PBL 启动文件**不得改写 `SCB->VTOR`**，也不得在清零后不恢复；复位默认 VTOR=0 即 PBL 向量表基址。
   - App 启动文件应把 `SCB->VTOR` 设置为自身槽位基址 `APP_N_BASE`，随后执行 `DSB/ISB`，确保中断向量跳转到 App 自己的向量表。
   - 跳转方 `boot_jump_to_app()` 在跳转前也会写 `VTOR = app_base`；App 启动代码再次设为同一值，作为防御。
4. **SBL 链接**：SBL 链接地址固定为 `ABOOT_SBL_BASE`（S32K144 为 `0x1FFF8000`），镜像起始为 SBL 函数表头（§9.2）；PBL 校验后以函数指针调用，不修改 VTOR。
5. **极简 PBL 启动**：`SystemInit()` 置空或仅做 FPU 使能与必要 RAM 初始化；**禁止**配置 SCG/PCC/PORT/WDOG、使能 NVIC 中断或打开外设时钟，保证 C2。
6. **栈顶**：PBL/App 栈顶统一落在 `0x20008000`（SRAM_U 末尾，向下增长），避免侵入 `0x20000000` 起始的 BootManager 保留区。

---

## 4. BootManager 共享区

### 4.1 结构与字段

`BootManager_t` 固定 64 字节（`ABOOT_BOOT_MGR_SIZE = 64`），通过 `__attribute__((section(".boot_mgr"), used))` 定义 `g_boot_mgr`：

| 偏移 | 字段 | 说明 |
|---|---|---|
| `0x00` | `struct_magic` / `struct_magic_inv` | 结构有效标志，魔数 `0xA5A55A5A`；最后发布 |
| `0x08` | `upgrade_request` / `upgrade_request_inv` | 升级请求：`ABOOT_BOOT_REQ_NONE (0x0)` 或 `ABOOT_BOOT_REQ_UPGRADE (0x5A5AA5A5)` |
| `0x10` | `active_app_index` / `active_app_index_inv` | 当前尝试的 App 索引；无效值 `ABOOT_BOOT_MGR_INVALID_APP (0xFFFFFFFF)` |
| `0x18` | `attempt_count` / `attempt_count_inv` | 唯一失败计数，范围 `0..3` |
| `0x20` | `reset_response` / `reset_response_inv` | 复位进入刷写模式后由 PBL 补发的 `0x11` 正响应子功能：`ABOOT_BOOT_RESET_RSP_NONE (0)` / `HARD (1)` / `KEY_OFF_ON (2)` / `SOFT (3)`；无待发响应为 `NONE` |
| `0x28` | `reserved[6]` | 填充至 64 字节，防止结构体尺寸漂移 |

魔数选用高熵交替位，避开 `0x00000000`、`0xFFFFFFFF`、`0xDEADBEEF` 等常见填值。

### 4.2 成对读写顺序

每个控制字段以 `(value, ~value)` 成对存储，读校验条件：

```text
(value ^ inverse) == 0xFFFFFFFF
```

写入顺序（`boot_mgr_write_pair()`）：

```text
1. *inv = ~value;
2. DMB (hal_dmb());
3. *field = value;
4. DMB (hal_dmb());
```

**先写反码、再屏障、最后写原值、再屏障**。若写入过程中掉电或发生撕裂写，读者观察到原值与反码不匹配即拒绝该字段。读取顺序为读原值 → DMB → 读反码 → DMB → 校验异或；校验失败返回 `false`，不输出被污染的值。

### 4.3 初始化与修复逻辑

- `boot_mgr_init()`：写入默认值（`upgrade_request = NONE`、`active_app_index = INVALID`、`attempt_count = 0`、`reset_response = NONE`、清零 `reserved`），**最后**写入并发布 `struct_magic/struct_magic_inv`。只有结构魔数有效才认为整个结构已初始化，避免读到初始化一半的内容。
- `boot_mgr_init_if_needed()`：
  - 若 `boot_mgr_is_valid()` 为假（魔数对无效或原/反码不匹配），调用 `boot_mgr_init()` 全量重建。
  - 若结构有效，则逐字段修复：
    - 某字段原/反码不匹配 → 写回该字段安全默认值；
    - `upgrade_request` 为 `NONE`/`UPGRADE` 之外的未知值 → 重置为 `NONE`；
    - `active_app_index` 不是 `INVALID` 且 `>= ABOOT_APP_COUNT` → 重置为 `INVALID`；
    - `attempt_count > ABOOT_BOOT_MAX_ATTEMPTS (3)` → 重置为 `0`；
    - `reset_response` 不属于 `NONE/HARD/KEY_OFF_ON/SOFT`，或 `upgrade_request` 不是 `UPGRADE`（待发响应只对进入刷写模式有意义）→ 重置为 `NONE`。
  - 任何不满足约束的字段都不被信任，只做定点修复，不触碰其他有效字段。
- `boot_mgr_clear_upgrade_request()` 同时清除 `reset_response`，避免残留的 `0x51` 在后续无关的刷写模式启动时被误发。
- **`0x51 <sub>` 响应归属**：App 收到 `0x11 0x01`/`0x11 0x03` 后先复位；默认将子功能写入 `reset_response` 再置 `upgrade_request = UPGRADE`，PBL 进入刷写模式完成初始化后由 `uds_server_init()` 发送一次 `[0x51, sub]` 并清除字段。若 App 配置为自行发送正响应，则只置 `upgrade_request` 而不写 `reset_response`；`0x31 01 00 80` JumpToBoot 同样不产生待发 `0x51`。

### 4.4 单字段失败计数（C5）

- 仅使用 `attempt_count` 一个字段表达启动失败状态，不引入额外的“是否启动成功”布尔标志。
- 正常跳转 App 前：`attempt_count = old + 1`（写入 `attempt_count` 与 `attempt_count_inv`），随后写入 `active_app_index`。
- App 稳定运行 1 s 后调用 `aboot_app_boot_confirm()` → `attempt_count = 0`。
- 若 1 s 内发生 HardFault/看门狗复位/掉电，计数保持递增；下次 PBL 启动累计。
- 达到 `ABOOT_BOOT_MAX_ATTEMPTS = 3` 后，PBL 将当前槽位标记为耗尽并切换下一候选；无候选时进入刷写模式。

---

### 4.5 SBL BootTable（SBL 内嵌刷写段表）

SBL 自带 `BootTable_t`（`include/aboot/boot_table.h`，数据在 `sbl/boot_table.c`）：

```c
typedef struct {
    uint32_t base_addr;      /* 刷写段起始，4 KB 对齐 */
    uint32_t size;           /* 刷写段大小，4 KB 对齐 */
    uint32_t valid_magic;    /* 段末尾有效魔法 */
    uint32_t enabled;        /* 1 = 允许 SBL 擦写 */
} BootTableEntry_t;

typedef struct {
    uint32_t magic;          /* 0x42543031 ("BT01") */
    uint32_t version;        /* 1 */
    uint32_t entry_count;    /* <= 8 */
    uint32_t reserved;
    BootTableEntry_t entries[ABOOT_BOOT_TABLE_MAX_ENTRIES];
} BootTable_t;
```

- **职责边界**：PBL 的 `flash_service` 对 `0x34`、`0x31` 目标的校验经 SBL `table_query()` 函数完成；`boot_table_*()` 与 `flash_engine` 的范围检查只在 SBL 内部使用。
- **PBL 无关**：PBL 不链接 `sbl/boot_table.c`、不解析 BootTable；PBL 只接收 SBL 到固定 RAM 窗口并校验 API 头后调用。后续调整刷写段/分区时，仅修改 SBL BootTable 并重新编译 SBL，无需修改 PBL 代码或镜像。
- **启动候选表分离**：PBL 的 `app_table.c` 仅负责正常启动时选择可启动 App 候选，不参与 SBL 的刷写范围决策；如同时调整 PBL 可启动 App 槽位，则同步更新其启动描述配置和 App 链接脚本。
- **表校验**：`boot_table_is_valid()` 校验魔数、版本、条目数、4 KB 对齐、Flash 范围、PBL 末尾与持久化扇区保护、条目互不重叠；非法配置拒绝擦写。

---

## 5. App 描述符表与候选选择

### 5.1 描述符表

`AppDescriptor_t` 定义于 `include/aboot/app_table.h`：

```c
typedef struct {
    uint32_t base_addr;      /* 向量表起始地址，4 KB 对齐 */
    uint32_t size;           /* 槽位大小，4 KB 对齐 */
    uint32_t valid_magic;    /* 固定 0x55AA55AA */
    uint32_t enabled;        /* 1 = 允许尝试 */
} AppDescriptor_t;
```

`core/app_table.c` 依据 `aboot_config_<platform>.h` 中的宏生成按优先级排序的静态表 `g_app_table[]`（索引 0 优先级最高，S32K144 配置为 APP0/APP1/APP2 三个槽位，最大 `ABOOT_MAX_APPS = 8`）。

`app_table_init()` 在首次使用时校验：

- `ABOOT_APP_COUNT >= 1` 且 `<= ABOOT_MAX_APPS`；
- 每个 enabled 槽位的 `valid_magic == ABOOT_APP_VALID_MAGIC (0x55AA55AA)`；
- `base_addr`、`size` 均为 Flash 扇区大小整数倍且非零；位于 Flash 范围内、起始地址不小于 PBL 末尾；
- 不与持久化扇区重叠；enabled 槽位彼此不重叠。
- 校验失败时 `boot_decide()` 直接进入刷写模式，不跳转任何 App。

### 5.2 有效性校验

一个槽位成为候选需同时满足：

1. **使能**：`enabled != 0`；
2. **签名有效** `app_signature_valid(index)`：读取 `base_addr + size - 4` 处 4 字节是否等于 `0x55AA55AA`；
3. **向量表有效** `app_vector_valid(index)`：读取槽位起始 8 字节：
   - `msp >= 4` 且 8 字节对齐；`msp - 4` 的 4 字节范围落在合法 RAM 区域（`hal_ram_range_valid`）；
   - 复位 PC 最低位为 1（Thumb 状态）；
   - `pc & ~1` 落在 `[slot_base, slot_end)` 内；
4. **未耗尽**：本次上电周期内 `g_exhausted[index] == 0`。

### 5.3 耗尽位图与选择流程

`core/app_table.c` 维护 RAM 位图 `g_exhausted[ABOOT_APP_COUNT]`（仅本次上电有效，复位清零），用于记住已判定失败的槽位：

```text
app_select_candidate(index, attempt_count):
    active = boot_mgr_get_active_app()
    stored = boot_mgr_get_attempt_count()
    for i in 0 .. ABOOT_APP_COUNT-1:          # 按优先级从高到低
        if !enabled[i]: continue
        if g_exhausted[i]: continue
        if !app_signature_valid(i): continue
        if !app_vector_valid(i): continue
        index = i
        if active valid && active == i && count valid:
            attempt_count = stored
        else:
            attempt_count = 0                 # 切换候选重新计数
        return i
    return -1                                  # 无候选

boot_decide():
    if upgrade_request valid && == UPGRADE: return FLASH
    loop:
        selected = app_select_candidate(&idx, &cnt)
        if selected < 0: return FLASH
        if cnt >= 3:
            app_mark_exhausted(idx)
            continue                           # 尝试下一候选
        boot_mgr_set_attempt_count(cnt + 1)
        boot_mgr_set_active_app(idx)
        *app_index = idx
        return JUMP
```

要点：

- 描述符表**按优先级排列**，索引越小优先级越高。
- 只有“当前候选正是 `active_app_index` 指向的槽位”时才继承历史 `attempt_count`；切换到其他候选时计数从 0 开始，并在跳转前加 1。
- `attempt_count >= 3` 时标记耗尽并继续循环，而不是直接进入刷写模式，从而支持多 App 回退（C7）。
- 耗尽位图存于 RAM，不写 Flash；持久化扇区只镜像 `active_app_index` 与 `attempt_count`（可选）。

---

## 6. 正常启动决策与跳转（零外设路径）

### 6.1 `boot_main()` 流程

```text
boot_main()
  │
  ├─ if !boot_mgr_is_valid():  if ABOOT_PERSIST_ENABLED: boot_persist_load()
  ├─ boot_mgr_init_if_needed(); hal_retention_prepare()
  │
  └─ for (;;) {                                          # 1 ms 主循环
        boot_main_step();                                # 状态机，一次一个 tick
        delay 1 ms:  WINDOW → hal_busy_delay_ms(1)（DWT 忙等，无外设）
                     FLASH  → hal_time_delay_ms(1)
     }

boot_main_step()
  ├─ WINDOW（tick 1..ABOOT_BOOT_WINDOW_MS，默认 20）
  │     upgrade_request == UPGRADE ─────────────────────► FLASH（不计次数）
  │     每 tick 计数，不做决策
  ├─ WINDOW 结束后执行一次 boot_decide()
  │     ├─ app_table_init() 失败 / 无候选 ─────────────► FLASH
  │     └─ 选中候选：attempt_count+1, active_app_index ─► boot_jump_to_app()（不返回）；失败 ─► FLASH
  └─ FLASH：首次进入调用 boot_flash_mode_init()（唯一外设初始化点）；
            uds_server_init() 若发现 BootManager 有待发 reset_response，
            发送一次 0x51 <sub> 并清除；之后每 tick 调用
            boot_flash_mode_step()（喂狗 + 协议轮询）
```

### 6.2 正常路径允许的操作

阶段 1（判断与跳转）**只允许**：

- 读写 RAM 中的 BootManager；
- 只读 Flash（读取 App 向量表、签名、可选持久化镜像）；
- 写 BootManager（成对字段）；调用 `hal_dmb()`/`hal_isb()`（内存屏障实现）；
- 写内核寄存器：屏蔽 IRQ、设置 `SCB->VTOR`、设置 MSP、跳转分支（`hal_disable_irq`、`hal_set_vtor`、`hal_set_msp`、`hal_branch_to`）；
- `hal_retention_prepare()`：仅配置复位后 SRAM 保留控制位，不初始化时钟/通信/看门狗等外设；
- 可选 `boot_persist_load()`（仅当启用持久化且 RAM BootManager 无效时读取 Flash 并重建 RAM 镜像）。

**禁止**在阶段 1 出现：`PCC->PCCn` 时钟门控、`SCG` 时钟源切换、`PORT->PCR` 引脚复用、FlexCAN/LPUART/LPSPI 等外设初始化、`NVIC_EnableIRQ`、WDOG 启动/配置/喂狗。主机模拟测试通过统计 `sim_get_clock_init_count()`、`sim_get_pinmux_init_count()`、`sim_get_comm_init_count()`、`sim_get_wdog_init_count()`、`sim_get_irq_init_count()`、`sim_get_time_init_count()` 在正常跳转路径均保持 0 来验证该约束。

### 6.3 跳转契约

`core/boot_jump.c` 的 `boot_jump_to_app(app_index)`：

1. 再次读取并校验槽位向量表：MSP 8 字节对齐且指向合法 RAM；PC 为 Thumb 地址且位于该槽位范围。
2. `hal_disable_irq()` 屏蔽中断。
3. `hal_set_vtor(desc->base_addr)` 设置 App 向量表基址。
4. `hal_dmb(); hal_isb();` 保证 VTOR 生效。
5. `hal_set_msp(msp)` 切换到 App 栈。
6. `hal_branch_to(pc)` 跳转到 App 复位入口（不返回）。

跳转前不初始化、也不“关闭”任何外设时钟，因为 PBL 正常路径从未打开任何外设时钟。若向量表校验失败则返回负值，`boot_main()` 落入刷写模式等待修复。

### 6.4 Retention 准备

`hal_retention_prepare()` 在正常路径中也可安全调用。S32K144 实现只操作 `SIM->CHIPCTL` 的 SRAM 保留控制位：在软复位前清零 `SRAMU_RETEN`（bit20），使复位后 SRAM_U 内容保留，从而 BootManager 在 `0x20000000` 的字段跨软复位有效（具体语义以 S32K144 参考手册为准）。该函数不触碰任何其他外设寄存器。

---

## 7. 刷写模式初始化（集中点，C3）

只有进入阶段 2 才执行外设初始化，且全部集中在 `boot_flash_mode_init()`，顺序如下：

| 顺序 | 调用 | 职责 |
|---|---|---|
| 1 | `hal_clock_init()` | 切换/确认 Flash 模式时钟树（S32K144 默认 SIRC 8 MHz） |
| 2 | `hal_pinmux_init()` | 配置通信引脚复用（CAN：PTE4/PTE5 ALT5；按需配置收发器控制引脚） |
| 3 | `hal_time_init()` | 启动毫秒时基（P2/S3/ISO-TP 超时与延迟） |
| 4 | `hal_irq_init()` | 中断控制器配置（轮询实现可为空） |
| 5 | `hal_comm_init()` | 初始化 CAN（经典 500 kbps；可选 CAN-FD）等诊断传输 |
| 6 | `hal_wdog_init()` | 按需启动/配置看门狗（由 `ABOOT_WDOG_ENABLE` 控制；默认仅保持不启用并安全喂狗） |
| 7 | `hal_flash_init()` | 初始化 Flash 控制器/驱动，为协议层后续擦写做准备 |

随后由状态机进入 FLASH 状态：`boot_flash_mode_init()` 中调用 `boot_protocol_init()`，之后每 tick 执行 `boot_flash_mode_step()`（喂狗 `hal_wdog_feed()` 并执行 `boot_protocol_poll()`）。任何新增外设访问必须放在该初始化点之后；禁止在阶段 1 引入外设依赖。

---

## 8. Flash 引擎与范围策略

> 归属：`flash_engine` 仅编译进 SBL；PBL 不含 Flash 引擎（§0.4）。PBL 通过 SBL 函数表使用这些能力。

`core/flash_engine.c` 是所有擦写请求的统一入口，策略如下：

| 规则 | 说明 |
|---|---|
| 只允许 App 槽位可写 | 擦除/编程范围必须完全位于 Flash 内，且必须完整落入 SBL `BootTable` 中某个 enabled 段；`BootTable` 本身校验不覆盖 PBL 区域（`ABOOT_PBL_BASE .. PBL_BASE+PBL_SIZE`）与持久化扇区（`ABOOT_PERSIST_ADDR .. +ABOOT_PERSIST_SIZE`） |
| PBL 保护 | PBL 代码与向量表永远不会被 `flash_engine` 擦写 |
| 持久化扇区保护 | 普通刷写引擎不写持久化扇区；只有 `boot_persist.c` 在 RAM SBL 中经专用路径访问 |
| 读操作 | 允许读取整个 Flash 范围（用于签名/向量校验、CRC、校验） |
| 擦除扇区对齐 | `flash_engine_erase()` 将起始地址向下、结束地址向上对齐到 `hal_flash_info()->sector_size`（S32K144 为 4 KB），并对完整对齐范围重新做可写检查后调用 `hal_flash_erase()` |
| 编程 8 字节对齐 | `flash_engine_program()` 要求地址与长度满足 `write_align = 8` 字节对齐（整短语编程）；上层 `0x36` 负责把不足 8 字节的尾部补齐 |
| 校验与 CRC | `flash_engine_verify()`/`flash_engine_crc()` 以 256 字节分块读取/比对/累加 CRC32 |
| 标记有效 | `flash_engine_mark_app_valid(index)` 在 `slot_end - 8` 处写入 8 字节短语 `{0xFFFFFFFF, 0x55AA55AA}`（低地址字为保持擦除态的 `0xFFFFFFFF`，高地址字 `slot_end - 4` 为有效魔法），保证 8 字节对齐并以短语级原子编程 |
| 槽位擦除 | `flash_engine_erase_app(index)` 按 SBL `BootTable` 条目擦除整个段 |

说明：`mark_app_valid` 写入的短语位于槽位末尾 8 字节；`app_signature_valid()` 读取的 `slot_end - 4` 正好对应短语第二个字，因此只有完整写入后才变为有效。若写入前该位置为擦除态 `0xFFFFFFFF`，第一个字保持 `0xFFFFFFFF` 不产生额外翻转。

---

## 9. SBL 下载与调用（RAM SBL）

SBL 是运行在 SRAM_L `0x1FFF8000`、最大 16 KB 的 Flash 服务例程。PBL 通过 UDS 把 SBL 镜像直接写入 RAM（不经过 Flash 暂存），校验后以函数表**调用** SBL；SBL 不被跳转接管，PBL 在 SBL 返回后继续处理 UDS 请求。

### 9.1 下载与校验序列

`core/sbl_loader.c` 状态机：`SBL_LOADER_IDLE → SBL_LOADER_RECEIVING → SBL_LOADER_READY → SBL_LOADER_LOADED`。与旧设计的区别：完成后只做校验，不跳转。

1. `0x34`（目标 `0x1FFF8000`）→ `sbl_loader_begin(size)`：`8 <= size <= ABOOT_SBL_SIZE (16 KB)`，记录 base 与 CRC 初值，状态置为 `RECEIVING`。
2. 每个 `0x36` → `sbl_loader_write(offset, data, len)`：严格顺序（`offset == received`），写 SRAM_L，累加 CRC32，收满后置 `READY`。
3. `0x37` 与 `0x31 FF01` → `sbl_loader_validate(expected_crc, has_crc)`：
   - 状态为 `READY`，`received == size`；可选 CRC 一致；
   - 读取 §9.2 的函数表头：`magic == ABOOT_SBL_API_MAGIC`、`version == ABOOT_SBL_API_VERSION`、`image_size` 与下载长度一致；各函数指针位于 `[ABOOT_SBL_BASE, ABOOT_SBL_BASE + size)` 且为 Thumb 地址；
   - 通过 → 状态 `LOADED`（SBL 可调用）；失败 → 负响应，可重新下载；`sbl_loader_abort()` 回到 IDLE。
4. 校验通过后**不跳转**。PBL 经 `sbl_loader_api()` 使用函数表：首次使用时惰性调用一次 `init()`，之后 PBL 的 App 段擦除/编程/有效标记（0x34/0x36/0x31 FF01）全部经 `sbl_api_t` 完成；`0x34` 的地址校验调用 `table_query()`，且只接受段起始地址。

### 9.2 SBL 函数表（调用接口）

SBL 镜像起始为函数表（`.sbl_api` 段，链接到 `0x1FFF8000`）。头部为 magic、version、image_size，其后为函数指针：

```c
typedef struct {
    uint32_t magic;          /* ABOOT_SBL_API_MAGIC = 0x53424C31 ('SBL1') */
    uint32_t version;        /* ABOOT_SBL_API_VERSION = 1 */
    uint32_t image_size;     /* SBL 镜像字节数（须与 PBL 下载长度一致） */
    uint32_t reserved;
    /* 函数指针，返回 sbl_status_t（0 = 成功，负值 = 错误） */
    int32_t (*init)(void);                                         /* PBL 校验后调用一次：清 .bss，初始化 Flash 驱动 */
    int32_t (*erase_segment)(uint32_t seg_index);                  /* 按 BootTable 段擦除 */
    int32_t (*program_phrase)(uint32_t addr, const uint8_t *data8);/* 编程 8 字节短语 */
    int32_t (*table_query)(uint32_t addr, uint32_t len);           /* 返回段索引（>=0）或负错误 */
    int32_t (*mark_app_valid)(uint32_t seg_index);                 /* 写 0x55AA55AA 有效标记 */
    int32_t (*persist_save)(void);                                 /* 可选：保存持久化镜像，未启用为 NULL */
    int32_t (*persist_erase)(void);                                /* 可选：清除持久化镜像，未启用为 NULL */
} sbl_api_t;
```

- **调用约定**：PBL 调用后，SBL 内部完成 FTFC 命令（屏蔽中断、等待 CCIF、检查 FSTAT 错误位、恢复中断）；返回后 PBL 继续处理。
- **错误码**：`SBL_OK = 0`；`SBL_ERR_RANGE`（越界或非法段）；`SBL_ERR_ALIGN`（未对齐）；`SBL_ERR_PROTECTED`（PBL 或持久化扇区）；`SBL_ERR_FLASH`（FTFC 错误或超时）；`SBL_ERR_VERIFY`（回读不一致）。PBL 将错误映射为 UDS NRC（§11.5、§12）。
- **BootManager**：SBL 不访问 BootManager。清 `upgrade_request`、清 `attempt_count` 由 PBL 完成。
- SBL 不得调用 PBL 的任何函数。

### 9.3 SBL 的执行约束

- 只在 PBL 调用期间执行；SBL 镜像自带的只读数据（如 BootTable）位于 RAM 中，SBL 执行期间不取 P-Flash 指令或常量。
- SBL 不初始化 CAN，也不改动时钟；Flash 驱动所需的时钟与 FTFC 访问条件由 PBL 的刷写模式初始化完成（C3）。
- `table_query()` 的结果是 App 下载与擦除的唯一依据；PBL 的 `app_table` 只用于启动候选选择，二者互不替代。
- 修改刷写段布局只需修改 SBL 的 BootTable 并重编 SBL（其 `.bin` 随之更新），PBL 无需改动。

---

## 10. 可选 Flash 持久化镜像

默认设计只依赖 SRAM_U 保留区跨软复位保存 BootManager，**不写 Flash**。若需覆盖掉电复位/断电重启场景，可启用 `ABOOT_PERSIST_ENABLED = 1`（默认 0），使用 P-Flash 末尾 4 KB 扇区（`0x0007F000`，可配置）：

```c
typedef struct {
    uint32_t magic;                 /* 0x7E7E8181 */
    uint32_t magic_inv;             /* ~magic */
    uint32_t active_app_index;      /* 成对值 */
    uint32_t active_app_index_inv;
    uint32_t attempt_count;         /* 成对值 */
    uint32_t attempt_count_inv;
    uint8_t  pad[8];
} BootPersist_t;
```

规则：

- `boot_persist_is_valid()` 校验魔数对、两个字段的原/反码对，并检查索引/计数在合法范围（`active` 为有效索引 `< ABOOT_APP_COUNT` 或 `ABOOT_BOOT_MGR_INVALID_APP`、`attempt <= 3`）。
- `boot_persist_load()` 仅在 `boot_main()` 发现 RAM BootManager 无效时调用：先 `boot_mgr_init()`，再恢复 `active_app_index`、`attempt_count`，并清除 `upgrade_request`。
- `boot_persist_save()` 擦除并编程持久化扇区镜像；由 SBL 实现，**只通过 SBL 函数表调用**（PBL 在 `0x11` 复位前请求保存），绝不在 PBL 正常路径或 App 中直接执行。
- `boot_persist_erase()` 为 SBL 函数，仅在需要重新同步或清除时由 PBL 请求。
- App 只清 RAM 中的 `attempt_count`；Flash 镜像的同步推迟到下次 PBL 启动（读取）或 SBL 保存时执行。禁止 App 直接擦写持久化扇区。
- 启用持久化时必须确保所有 App 槽位不与 `0x0007F000` 重叠；`app_table_init()` 会校验。

---

## 11. 通信与 UDS / ISO-TP 架构

### 11.1 ISO-TP 传输层

`protocol/isotp.c` 实现 ISO 15765-2：

- 通道参数：`rx_id` / `tx_id`、`extended`、`fd`；默认 `ABOOT_CAN_REQUEST_ID = 0x682`、`ABOOT_CAN_RESPONSE_ID = 0x602`（11 位标准帧，取自 `include/aboot/aboot_config.h`）。
- 帧类型：SF（单帧）、FF（首帧）、CF（连续帧）、FC（流控：CTS/WT/OVERFLOW）。
- 经典 CAN（`ABOOT_CAN_FD_ENABLED = 0`）：8 字节帧，SF 最多 7 字节，FF 长度 12 位（首帧最多 6 字节），CF 最多 7 字节，填充 `0x00`。
- 可选 CAN-FD（`ABOOT_CAN_FD_ENABLED = 1` 且通道 `fd = true`）：64 字节帧，SF 最多 62 字节、FF 多字节长度字段（首帧最多 59 字节）、CF 最多 63 字节，填充 `0xCC`；ISO-TP 通道按 `fd` 标志区分。`hal_comm_frame_t` 同时携带 `extended` 与 `fd`。ISO-TP 层与主机模拟支持 FD；S32K144 PAL 当前仅实现经典 CAN，启用 FD 需扩展 PAL。
- 接收为 `isotp_poll()` 驱动的非阻塞状态机，`ABOOT_TP_BUFFER_SIZE` 默认 4096；连续帧序号校验、N_Cr 1000 ms 超时复位、SN 错误即复位；缓冲区不足时回送 Overflow FC。
- 发送为阻塞流程：发送 FF → 等待 FC（1000 ms）→ 按块大小发送 CF → 必要时等待下一个 FC；`st_min` 非零时以 1 ms 延迟节流。Bootloader 发送响应期间无其他任务，阻塞实现简单且确定。
- HAL 通信接口以帧为单位（`hal_comm_frame_t`：`id`、`dlc`、`extended`、`fd`、`data[64]`），便于 CAN 标识符/DLC 传递；UART 等字节流可通过单一虚拟 ID 适配。

### 11.2 UDS 服务与会话/安全规则

UDS 服务端只在 PBL 中实现（C9）；SBL 不链接任何 UDS 代码。S32K144 参考 CAN 速率 500 kbps。

| 服务 | SID | 会话要求 | 安全要求 | 行为摘要 |
|---|---|---|---|---|
| DiagnosticSessionControl | `0x10` | 所有会话 | 否 | 切换默认/编程会话；会话切换会复位安全状态（默认锁定） |
| ECUReset | `0x11` | 编程会话 | 安全等级 1 | 子功能 `0x01` 硬复位、`0x02` 钥匙关-开、`0x03` 软复位；先发正响应，再执行延迟复位 |
| ReadDataByIdentifier | `0x22` | 读取类服务（不改变会话/安全状态） | 否 | 读取 DID：`F180`、`F186`、`F189`、`F190`、`F195`（版本/序列/硬件/软件等标识类数据） |
| SecurityAccess | `0x27` | **仅编程会话** | — | 占位算法：请求种子返回 `0x12345678`；发送 Key 须等于 `seed ^ 0xA5A55A5A` 才解锁安全等级 1；生产前必须替换 |
| RoutineControl | `0x31` | 编程会话 | 安全等级 1 | 例程 `FF00`/`FF01`/`FF02`，见 11.3；正响应 `[0x71, sub, ridHi, ridLo, 0x00]` |
| RequestDownload | `0x34` | 编程会话 | 安全等级 1 | PBL 接受两类目标：SBL RAM 窗口 `0x1FFF8000`（直接写 RAM）与 App 槽位（先经 SBL `table_query()` 校验，默认经 SBL 自动擦除）；长操作先发 NRC `0x78` |
| TransferData | `0x36` | 编程会话 | 安全等级 1 | 暂存数据，满 8 字节短语写入 Flash；最后不足 8 字节以 `0xFF` 补齐后写入；校验块序号 |
| RequestTransferExit | `0x37` | 编程会话 | 安全等级 1 | 要求全部字节已接收；可选要求 4 字节大端 CRC（默认关闭） |
| TesterPresent | `0x3E` | 所有会话 | 否 | 保持当前会话，重启 S3 定时器；子功能 `0x00`（抑制正响应可兼容） |

补充规则：

- **S3 超时**：`ABOOT_UDS_S3_TIMEOUT_MS = 5000 ms`。超时后自动回到默认会话、锁定安全访问（等级 1 失效）、中止进行中的下载并清空暂存缓冲；`0x3E` 重启 S3 计时。任何有效诊断请求通常也会刷新会话定时器。
- **安全访问**：`0x27` 只在编程会话可用，其他会话返回会话不允许/条件错误负响应；安全等级 1 未解锁时访问受限服务返回 `securityAccessDenied (0x33)`。占位种子/密钥仅用于联调，`ABOOT_SECURITY_SEED` 与 `ABOOT_SECURITY_KEY_MASK` 可按项目替换，生产版本应实现随机种子与真正的 Seed/Key 算法。
- **下载目标**：PBL 的 `0x34` 接受两类目标。(a) SBL RAM 窗口 `ABOOT_SBL_BASE (0x1FFF8000)`，大小 `8..16 KB`，数据经 `sbl_loader_*` 直接写入 SRAM_L，此时不需要 SBL 已加载；(b) App 槽位，地址必须是 SBL `table_query()` 判定的 enabled 段起始，长度不超过段大小，且 SBL 已处于 `LOADED` 状态，否则返回 NRC `0x22`。
- **自动擦除**：`ABOOT_AUTO_ERASE_ON_DOWNLOAD` 默认 `1`；PBL 接受 App 下载请求时经 SBL `erase_segment()` 擦除目标段。可置 0 改用 `0x31 FF00` 显式擦除（PBL 调用 SBL 执行）。
- **长操作响应**：执行耗时擦除/校验前，先发送负响应 `0x7F <sid> 0x78`（requestCorrectlyReceived-ResponsePending），完成后再发正响应或最终负响应。适用场景包括：`0x34` 自动擦除、`0x31 FF00`、`0x31 FF02`。
- **`0x34` 正响应格式**：`[0x74, LFI, maxBlock(4B)]`；`LFI = 0x20` 表示其后为 4 字节最大块长度，`maxBlock = 0x0402`（1026 字节 = 1024 字节数据 + 2 字节 `0x36` 请求头 SID + 块序号），与 `ABOOT_UDS_MAX_BLOCK_LENGTH = 1024` 对应。
- **`0x36` 暂存与对齐**：协议层缓存 `TransferData` 数据，凑满 8 字节（S32K144 编程短语）即调用 SBL `program_phrase()` 写入一个完整短语；下载结束时若尾部不足 8 字节，以 `0xFF` 填充到 8 字节后写入，不越出目标区域（尾部仍在槽位/镜像长度范围内；SBL 镜像按长度校验，App 以实际下载长度计算 CRC/校验）。
- **`0x37` 退出传输**：必须已接收的字节数等于 `0x34` 声明的长度，否则返回条件/长度类负响应；当 `ABOOT_REQUIRE_DOWNLOAD_CRC = 1` 时，请求尾部携带 4 字节大端 CRC32（IEEE 802.3），与接收期间计算的 CRC 不一致则拒绝并返回负响应。默认 `0` 以兼容简单上位机测试。
- **延迟动作**：系统复位（`0x11` 正响应后）必须**先完整发送响应**再执行。执行延迟动作前可调用 `hal_wdog_feed()`；若启用持久化，复位前 PBL 请求 SBL `persist_save()`（SBL 未加载则跳过）。PBL 自身不写持久化扇区。
- **App 侧 `0x11` 与 `0x51` 归属**：App 支持 `0x11 0x01`（硬复位）与 `0x11 0x03`（软复位），其他子功能返回 NRC `0x12`，支持抑制正响应位 `0x80`。App 收到请求后设置 BootManager `upgrade_request = UPGRADE` 并软复位，使下一次启动直接进入 PBL 刷写模式：
  - 默认（`app/config/Uds_Cfg.h` 中 `UDS_RESET_RESPONSE_IN_BOOT = 1`，支持编译期覆盖）：App 不发送 `0x51`，而是把子功能写入 `reset_response`（`ABOOT_BOOT_RESET_RSP_HARD/SOFT`）。PBL 进入刷写模式完成 `hal_comm_init()`/`hal_time_init()` 后，在 `uds_server_init()` 中发送一次 `[0x51, sub]` 并清除字段。
  - `UDS_RESET_RESPONSE_IN_BOOT = 0`：App 在复位前自行发送 `0x51 <sub>`，`reset_response` 保持 `NONE`，PBL 启动后不补发。
  - 抑制正响应时两种配置都不发送 `0x51`，`reset_response = NONE`。
  - App `0x31 01 00 80`（JumpToBoot）只设置 `upgrade_request` 并清除任何残留 `reset_response`，PBL 不会发送 `0x51`。

### 11.3 例程控制 `0x31`

`0x31` 正响应统一格式：`[0x71, routineControlType, routineIdHi, routineIdLo, 0x00]`（routineControlType 通常为 `0x01` startRoutine，routineStatus `0x00` 成功）。**所有例程由 PBL 解析并分派**；需要 Flash 操作时 PBL 调用 SBL，SBL 不解析 UDS。

| Routine ID | 名称 | 参数 | PBL 行为（SBL 调用） |
|---|---|---|---|
| `0xFF00` | Erase | 可选 1 字节段索引；省略表示擦除所有 enabled 段 | 要求 SBL 处于 `LOADED`；先发 NRC `0x78`；逐段调用 SBL `erase_segment()`；全部成功发正响应，失败映射为 NRC |
| `0xFF01` | Finalize / CRC | 可选 4 字节大端 CRC | 依据上一次下载目标：**SBL 镜像下载后**，执行 `sbl_loader_validate()`（§9.1）；**App 下载后**，校验 CRC，调用 SBL `mark_app_valid(slot)`，清 `upgrade_request`，`attempt_count = 0`，发正响应；上位机随后发 `0x11` |
| `0xFF02` | Erase App | 可选 1 字节段索引；省略表示全部 enabled 段 | 同 `FF00`，但只针对 App 段（BootTable 中的 enabled 段，不包含 SBL RAM 窗口与 PBL 区域） |

> 与旧设计不同，`FF00`/`FF02` 不再由 PBL 拒绝。PBL 运行在 P-Flash 中，但擦写的是 App 段，不包括 PBL 所在扇区，因此可以调用 SBL 执行。只有 SBL 未加载或段非法时才返回 NRC。

### 11.4 复位类型

`0x11` 支持子功能：

- `0x01` Hard Reset
- `0x02` Key Off-On Reset
- `0x03` Soft Reset

PBL 先发送正响应 `[0x51, sub]`，随后执行延迟复位（`hal_system_reset()`）。启用持久化时，复位前 PBL 请求 SBL `persist_save()`（SBL 未加载则跳过）；PBL 自身不写持久化扇区。复位后由 PBL 重新执行启动决策（此时 `upgrade_request`/`attempt_count` 已按最终化结果更新）。

### 11.5 端到端刷写流程（PBL 调用 SBL）

```text
上位机(Tester)              PBL (Flash, 全部 UDS)             SBL (RAM @ 0x1FFF8000, 按需调用)
    │                           │                                   │
    │ App 置 upgrade_request    │                                   │
    │ 并软复位 ────────────────▶│ boot_main() → FLASH 模式          │
    │◀── 0x3E 轮询 ────────────▶│                                   │
    │── 0x10 0x02 ─────────────▶│ 编程会话                          │
    │── 0x27 种子/密钥 ────────▶│ 安全等级 1 解锁                   │
    │── 0x34 SBL(0x1FFF8000) ──▶│ sbl_loader_begin()                │
    │── 0x36 ... / 0x37 ───────▶│ 写入 SRAM_L，累计 CRC             │
    │── 0x31 FF01 ─────────────▶│ sbl_loader_validate()（API 头/CRC）│ SBL 就绪，未跳转
    │◀── 0x71 01 FF 01 00 ──────│ 状态 LOADED                       │
    │── 0x34 App(段地址,长度) ─▶│ table_query() ───────────────────▶│ 判定段
    │                           │ erase_segment(seg) ──────────────▶│ 屏蔽中断，FTFC 擦除，返回
    │◀── 0x74 20 00000402 ──────│                                   │
    │── 0x36 数据块 ───────────▶│ 暂存 RAM，满 8 字节调用           │
    │                           │ program_phrase(addr, data8) ─────▶│ 编程并回读校验
    │── 0x37 (可选 4B 大端 CRC)▶│ 检查长度/CRC                      │
    │── 0x31 FF01 ─────────────▶│ mark_app_valid(seg) ─────────────▶│ 写有效标记
    │◀── 0x71 01 FF 01 00 ──────│ 清 upgrade_request，attempt_count=0│
    │── 0x11 01 ───────────────▶│ 可选 persist_save() ─────────────▶│
    │                           │ 正响应后延迟复位                  │
    │                           │◀──────── 复位 ────────────────────│
    │                           │ 正常启动路径（零外设初始化）→ 跳转新 App
```

---

## 12. 故障处理与状态矩阵

| 场景 | 行为 |
|---|---|
| App 1 s 内 HardFault / 看门狗复位 / 死机重启 | `attempt_count` 保持递增（PBL 跳转前写入），下次启动累计 |
| 连续 3 次启动失败 | `attempt_count == 3`；PBL 标记当前槽位耗尽并尝试下一优先级候选；全部耗尽或无效则停留刷写模式 |
| 升级中途掉电 | 若软复位 `upgrade_request` 在 SRAM 保留区仍有效（启持久化则从 Flash 恢复），PBL 重启后直接进入刷写模式等待重新传输；未写完的 App 槽位签名仍无效或保持旧有效签名（由擦除时机保证） |
| 刷写完成复位 | PBL 在 `FF01`（App 模式）经 SBL `mark_app_valid()` 标记 App 有效，清 `upgrade_request`、清 `attempt_count`；复位后 PBL 正常路径跳转新 App |
| BootManager 反码不匹配/未初始化 | 视为未初始化；`boot_mgr_init_if_needed()` 重建或逐字段修复，不信任损坏字段；启用持久化且 RAM 无效时尝试从持久化扇区恢复 |
| 无有效 App 或描述符表配置非法 | 不跳转，进入刷写模式等待上位机下发 SBL + App |
| 向量表非法（MSP/PC 越界或未对齐） | 该槽位不计入候选；若是 SBL 镜像则校验失败可重传 |
| 固件下载中目标地址越界/试图擦写 PBL 或持久化扇区 | PBL 先做地址与段检查，SBL 同样拒绝并返回错误码；PBL 把错误映射为 UDS 负响应（requestOutOfRange、conditionsNotCorrect 等） |
| SBL 未加载（非 `LOADED`）时收到 `0x31 FF00/FF02` 或 App 的 `0x34` | PBL 返回 NRC `0x22`（conditionsNotCorrect），不调用 SBL |
| S3 超时（5000 ms） | 回默认会话、锁定安全等级 1、中止下载并清空暂存；`0x3E` 重启 S3 |
| ISO-TP 序号错误/超时/缓冲区不足 | 接收状态机复位；必要时发送 Overflow FC；上层等待新请求 |
| SBL 调用返回错误（FTFC 超时、回读不一致等） | PBL 中止当前刷写事务，清空暂存缓冲，返回 NRC `0x72`（generalProgrammingFailure）；SBL 状态保持，下次调用前由 PBL 重新校验 API 头 |
