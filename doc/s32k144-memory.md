# S32K144 内存方案

本文档说明 `` 在 S32K144（Cortex-M4F，512 KB P-Flash，64 KB SRAM）上的 Flash/RAM 布局、链接脚本契约、启动文件行为、BootTable 条目和 Retention 方案。

相关配置文件：`boot/src/bsp/include/amboot/ambootcfg_s32k144.h`

```c
#define AMBOOT_FLASH_BASE                 0x00000000UL
#define AMBOOT_FLASH_SIZE                 0x00080000UL   /* 512 KB */
#define AMBOOT_FLASH_SECTOR_SIZE          0x00001000UL   /* 4 KB */
#define AMBOOT_FLASH_WRITE_ALIGN          8U             /* 8-byte phrase */
#define AMBOOT_PBL_BASE                   0x00000000UL
#define AMBOOT_PBL_SIZE                   0x0000C000UL   /* 48 KiB */
#define AMBOOT_APP0_BASE                  0x0000C000UL
#define AMBOOT_APP0_SIZE                  0x00060000UL   /* 384 KiB */
#define AMBOOT_APP1_BASE                  0x0006C000UL
#define AMBOOT_APP1_SIZE                  0x00009000UL   /* 36 KiB */
#define AMBOOT_APP2_BASE                  0x00075000UL
#define AMBOOT_APP2_SIZE                  0x00009000UL   /* 36 KiB */
#define AMBOOT_FINGERPRINT_ADDR           0x0007E000UL
#define AMBOOT_PERSIST_ADDR               0x0007F000UL
#define AMBOOT_PERSIST_SIZE               0x00001000UL   /* 4 KB */
#define AMBOOT_RAM_L_BASE                 0x1FFF8000UL
#define AMBOOT_RAM_L_SIZE                 0x00008000UL   /* 32 KB */
#define AMBOOT_RAM_U_BASE                 0x20000000UL
#define AMBOOT_RAM_U_SIZE                 0x00008000UL   /* 32 KB */
#define AMBOOT_SBL_BASE                   0x1FFF8000UL
#define AMBOOT_SBL_SIZE                   0x00004000UL   /* 16 KB */
```

---

## 1. Flash 布局（512 KB，4 KB 扇区，8 字节短语编程）

| 区域 | 起始地址 | 大小 | 结束地址 | 绝对扇区数 | 用途 |
|---|---|---|---|---|---|
| PBL | `0x00000000` | `0xC000`（48 KiB） | `0x0000BFFF` | 12 | 常驻 Flash，含向量表 |
| APP0 | `0x0000C000` | `0x60000`（384 KiB） | `0x0006BFFF` | 96 | 最高优先级 App 槽位 |
| APP1 | `0x0006C000` | `0x9000`（36 KiB） | `0x00074FFF` | 9 | 次优先级 App 槽位 |
| APP2 | `0x00075000` | `0x9000`（36 KiB） | `0x0007DFFF` | 9 | 最低优先级 App 槽位 |
| F107 | `0x0007E000` | `0x1000`（4 KiB） | `0x0007EFFF` | 1 | 30 字节指纹 + 两字节 `FF` |
| 持久化扇区 | `0x0007F000` | `0x1000`（4 KB） | `0x0007FFFF` | 1 | 可选 BootManager 镜像，默认禁用 |
| P-Flash 末尾 | `0x00080000` | — | — | — | 512 KB 边界 |

### 1.1 对齐与保护规则

- 所有槽位起始地址与大小必须按 `AMBOOT_FLASH_SECTOR_SIZE = 0x1000`（4 KB）对齐。
- PBL 区域 `[0x00000000, 0x0000C000)` 禁止擦写；F107 只由 SBL 的 `write_fingerprint` 写入。
- 持久化扇区 `[0x0007F000, 0x00080000)` 不包含在任何 BootTable/App 刷写段内，只能由 `boot_persist.c` 专用路径访问。
- 槽位之间不得重叠，且必须在 Flash 范围内。App 描述符表与 BootTable 校验都会检查这些约束。

### 1.2 App 有效标记

- App 固件末尾 `slot_end - 4` 存放有效魔法 `0x55AA55AA`（小端字节 `AA 55 AA 55`）。
- SBL `0x31 FF01` Finalize 时调用 `flash_engine_mark_app_valid(index)`，在 `slot_end - 8` 处写入一个 8 字节对齐短语：

```text
slot_end - 8:  0xFFFFFFFF   (保持擦除态，little-endian: FF FF FF FF)
slot_end - 4:  0x55AA55AA   (AMBOOT_APP_VALID_MAGIC，little-endian: AA 55 AA 55)
```

- 普通编程和链接脚本均保留最后 8 字节。APP0 下载上限 `0x5FFF8`，标记短语位于 `0x6BFF8`，magic 位于 `0x6BFFC`。SBL 校验使用 `FF03`，不写 App 标记。

### 1.3 SBL BootTable 默认条目

`boot/src/svc/boot_table.c` 中定义 SBL 可擦写的 Flash 段（`BootTableEntry_t`）：

| 条目索引 | base_addr | size | valid_magic | enabled | 说明 |
|---|---|---|---|---|---|
| 0 | `0x0000C000` | `0x00060000` | `0x55AA55AA` | 1 | APP0 |
| 1 | `0x0006C000` | `0x00009000` | `0x55AA55AA` | 1 | APP1 |
| 2 | `0x00075000` | `0x00009000` | `0x55AA55AA` | 1 | APP2 |
| 3..7 | `0` | `0` | `0` | 0 | 预留（最多 8 段） |

- BootTable 位于 SBL 镜像的只读数据中，由配置宏生成。PBL 通过 `table_query` 查询，要求刷写目标与自身启用的 App 槽位一致。
- 注意：PBL 的正常启动候选 App 表由 `src/app/pbl/app_table.c` 与 `ambootcfg_s32k144.h` 的 `AMBOOT_APP*` 宏生成；若同时变更 PBL 需要启动的 App 槽位，仍需同步更新该启动配置与对应 App 链接脚本。

---

## 2. RAM 布局（64 KB = SRAM_L 32 KB + SRAM_U 32 KB）

| 区域 | 起始地址 | 大小 | 结束地址 | 说明 |
|---|---|---|---|---|
| BootManager 共享区 | `0x20000000` | `0x40`（64 B） | `0x2000003F` | SRAM_U 头部；PBL/App 链接脚本以 `.boot_mgr (NOLOAD)` 保留；跨软复位保留 |
| SRAM_U 其余（PBL/App RAM） | `0x20000040` | `0x7FC0`（32 KB - 64 B） | `0x20007FFF` | PBL/App 的 `.data`、`.bss`、栈、堆；栈顶 `_estack = 0x20008000`（向下增长） |
| SBL 执行窗口 | `0x1FFF8000` | `0x4000`（16 KB） | `0x1FFFBFFF` | SRAM_L 前 16 KB；SBL 的函数表、`.text`、`.rodata`、`.data`、`.bss` 全部链接于此窗口 |
| SRAM_L 其余 | `0x1FFFC000` | `0x4000`（16 KB） | `0x1FFFFFFF` | 未被 SBL 使用，可作其他用途（PBL/App 未分配） |
| SRAM_L 整体 | `0x1FFF8000` | `0x8000`（32 KB） | `0x1FFFFFFF` | `AMBOOT_RAM_L_*` |
| SRAM_U 整体 | `0x20000000` | `0x8000`（32 KB） | `0x20007FFF` | `AMBOOT_RAM_U_*` |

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
- PBL 校验 SBL v2 函数表：非空入口必须为 Thumb 地址，去除最低位后位于镜像内、48 字节表头之后；不切换 MSP。
- S32K144 `hal_ram_range_valid` 拒绝跨 SRAM_L/SRAM_U 边界的范围（详见 `boot/src/hal/pal/s32k144/hal_memory_s32k144.c`）。

---

## 3. 链接脚本契约

### 3.1 PBL 链接脚本：`boot/src/bsp/pbl/s32k144_pbl.ld`

| 区域/符号 | 值 | 说明 |
|---|---|---|
| `FLASH` | ORIGIN `0x00000000`, LENGTH `0xC000` | PBL 代码/向量表 |
| `RAM` | ORIGIN `0x20000040`, LENGTH `0x7FC0` | PBL `.data`、`.bss`、栈（排除 BootManager） |
| `BOOT_MGR` | ORIGIN `0x20000000`, LENGTH `0x40` | `.boot_mgr (NOLOAD)` |
| `_estack` | `ORIGIN(RAM) + LENGTH(RAM) = 0x20008000` | 初始 MSP |
| `_sidata` / `_sdata` / `_edata` | `.data` 的 Flash LMA / RAM VMA | 启动时由 Reset_Handler 复制 |
| `_sbss` / `_ebss` | `.bss` 范围 | 启动时清零 |

- `.isr_vector` 位于 Flash 偏移 0，`ENTRY(Reset_Handler)`。
- Flash 配置字段（FCF）固定在 `0x400..0x40F`。`0x40C..0x40F` 依次为 `FE 7F FF FF`（小端字 `0xFFFF7FFE`）：`FSEC=0xFE`，`FOPT=0x7F`（bit 7 清零，从 P-Flash 启动），`FEPROT=FDPROT=0xFF`。修改 FCF 后必须用调试器重新烧录含 PBL 的镜像；仅升级 APP0 不会更新首扇区。
- `.data` 使用 `> RAM AT > FLASH`；`.boot_mgr` NOLOAD 不产生二进制内容，也不会在 `.bin` 中形成从 Flash 到 RAM 的巨大空洞。
- PBL 启动文件不调用 `SystemInit`，不触碰 SCG/PCC/PORT/CAN，不写 `SCB->VTOR`（保持复位默认 0）；WDOG 仅由 `boot_main()` 入口的 `hal_wdog_disable()` 关闭。
- 正常启动路径只使用内核寄存器（IRQ 屏蔽、VTOR/MSP、DMB/ISB）与 `hal_retention_prepare()`；外设初始化只在 `boot_flash_mode_init()` 之后发生。

### 3.2 SBL 链接脚本：`boot/src/bsp/sbl/s32k144_sbl.ld`

| 区域/符号 | 值 | 说明 |
|---|---|---|
| `SBL` | ORIGIN `0x1FFF8000`, LENGTH `0x4000` | 函数表、代码、只读数据、`.data`、`.bss` 全部在此窗口 |
| `BOOT_MGR` | ORIGIN `0x20000000`, LENGTH `0x40` | `.boot_mgr (NOLOAD)` |
| `RAM_U` | ORIGIN `0x20000040`, LENGTH `0x7FC0` | 不分配 SBL 数据段或独立栈 |
| `_sdata` / `_edata` | 平坦 RAM 镜像中 LMA == VMA | 不需要启动拷贝 |
| `_sbss` / `_ebss` | `.bss` 范围 | SBL 启动清零 |

- SBL 镜像由 PBL 下载到 `0x1FFF8000`；镜像起始为函数表头（`sbl_api_t`，见 sbl-build.md §3.1），不再是向量表。
- `.data` 不设置 `AT >` 区域，初始化数据直接位于平坦 SBL 二进制镜像中（VMA=LMA）；`.bss` 为 `NOLOAD` 不写入 `.bin`，但会占用 SBL RAM 窗口，链接时总占用（`.text/.rodata/.data/.bss`）必须 <= 16 KB。
- `.boot_mgr` `NOLOAD` 位于 `0x20000000`，不从 `.bin` 产生巨大空隙。
- SBL 由 PBL 以函数指针调用，不跳转，不修改 `SCB->VTOR`；SBL 不初始化时钟与 CAN，刷写模式初始化由 PBL 完成（C3）。
- SBL 独立镜像不链接 UDS、ISO-TP 或启动决策，只提供函数表、BootTable、Flash 引擎、可选持久化写入及相关驱动。详见 [sbl-build.md](sbl-build.md)。

### 3.3 App 链接脚本（参考）：`amboot/app/src/bsp/S32K144_App.ld`

| 区域/符号 | 值 | 说明 |
|---|---|---|
| `PBL` | ORIGIN `0x00000000`, LENGTH `0xC000` | `.bootloader`：PBL 镜像数组，仅 JTAG |
| `FLASH` | ORIGIN `0x0000C000`, LENGTH `0x60000 - 8` | APP0 有效载荷 |
| `VALIDITY` | ORIGIN `0x0006BFF8`, LENGTH `8` | `.app_validity`：预置有效标记，仅 JTAG |
| `RAM` | ORIGIN `0x20000040`, LENGTH `0x7FC0` | App `.data`、`.bss`、栈 |
| `BOOT_MGR` | ORIGIN `0x20000000`, LENGTH `0x40` | `.boot_mgr (NOLOAD)`，与 PBL 一致 |
| `_app_base` | `ORIGIN(FLASH) = 0x0000C000` | App 启动时写入 `SCB->VTOR` |
| `_estack` | `0x20008000` | 初始栈顶 |

- App 启动文件设置 `SCB->VTOR = _app_base`，随后 `DSB/ISB`，绝不写 0 后不恢复。
- App 的 `.data` 由 Flash LMA 拷贝到 RAM VMA；`.boot_mgr` 必须与 PBL 的 ORIGIN/LENGTH 完全一致并被从 `.bss`/栈排除。
- 多 App 时每个槽位使用相同链接结构，仅修改 `FLASH ORIGIN/LENGTH` 为对应槽位配置（APP0/1/2）。
- `JTAG/PBL_APP` 保留 `.bootloader` 和 `.app_validity`；`PBL/APP` 导出时移除这两段，最后 8 字节由 SBL 在依赖检查通过后写入 `{0xFFFFFFFF, 0x55AA55AA}`。

### 3.4 S32K144 中断向量与 VTOR 行为

| 阶段 | VTOR 值 | 行为 |
|---|---|---|
| PBL 复位 | 保持默认 `0x00000000` | PBL 启动文件不写 VTOR；向量表位于 Flash 0x0 |
| PBL → SBL | 不改变 | 调用 `0x1FFF8000` 处的函数表，共用 PBL 栈 |
| PBL → App | PBL 写 `app_base` | `boot_jump_to_app()` 同样校验向量表后切换；App 启动再次设为自身 `_app_base` |
| App 程序运行 | `app_base` | 禁止写 0 后不恢复 |

复位验证使用 [合并镜像调试脚本](../app/tools/s32k144_flash_debug.cmm)：

TRACE32 的 `s32k.cmm` 默认保护 `0x400..0x40F`，常规 `FLASH.ReProgram` 不会更新 FOPT。烧录范围包含完整首扇区时，脚本先在调试器虚拟内存中核对 ELF 的 FCF。只有芯片旧配置与目标配置仅差 `FOPT=0xFF` 时才提示确认。选 **Yes** 后执行正常烧录，并用 `FLASH.AUTO ... /CENSORSHIP` 仅修改 `0x40D` 为 `0x7F`，复位前回读全部 16 字节。此操作会重写首扇区，保持供电稳定。选 **No** 则在任何烧录前退出。已为 `0x7F` 不再提示，`&DOFLASH=0` 不写 Flash。

1. 复位停机时应有 `MSP = [0x0] = 0x20008000`、`PC = [0x4] & ~1`，入口在 PBL 内。合并 `output.elf` 的 `Reset_Handler` 符号属于 APP0，对应 `0xC004`，手动将 PC 设为该符号会跳过 PBL。
2. 校验通过后，脚本从同一构建目录的 `boot/arm/amboot-pbl.elf` 追加 PBL 符号，不改 PC/SP。可在 `boot_main` 和 `App_Main` 处设硬件断点，确认先后顺序。
3. 校验失败时脚本不启动程序，自动打开 `AREA`，并在 ELF 所在目录写入 `s32k144-last-failure.log`。失败数不是错误码：旧 FOPT 同时可触发配置和整镜像比对两项失败。
4. 若停在 `0x1C0001CC` 等片内 ROM 地址，先核对 Flash `0x40D` 和复位锁存的 `FTFC_FOPT`（`0x40020003`），再用 PBL 入口硬件断点和 `RCM_SRS`（`0x4007F008`）、`RCM_SSRS`（`0x4007F018`）区分复位截停与反复复位。最终应拔掉调试器断电重上电验证。

---

## 4. S32K144 Flash/CAN 参数摘要（与内存/启动相关）

| 项目 | 参数 |
|---|---|
| Flash 控制器 | FTFC，基址 `0x40020000`；擦除扇区命令 `0x09`，编程短语命令 `0x07`；4 KB 扇区、8 字节短语 |
| 擦写前准备 | `hal_flash_prepare()`：关闭 MSCM OCMDR[0]/[1] 的 OCM1 预取位（bits5:4=3） |
| 写范围保护 | SBL `BootTable` enabled 段；PBL 永不擦写 Flash；持久化扇区仅 `boot_persist` 访问 |
| 时钟 | SIRC 8 MHz；CPU/BUS 分频 `/1`；PCC：FTFC/FlexCAN0 选择 SIRC 并开 CGC，PORTD/PORTE 开 CGC |
| CAN0 引脚 | PTE4 = RX、PTE5 = TX（ALT5）；PTD0、PTE0 为 TJA1050 STB，GPIO 输出低（低=正常收发，高=待机） |
| FlexCAN0 位时序 | 500 kbps，PRESDIV=0（/1），PROPSEG=4、PSEG1=4、PSEG2=4、RJW=3、CLKSRC=1；总 16 tq |
| 看门狗 | WDOG 基址 `0x40052000`；复位后默认使能，PBL 入口 `hal_wdog_disable()` 关闭（否则 20 ms 启动窗口内复位）；之后仅刷写模式按 `AMBOOT_WDOG_ENABLE` 初始化/喂狗 |
| 持久化 | 默认关闭；启用后使用 `0x7F000` 扇区，仅 RAM SBL 保存/擦除，PBL 启动仅读加载 |

更详细的时钟/CAN/中断/移植说明见 [porting-guide.md](porting-guide.md) 与 [architecture.md](architecture.md)。
