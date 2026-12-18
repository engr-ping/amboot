# S32K144 内存方案

本文档说明 `aboot` 在 S32K144（Cortex-M4F，512 KB P-Flash，64 KB SRAM）上的 Flash/RAM 布局、链接脚本契约、启动文件行为、BootTable 条目和 Retention 方案。

相关配置文件：`aboot/include/aboot/aboot_config_s32k144.h`

```c
#define ABOOT_FLASH_BASE                 0x00000000UL
#define ABOOT_FLASH_SIZE                 0x00080000UL   /* 512 KB */
#define ABOOT_FLASH_SECTOR_SIZE          0x00001000UL   /* 4 KB */
#define ABOOT_FLASH_WRITE_ALIGN          8U             /* 8-byte phrase */
#define ABOOT_PBL_BASE                   0x00000000UL
#define ABOOT_PBL_SIZE                   0x00008000UL   /* 32 KB */
#define ABOOT_APP0_BASE                  0x00008000UL
#define ABOOT_APP0_SIZE                  0x00028000UL   /* 160 KB */
#define ABOOT_APP1_BASE                  0x00030000UL
#define ABOOT_APP1_SIZE                  0x00028000UL   /* 160 KB */
#define ABOOT_APP2_BASE                  0x00058000UL
#define ABOOT_APP2_SIZE                  0x00027000UL   /* 156 KB */
#define ABOOT_PERSIST_ADDR               0x0007F000UL
#define ABOOT_PERSIST_SIZE               0x00001000UL   /* 4 KB */
#define ABOOT_RAM_L_BASE                 0x1FFF8000UL
#define ABOOT_RAM_L_SIZE                 0x00008000UL   /* 32 KB */
#define ABOOT_RAM_U_BASE                 0x20000000UL
#define ABOOT_RAM_U_SIZE                 0x00008000UL   /* 32 KB */
#define ABOOT_SBL_BASE                   0x1FFF8000UL
#define ABOOT_SBL_SIZE                   0x00004000UL   /* 16 KB */
```

---

## 1. Flash 布局（512 KB，4 KB 扇区，8 字节短语编程）

| 区域 | 起始地址 | 大小 | 结束地址 | 绝对扇区数 | 用途 |
|---|---|---|---|---|---|
| PBL | `0x00000000` | `0x8000`（32 KB） | `0x00007FFF` | 8 | 常驻 Flash，含向量表，首个 4 KB 扇区永不擦除 |
| APP0 | `0x00008000` | `0x28000`（160 KB） | `0x0002FFFF` | 40 | 最高优先级 App 槽位 |
| APP1 | `0x00030000` | `0x28000`（160 KB） | `0x00057FFF` | 40 | 次优先级 App 槽位 |
| APP2 | `0x00058000` | `0x27000`（156 KB） | `0x0007EFFF` | 39 | 最低优先级 App 槽位 |
| 持久化扇区 | `0x0007F000` | `0x1000`（4 KB） | `0x0007FFFF` | 1 | 可选 BootManager 镜像，默认禁用 |
| P-Flash 末尾 | `0x00080000` | — | — | — | 512 KB 边界 |

```text
P-Flash (0x00000000 .. 0x0007FFFF)
0x00000000 +------------------------------+  PBL 32 KB (8 sectors)
0x00008000 +------------------------------+  APP0 160 KB (40 sectors)
0x00030000 +------------------------------+  APP1 160 KB (40 sectors)
0x00058000 +------------------------------+  APP2 156 KB (39 sectors)
0x0007F000 +------------------------------+  PERSIST 4 KB (optional)
0x00080000 +------------------------------+
```

### 1.1 对齐与保护规则

- 所有槽位起始地址与大小必须按 `ABOOT_FLASH_SECTOR_SIZE = 0x1000`（4 KB）对齐。
- PBL 区域 `[0x00000000, 0x00008000)` 对 `flash_engine` 只读，禁止擦写；`0x31 FF00/FF02` 在 PBL 内直接返回 NRC `0x22`。
- 持久化扇区 `[0x0007F000, 0x00080000)` 不包含在任何 BootTable/App 刷写段内，只能由 `boot_persist.c` 专用路径访问。
- 槽位之间不得重叠，且必须在 Flash 范围内。App 描述符表与 BootTable 校验都会检查这些约束。

### 1.2 App 有效标记

- App 固件末尾 `slot_end - 4` 存放有效魔法 `0x55AA55AA`（小端字节 `AA 55 AA 55`）。
- SBL `0x31 FF01` Finalize 时调用 `flash_engine_mark_app_valid(index)`，在 `slot_end - 8` 处写入一个 8 字节对齐短语：

```text
slot_end - 8:  0xFFFFFFFF   (保持擦除态，little-endian: FF FF FF FF)
slot_end - 4:  0x55AA55AA   (ABOOT_APP_VALID_MAGIC，little-endian: AA 55 AA 55)
```

- 写入是 8 字节短语级原子操作，只有当 `slot_end - 4` 被成功写入 magic 后 `app_signature_valid()` 才返回真。建议生产 App 布局保留槽位最后 8 字节不使用（固件实际可用 `size - 8`），避免与有效性标记写入冲突。
- `0x31 FF01` PBL 侧也会校验下载 SBL 的校验和/向量表；App 侧的 magic 由 SBL 最终化写入。

### 1.3 SBL BootTable 默认条目

`aboot/sbl/boot_table.c` 中定义 SBL 可擦写的 Flash 段（`BootTableEntry_t`）：

| 条目索引 | base_addr | size | valid_magic | enabled | 说明 |
|---|---|---|---|---|---|
| 0 | `0x00008000` | `0x00028000` | `0x55AA55AA` | 1 | APP0 |
| 1 | `0x00030000` | `0x00028000` | `0x55AA55AA` | 1 | APP1 |
| 2 | `0x00058000` | `0x00027000` | `0x55AA55AA` | 1 | APP2 |
| 3..7 | `0` | `0` | `0` | 0 | 预留（最多 8 段） |

- BootTable 位于 SBL 镜像的只读数据中，SBL 使用它校验 `0x34/0x36` 下载范围、`0x31 FF00/FF02` 擦除范围与 `flash_engine_program()` 可写范围。
- PBL 不链接、不解析 BootTable。后续调整刷写分区只需修改 `aboot/sbl/boot_table.c`（保持 4 KB 对齐、不越界、不覆盖 PBL/持久化、互不重叠），重新编译 SBL 即可；PBL 源码与镜像不需要因刷写段表变化而改动。
- 注意：PBL 的正常启动候选 App 表由 `core/app_table.c` 与 `aboot_config_s32k144.h` 的 `ABOOT_APP*` 宏生成；若同时变更 PBL 需要启动的 App 槽位，仍需同步更新该启动配置与对应 App 链接脚本。

---

## 2. RAM 布局（64 KB = SRAM_L 32 KB + SRAM_U 32 KB）

| 区域 | 起始地址 | 大小 | 结束地址 | 说明 |
|---|---|---|---|---|
| BootManager 共享区 | `0x20000000` | `0x40`（64 B） | `0x2000003F` | SRAM_U 头部；PBL/App 链接脚本以 `.boot_mgr (NOLOAD)` 保留；跨软复位保留 |
| SRAM_U 其余（PBL/App RAM） | `0x20000040` | `0x7FC0`（32 KB - 64 B） | `0x20007FFF` | PBL/App 的 `.data`、`.bss`、栈、堆；栈顶 `_estack = 0x20008000`（向下增长） |
| SBL 执行窗口 | `0x1FFF8000` | `0x4000`（16 KB） | `0x1FFFBFFF` | SRAM_L 前 16 KB；SBL 的向量表、`.text`、`.rodata`、`.data`、`.bss` 全部链接于此窗口 |
| SRAM_L 其余 | `0x1FFFC000` | `0x4000`（16 KB） | `0x1FFFFFFF` | 未被 SBL 使用，可作其他用途（PBL/App 未分配） |
| SRAM_L 整体 | `0x1FFF8000` | `0x8000`（32 KB） | `0x1FFFFFFF` | `ABOOT_RAM_L_*` |
| SRAM_U 整体 | `0x20000000` | `0x8000`（32 KB） | `0x20007FFF` | `ABOOT_RAM_U_*` |

```text
SRAM_L (0x1FFF8000 .. 0x1FFFFFFF)       SRAM_U (0x20000000 .. 0x20007FFF)
0x1FFF8000 +----------------------+     0x20000000 +------------------------+
           | SBL 执行窗口 16 KB   |                | BootManager 64 B       |
0x1FFFC000 +----------------------+     0x20000040 +------------------------+
           | 其余 SRAM_L 16 KB    |                | PBL/App RAM 0x7FC0     |
0x20000000 +----------------------+                | ...                    |
                                               0x20008000 +------------------------+ (stack top, grows down)
```

### 2.1 SRAM_L / SRAM_U 边界校验

`hal_ram_range_valid(addr, len)` 必须分别检查 SRAM_L 和 SRAM_U，不能把两段相邻地址视为一个连续区域：

- SRAM_L：`addr >= 0x1FFF8000 && addr + len <= 0x20000000`
- SRAM_U：`addr >= 0x20000000 && addr + len <= 0x20008000`
- 例如 `0x1FFFFFFC, len=8` 跨越边界，必须返回 `false`；`len == 0` 返回 `false`。
- MSP/PC 向量校验、SBL 加载写入/读取都依赖此接口。

### 2.2 Retention 配置

- 地址：`SIM->CHIPCTL`（`SIM_BASE + 0x4 = 0x40048004`）。
- `SIM_CHIPCTL_SRAMU_RETEN` 位于 bit20（mask `0x00100000`）。
- `hal_retention_prepare()` 清零该位，使软复位后 SRAM_U 内容保留，从而位于 `0x20000000` 的 BootManager 在软复位/看门狗复位后仍有效（具体语义以 S32K144 参考手册为准）。
- 调用时机：`boot_main()` 正常启动早期调用；PBL/SBL `0x11` 延迟复位前调用；该函数只读改写该位，不触碰其他外设。SRAM_L（SBL 窗口）不依赖 Retention，每次刷写由 PBL 重新下载 SBL。

### 2.3 `hal_ram_range_valid()` 与启动校验

- PBL 校验 App 向量表：MSP 非零、8 字节对齐、`msp - 4` 的 4 字节范围合法 RAM；PC bit0=1（Thumb），`pc & ~1` 位于该 App 槽位 `[base, base+size)`。
- PBL 校验 SBL 向量表：MSP 同上；PC bit0=1，`pc & ~1` 位于 `[ABOOT_SBL_BASE, ABOOT_SBL_BASE + size)`，且 MSP 指向合法 RAM。
- S32K144 `hal_ram_range_valid` 拒绝跨 SRAM_L/SRAM_U 边界的范围（详见 `aboot/pal/s32k144/hal_memory_s32k144.c`）。

---

## 3. 链接脚本契约

### 3.1 PBL 链接脚本：`aboot/pbl/s32k144_pbl.ld`

| 区域/符号 | 值 | 说明 |
|---|---|---|
| `FLASH` | ORIGIN `0x00000000`, LENGTH `0x8000` | PBL 代码/向量表 |
| `RAM` | ORIGIN `0x20000040`, LENGTH `0x7FC0` | PBL `.data`、`.bss`、栈（排除 BootManager） |
| `BOOT_MGR` | ORIGIN `0x20000000`, LENGTH `0x40` | `.boot_mgr (NOLOAD)` |
| `_estack` | `ORIGIN(RAM) + LENGTH(RAM) = 0x20008000` | 初始 MSP |
| `_sidata` / `_sdata` / `_edata` | `.data` 的 Flash LMA / RAM VMA | 启动时由 Reset_Handler 复制 |
| `_sbss` / `_ebss` | `.bss` 范围 | 启动时清零 |

- `.isr_vector` 位于 Flash 偏移 0，`ENTRY(Reset_Handler)`。
- `.data` 使用 `> RAM AT > FLASH`；`.boot_mgr` NOLOAD 不产生二进制内容，也不会在 `.bin` 中形成从 Flash 到 RAM 的巨大空洞。
- PBL 启动文件不调用 `SystemInit`，不触碰 SCG/PCC/PORT/CAN/WDOG，不写 `SCB->VTOR`（保持复位默认 0）。
- 正常启动路径只使用内核寄存器（IRQ 屏蔽、VTOR/MSP、DMB/ISB）与 `hal_retention_prepare()`；外设初始化只在 `boot_flash_mode_init()` 之后发生。

### 3.2 SBL 链接脚本：`aboot/sbl/s32k144_sbl.ld`

| 区域/符号 | 值 | 说明 |
|---|---|---|
| `SBL` | ORIGIN `0x1FFF8000`, LENGTH `0x4000` | 向量表、代码、只读数据、`.data`、`.bss` 全部在此窗口 |
| `BOOT_MGR` | ORIGIN `0x20000000`, LENGTH `0x40` | `.boot_mgr (NOLOAD)` |
| `RAM_U` | ORIGIN `0x20000040`, LENGTH `0x7FC0` | 仅用于计算 `_estack` 符号；不分配大块数据段 |
| `_estack` | `ORIGIN(RAM_U) + LENGTH(RAM_U) = 0x20008000` | SBL 运行栈顶（使用 SRAM_U，与 SRAM_L 执行窗口分离） |
| `_sidata` / `_sdata` / `_edata` | 平坦 RAM 镜像中 LMA == VMA | SBL 启动自拷贝为空操作 |
| `_sbss` / `_ebss` | `.bss` 范围 | SBL 启动清零 |

- SBL 镜像由 PBL 下载到 `0x1FFF8000`；`.isr_vector` 位于 `0x1FFF8000`。
- `.data` 不设置 `AT >` 区域，初始化数据直接位于平坦 SBL 二进制镜像中（VMA=LMA）；`.bss` 为 `NOLOAD` 不写入 `.bin`，但会占用 SBL RAM 窗口，链接时总占用（`.text/.rodata/.data/.bss`）必须 <= 16 KB。
- `.boot_mgr` `NOLOAD` 位于 `0x20000000`，不从 `.bin` 产生巨大空隙。
- SBL 启动文件不写 `SCB->VTOR`：PBL 跳转前已设置 `VTOR = 0x1FFF8000`，SBL 必须保留。SBL 启动时重新执行 `boot_flash_mode_init()` 初始化时钟/CAN/时间/看门狗/Flash。
- SBL 独立裁剪镜像不链接 `core/app_table.c`、`core/boot_jump.c`、`core/sbl_loader.c`、`core/aboot_app.c`；链接 `sbl/boot_table.c`、`sbl/sbl_main.c`、`core/boot_main.c`（仅刷写模式函数）、`core/boot_manager.c`、`core/boot_persist.c`、`core/crc32.c`、`core/flash_engine.c`、协议层与 S32K144 PAL。详见 [sbl-build.md](sbl-build.md)。

### 3.3 App 链接脚本：`aboot/examples/app/s32k144_app.ld`

| 区域/符号 | 值 | 说明 |
|---|---|---|
| `FLASH` | ORIGIN `0x00008000`, LENGTH `0x28000` | APP0 示例槽位 |
| `RAM` | ORIGIN `0x20000040`, LENGTH `0x7FC0` | App `.data`、`.bss`、栈 |
| `BOOT_MGR` | ORIGIN `0x20000000`, LENGTH `0x40` | `.boot_mgr (NOLOAD)`，与 PBL 一致 |
| `_app_base` | `ORIGIN(FLASH) = 0x00008000` | App 启动时写入 `SCB->VTOR` |
| `_estack` | `0x20008000` | 初始栈顶 |

- App 启动文件设置 `SCB->VTOR = _app_base`，随后 `DSB/ISB`，绝不写 0 后不恢复。
- App 的 `.data` 由 Flash LMA 拷贝到 RAM VMA；`.boot_mgr` 必须与 PBL 的 ORIGIN/LENGTH 完全一致并被从 `.bss`/栈排除。
- 多 App 时每个槽位使用相同链接结构，仅修改 `FLASH ORIGIN/LENGTH` 为对应槽位配置（APP0/1/2）。
- App 槽位最后 8 字节建议保留给有效魔法短语；`slot_end - 4` 的魔法由 SBL Finalize 写入（或产线预置时写入相同的 `{0xFFFFFFFF, 0x55AA55AA}` 短语）。

### 3.4 S32K144 中断向量与 VTOR 行为

| 阶段 | VTOR 值 | 行为 |
|---|---|---|
| PBL 复位 | 保持默认 `0x00000000` | PBL 启动文件不写 VTOR；向量表位于 Flash 0x0 |
| PBL → SBL | PBL 写 `0x1FFF8000` | `sbl_loader_jump()`：关中断 → 设 VTOR → DMB/ISB → MSP → 跳转 PC；SBL 启动不覆盖 VTOR |
| PBL → App | PBL 写 `app_base` | `boot_jump_to_app()` 同样校验向量表后切换；App 启动再次设为自身 `_app_base` |
| App 程序运行 | `app_base` | 禁止写 0 后不恢复 |

---

## 4. S32K144 Flash/CAN 参数摘要（与内存/启动相关）

| 项目 | 参数 |
|---|---|
| Flash 控制器 | FTFC，基址 `0x40020000`；擦除扇区命令 `0x09`，编程短语命令 `0x07`；4 KB 扇区、8 字节短语 |
| 擦写前准备 | `hal_flash_prepare()`：关闭 MSCM OCMDR[0]/[1] 的 OCM1 预取位（bits5:4=3） |
| 写范围保护 | SBL `BootTable` enabled 段；PBL 永不擦写 Flash；持久化扇区仅 `boot_persist` 访问 |
| 时钟 | SIRC 8 MHz；CPU/BUS 分频 `/1`；PCC：FTFC/FlexCAN0 选择 SIRC 并开 CGC，PORTD/PORTE 开 CGC |
| CAN0 引脚 | PTE4 = RX、PTE5 = TX（ALT5）；PTD0 GPIO 输出高（收发器控制，按硬件原理图确认） |
| FlexCAN0 位时序 | 500 kbps，PRESDIV=0（/1），PROPSEG=4、PSEG1=4、PSEG2=4、RJW=3、CLKSRC=1；总 16 tq |
| 看门狗 | WDOG 基址 `0x40052000`；正常启动路径不触碰；仅刷写模式按 `ABOOT_WDOG_ENABLE` 初始化/喂狗 |
| 持久化 | 默认关闭；启用后使用 `0x7F000` 扇区，仅 RAM SBL 保存/擦除，PBL 启动仅读加载 |

更详细的时钟/CAN/中断/移植说明见 [porting-guide.md](porting-guide.md) 与 [architecture.md](architecture.md)。
