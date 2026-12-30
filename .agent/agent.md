
你是一位资深的autosar bootlodaer 开发工程师，非常了解misar-c规则，现在要设计一个平台话的boot loader方案用于mcu的启动刷写开发，用于适配不同的项目和不同的mcu硬件平台，这个boot的名字就叫做amboot(auto mcu boot)

UDS_S32K144_Bootloader-masters是参考项目，不是代码改写范围

> 当前工程目录：新实现位于 `boot/`。参考项目 `UDS_S32K144_Bootloader-master/` 仅作只读参考保留。

> 构建约定：统一使用 **CMake + GCC** 构建（主机测试使用 CTest，S32K144 交叉目标使用 `arm-none-eabi-gcc`）；不再维护独立 Makefile。SBL 必须作为独立裁剪镜像构建，详见第 12 节；刷写段表 BootTable 位于 SBL，详见 4.5 节；并行实现分工见第 13 节。

# MCU Bootloader 软件架构规范（Agent 参考文档）

> **架构基线（2026）**：PBL 持有全部 UDS 服务；SBL 只提供 Flash 驱动与 Flash 表，独立编译生成 BIN，由 PBL 下载到 RAM 后**调用**（不跳转、不接管通信）；App 工程为仓库根目录 `amboot/app`，不含刷写服务。以 `doc/architecture.md` §0 为准；与本文后续章节冲突时以 §0 为准。

> 适用平台：S32K144 及同类 Cortex-M / RISC-V MCU。本文档定义分层边界、内存布局、核心数据结构与移植契约，供开发与代码生成 agent 直接引用。

---

## 1. 设计目标与硬约束

| 编号 | 约束 | 说明 |
|---|---|---|
| C1 | **PBL 常驻 Flash，SBL 运行于 RAM** | Flash 擦写算法不得在正在执行代码的同一 Flash 分区中运行 |
| C2 | **正常启动路径零外设初始化** | 无刷写需求时，不触碰 PCC/SCG/PORT/通信外设/看门狗 |
| C3 | **外设初始化仅在刷写模式入口执行** | 所有外设配置收敛到 `boot_flash_mode_init()` |
| C4 | **控制标志必须双字** | 魔法数字 + 按位取反，抗随机 RAM 与单点写入故障 |
| C5 | **启动失败计数用单字段** | `attempt_count` 递增/清零即表达成功与失败，不引入第二标志 |
| C6 | **连续 3 次启动失败后停留 Bootloader** | 计数在跳转前递增，App 成功运行 1s 后清零 |
| C7 | **支持多 APP 分区与按优先级跳转** | 由 APP 描述符表管理，耗尽后可切换候选 |
| C8 | **分层可移植** | 核心逻辑不直接访问寄存器，平台差异封装在 HAL/PAL |

---

## 2. 分层架构

```
┌─────────────────────────────────────────────────────┐
│  L5  Application (App0 / App1 / App2 ...)            │
│      - 启动后 1s 周期任务清零 attempt_count          │
│      - 需要升级时置位 upgrade_request + 软复位       │
├─────────────────────────────────────────────────────┤
│  L4  Flash Protocol Layer (UDS / 自定义协议)         │
│      - 会话管理、安全访问、RequestDownload/Transfer  │
│      - 仅刷写模式激活                                │
├─────────────────────────────────────────────────────┤
│  L3  Boot Core (平台无关)                            │
│      - 启动决策、多 APP 选择、失败计数、SBL 调度     │
│      - BootManager 共享区读写（成对校验）            │
├─────────────────────────────────────────────────────┤
│  L2  Platform Adaptation Layer (PAL)                 │
│      - S32K144 链接脚本、启动文件、Retention 配置    │
│      - VTOR/MSP 跳转、FTFC 时序、时钟/引脚表         │
├─────────────────────────────────────────────────────┤
│  L1  Hardware Abstraction Layer (HAL)                │
│      - hal_flash_* / hal_reset / hal_wdog_*          │
│      - hal_comm_* / hal_clock_* / hal_pinmux_*       │
├─────────────────────────────────────────────────────┤
│  L0  MCU Hardware                                    │
└─────────────────────────────────────────────────────┘
```

**依赖方向**：L5 → L4 → L3 → L2 → L1 → L0。L3 及以下不得包含任何 `#include "S32K144.h"` 之类平台头文件；平台寄存器访问只允许出现在 L1/L2。

---

## 3. 内存布局

### 3.1 Flash 布局（S32K144 示例，参数可配置）

| 区域 | 起始地址 | 大小 | 说明 |
|---|---|---|---|
| **PBL 区** | `0x0000_0000` | 32 KB | 含初始向量表；复位向量指向 PBL 入口 |
| **APP0 区** | `0x0000_8000` | 160 KB | 最高优先级应用 |
| **APP1 区** | `0x0003_0000` | 160 KB | 次优先级应用 |
| **APP2 区** | `0x0005_8000` | 156 KB | 最低优先级应用 |
| **持久化扇区** | `0x0007_F000` | 4 KB | 跨掉电保存 `active_app_index` / `attempt_count` 镜像（可选） |

> PBL 必须占据 P-Flash 起始扇区并与向量表共存；首个 4KB 扇区永不被擦除。
> 各 APP 区起始地址需 4KB 对齐（扇区粒度）。APP 大小之和 + PBL ≤ P-Flash 总容量。

### 3.2 RAM 布局

| 区域 | 地址（S32K144） | 大小 | 属性 |
|---|---|---|---|
| **BootManager 共享区** | `0x2000_0000`（SRAM_U 头部） | 64 B | Retention；PBL 与 App 双方链接脚本共同保留 |
| **SBL 执行区** | `0x1FFF_8000`（SRAM_L 内） | 16 KB | 单周期取指；仅刷写模式使用 |
| **PBL 栈/堆/通信缓冲** | 其余 SRAM | — | PBL 独占 |
| **App 运行区** | 其余 SRAM | — | App 正常运行使用 |

> **约束**：`SRAM_U` 头部的 BootManager 区必须从 PBL 与 App 的 `.bss`/栈中排除；软复位前配置 `SIM->CHIPCTL.SRAMU_RETEN = 0`（S32K144 语义：清零该位表示复位后不清除 SRAM_U 内容，具体以参考手册为准）。

### 3.3 链接脚本契约

PBL 与每个 App 的链接脚本**必须**：

- 声明相同的 `BOOT_MGR` 内存区域（相同 ORIGIN/LENGTH），并以 `NOLOAD` 段承载 `g_boot_mgr`；
- PBL 的 `FLASH ORIGIN = PBL_BASE`，App N 的 `FLASH ORIGIN = APP_N_BASE`；
- 启动文件不得将 `SCB->VTOR` 覆写为 0；App 侧 `VTOR` 应为自身 `APP_N_BASE`。

---

## 4. 核心数据结构

### 4.1 BootManager（PBL 与 App 共享）

```c
/* 魔法数字：高熵交替位，避开 0x00000000 / 0xFFFFFFFF / 0xDEADBEEF */
#define BOOT_MGR_STRUCT_MAGIC      0xA5A55A5AUL
#define BOOT_MGR_STRUCT_MAGIC_INV  (~BOOT_MGR_STRUCT_MAGIC)

#define BOOT_REQ_NONE              0x00000000UL
#define BOOT_REQ_UPGRADE           0x5A5AA5A5UL
#define BOOT_REQ_UPGRADE_INV       (~BOOT_REQ_UPGRADE)

#define BOOT_MAX_ATTEMPTS          3U

typedef struct {
    /* 结构体级有效标志 */
    uint32_t struct_magic;
    uint32_t struct_magic_inv;

    /* 升级请求：App 置位，PBL 处理 */
    uint32_t upgrade_request;
    uint32_t upgrade_request_inv;

    /* 当前尝试的 APP 索引 */
    uint32_t active_app_index;
    uint32_t active_app_index_inv;

    /* 唯一状态字段：连续失败次数；App 成功后清零 */
    uint32_t attempt_count;
    uint32_t attempt_count_inv;

    uint32_t reserved[8];   /* 填充至 64B，避免结构体尺寸漂移 */
} BootManager_t;

/* 链接脚本以 .boot_mgr 段固定到 BOOT_MGR 区域 */
__attribute__((section(".boot_mgr"), used))
volatile BootManager_t g_boot_mgr;
```

### 4.2 成对读写接口（L3 提供，L2 及以上使用）

```c
void boot_mgr_write_pair(volatile uint32_t *f, volatile uint32_t *inv, uint32_t v);
bool boot_mgr_read_pair(volatile uint32_t *f, volatile uint32_t *inv, uint32_t *out);
bool boot_mgr_is_valid(void);
void boot_mgr_init_if_needed(void);
```

**写入顺序**：先写反码，`__DMB()`，再写原值。读取校验 `(v ^ inv) == 0xFFFFFFFF`。

### 4.3 APP 描述符表（PBL 独占，const）

```c
typedef struct {
    uint32_t base_addr;      /* 向量表起始地址，4KB 对齐 */
    uint32_t size;           /* 区域大小 */
    uint32_t valid_magic;    /* 固定 0x55AA55AA，位于固件头末尾 */
    uint32_t enabled;        /* 1=允许尝试 */
} AppDescriptor_t;

static const AppDescriptor_t g_app_table[] = {
    { 0x00008000UL, 0x00028000UL, 0x55AA55AAUL, 1 },
    { 0x00030000UL, 0x00028000UL, 0x55AA55AAUL, 1 },
    { 0x00058000UL, 0x00027000UL, 0x55AA55AAUL, 1 },
};
#define APP_TABLE_SIZE  (sizeof(g_app_table)/sizeof(g_app_table[0]))
```

### 4.4 持久化状态（可选，P-Flash 保留扇区）

```c
#define BOOT_PERSIST_MAGIC      0x7E7E8181UL
#define BOOT_PERSIST_MAGIC_INV  (~BOOT_PERSIST_MAGIC)

typedef struct {
    uint32_t magic;
    uint32_t magic_inv;
    uint32_t active_app_index;
    uint32_t active_app_index_inv;
    uint32_t attempt_count;
    uint32_t attempt_count_inv;
    uint8_t  pad[8];
} BootPersist_t;
```

> 默认方案仅用 RAM Retention 覆盖软复位场景。若需覆盖掉电复位，启用持久化扇区：PBL 启动时读入 RAM 镜像，跳转前写回；App 仍只清 RAM，Flash 镜像的清零推迟到下次 PBL 启动时执行。

### 4.5 SBL BootTable（SBL 内嵌刷写段表）

> 设计目标：PBL 不读取/不解析刷写段表；SBL 读取自身内嵌的 BootTable 来决定允许擦写哪些 Flash 段。后续只调整刷写段布局时，修改 SBL BootTable 并重新编译 SBL 即可，不需要改 PBL。

```c
#define BOOT_TABLE_MAGIC        0x42543031UL   /* "BT01" */
#define BOOT_TABLE_VERSION      1U
#define BOOT_TABLE_MAX_ENTRIES  8U

typedef struct {
    uint32_t base_addr;      /* 刷写段起始地址，4KB 对齐 */
    uint32_t size;           /* 刷写段大小，4KB 对齐 */
    uint32_t valid_magic;    /* 段末尾有效标记（App 默认 0x55AA55AA） */
    uint32_t enabled;        /* 1=允许 SBL 擦写该段 */
} BootTableEntry_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t entry_count;
    uint32_t reserved;
    BootTableEntry_t entries[BOOT_TABLE_MAX_ENTRIES];
} BootTable_t;
```

实现位置与约束：

- BootTable 定义与只读数据放在 SBL 侧（`boot/sbl/boot_table.c`，接口 `amboot/include/amboot/boot_table.h`），**只链接进 SBL**。
- SBL 的 `flash_service` / `flash_engine` 通过 `boot_table_get()`、`boot_table_find_by_address()` 校验 `0x34 RequestDownload` 目标、`0x31 FF00/FF02` 擦除范围、`flash_engine_program()` 可写范围和 `mark_app_valid` 目标；禁止用 PBL 的 App 描述符表做刷写范围决定。
- PBL 不链接 `sbl/boot_table.c`，不解析 BootTable；PBL 只负责把 SBL 镜像下载到固定 RAM 窗口并校验/跳转。
- PBL 的正常启动 App 候选选择仍使用其极简 App 描述符表（启动策略与刷写段表解耦）；如同时调整 PBL 可启动 App 槽位，则需同步对应启动描述配置与链接脚本，但**刷写分区/段的调整不需要修改 PBL 代码或镜像**。
- `boot_table_is_valid()` 校验魔数、版本、条目数量、4KB 对齐、Flash 范围、PBL/持久化扇区保护与条目互不重叠；越界、非对齐、重叠或试图包含 PBL/持久化扇区的表必须拒绝。
- 新增分段仅需修改 SBL BootTable 条目（`<= 8` 个），保持 4KB 对齐并与对应 App 链接脚本一致；`0x31 FF00/FF02` 的槽位索引即 BootTable 条目索引。

---

## 5. 启动流程（正常路径）

```c
void boot_main(void)
{
    bool need_flash = false;
    uint32_t req, idx, cnt;

    /* ---------- 阶段 1：零外设判断 ---------- */

    if (!boot_mgr_is_valid()) {
        boot_mgr_init_if_needed();      /* 首次上电：初始化结构体 */
    }

    if (boot_mgr_read_pair(&g_boot_mgr.upgrade_request,
                           &g_boot_mgr.upgrade_request_inv, &req)
        && req == BOOT_REQ_UPGRADE) {
        need_flash = true;
    }

    if (!need_flash) {
        int sel = app_select_candidate(&idx, &cnt);  /* 遍历描述符表 */
        if (sel < 0) {
            need_flash = true;          /* 无有效 APP */
        } else if (cnt >= BOOT_MAX_ATTEMPTS) {
            app_mark_exhausted(idx);    /* 耗尽当前候选 */
            need_flash = true;          /* 无下一个候选时停留 */
        } else {
            boot_mgr_write_pair(&g_boot_mgr.attempt_count,
                                &g_boot_mgr.attempt_count_inv, cnt + 1);
            boot_mgr_write_pair(&g_boot_mgr.active_app_index,
                                &g_boot_mgr.active_app_index_inv, idx);
            jump_to_app(g_app_table[idx].base_addr);
            /* 不返回 */
        }
    }

    /* ---------- 阶段 2：刷写模式 ---------- */
    boot_flash_mode_init();             /* 集中初始化外设 */
    boot_flash_mode_loop();             /* 协议循环，永不返回 */
}
```

### 5.1 候选 APP 选择规则

```text
for i in 0 .. APP_TABLE_SIZE-1:
    if !g_app_table[i].enabled: continue
    if !app_signature_valid(i): continue          // 读固件头末尾 0x55AA55AA
    if app_is_exhausted(i): continue              // 已达 BOOT_MAX_ATTEMPTS
    return (i, load_attempt_count(i))             // 选中
return -1                                         // 无候选
```

- 描述符表**按优先级排列**，索引越小优先级越高。
- `app_is_exhausted(i)` 可由持久化状态或 RAM 中的耗尽位图表达；切换候选时 `attempt_count` 清零。
- 若希望每个 APP 独立记忆失败次数，将 `attempt_count` 扩展为 `uint32_t attempt_count[APP_TABLE_SIZE]`，每元素仍配反码。

### 5.2 跳转契约

```c
void jump_to_app(uint32_t app_base)
{
    uint32_t msp   = *(uint32_t*)app_base;
    uint32_t reset = *(uint32_t*)(app_base + 4);
    __disable_irq();
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
    SCB->VTOR = app_base;
    __DSB(); __ISB();
    __set_MSP(msp);
    ((void(*)(void))reset)();
}
```

跳转前**不得**初始化任何外设；不需要关闭外设时钟，因为 PBL 从未打开。

### 5.3 App 侧启动确认

```c
/* App 周期任务 1s 调用一次，只执行一次 */
void app_boot_confirm_task(void)
{
    static bool done = false;
    if (done) return;
    boot_mgr_write_pair(&g_boot_mgr.attempt_count,
                        &g_boot_mgr.attempt_count_inv, 0);
    done = true;
}
```

> 1s 的语义：App 必须撑过看门狗超时与基本外设初始化才视为成功。若 1s 内 HardFault/看门狗复位，`attempt_count` 保持递增值，PBL 下次启动继续累计。

---

## 6. 刷写流程（PBL + RAM SBL）

```text
上位机                     PBL (Flash)                 SBL (RAM)
  │                            │                          │
  │── 进入刷写模式 ───────────▶│ (upgrade_request 或耗尽)
  │                            │ boot_flash_mode_init()
  │◀─ 就绪 ────────────────────│
  │── 传输 SBL 映像 ──────────▶│ 接收 → 复制到 RAM SBL 区
  │                            │ 写 sbl_entry → 跳转 ────▶│
  │                            │                          │ 擦除 APP 区
  │                            │◀──── 返回/完成 ──────────│
  │── 传输 App 固件 ──────────▶│ (由 SBL 或 PBL 写入)
  │                            │ 校验 CRC/签名
  │                            │ 写 0x55AA55AA 生效
  │                            │ 清 upgrade_request
  │                            │ 重置 attempt_count
  │                            │ NVIC_SystemReset()
```

**SBL 约束**：

- SBL 链接地址固定为 `SBL_EXEC_BASE`（`0x1FFF_8000`），位置无关或固定地址均可；
- PBL 通过协议接收 SBL 二进制，**直接写入 RAM**，不经过 Flash 暂存（也可选 FlexNVM 暂存再拷贝）；
- SBL 执行期间 PBL 不取指 P-Flash，避免与擦写操作冲突；
- SBL 完成后通过约定返回码/软中断交还 PBL，或直接触发复位；
- **SBL 独立裁剪构建**：SBL 必须单独链接为仅包含刷写所需模块的镜像，不链接 PBL 启动决策/App 候选选择/App 跳转/SBL 加载器等 PBL 专用代码；PBL 也必须不链接 SBL 刷写引擎与 BootTable（见第 12 节源码清单）。
- **SBL 刷写段表**：SBL 擦写哪些 Flash 段由 SBL 内嵌的 `BootTable` 决定（见 4.5 节），PBL 不读取/不解析该表；后续变更刷写分区时只更新 SBL BootTable 并重编 SBL。

---

## 7. 外设延迟初始化

### 7.1 正常路径禁止清单

阶段 1（判断）中**禁止**出现：

- `PCC->PCCn` 时钟门控使能
- `SCG` 时钟源切换
- `PORT->PCR` 引脚复用配置
- `FlexCAN` / `LPUART` / `LPSPI` 等外设初始化
- `NVIC_EnableIRQ`
- `WDOG` 启动或配置

### 7.2 刷写模式初始化集中点

```c
static void boot_flash_mode_init(void)
{
    hal_clock_init();        /* 仅刷写需要时才切时钟 */
    hal_pinmux_init();       /* 通信引脚复用 */
    hal_comm_init();         /* CAN / UART */
    hal_wdog_init();         /* 刷写期间喂狗 */
    hal_irq_init();          /* 通信中断 */
}
```

### 7.3 启动文件约束

PBL 工程使用**精简启动代码**：

- `SystemInit()` 置空或仅做 FPU 使能、必要 RAM 初始化；
- 不得配置 SCG/PCC/PORT/WDOG；
- 不得将 `VTOR` 写 0 后不再恢复。

---

## 8. HAL / PAL 接口契约

### 8.1 HAL（平台无关接口，L1）

```c
/* Flash */
int  hal_flash_erase(uint32_t addr, uint32_t len);
int  hal_flash_program(uint32_t addr, const uint8_t *data, uint32_t len);
int  hal_flash_read(uint32_t addr, uint8_t *buf, uint32_t len);

/* 系统 */
void hal_system_reset(void);
void hal_disable_irq(void);
void hal_set_vtor(uint32_t base);
void hal_set_msp(uint32_t msp);

/* 看门狗（仅刷写模式调用） */
void hal_wdog_init(void);
void hal_wdog_feed(void);

/* 通信（仅刷写模式调用） */
int  hal_comm_init(void);
int  hal_comm_send(const uint8_t *buf, uint32_t len);
int  hal_comm_recv(uint8_t *buf, uint32_t len, uint32_t timeout_ms);

/* 时钟/引脚（仅刷写模式调用） */
void hal_clock_init(void);
void hal_pinmux_init(void);

/* CRC / 校验 */
uint32_t hal_crc32(const uint8_t *data, uint32_t len);
bool     hal_signature_verify(uint32_t addr, uint32_t len);
```

### 8.2 PAL（S32K144 实现要点，L2）

| 接口 | S32K144 实现要点 |
|---|---|
| `hal_flash_*` | 使用 RTD Flash 驱动；擦写前禁 OCMDR0/1 预取；P-Flash 4KB 扇区、8 字节编程对齐 |
| `hal_set_vtor` | `SCB->VTOR = base`，随后 `__DSB(); __ISB();` |
| `hal_wdog_feed` | `WDOG->CNT = 0xB480A602; WDOG->CNT = 0x28C5F35A;`（按参考手册序列） |
| Retention | 软复位前配置 `SIM->CHIPCTL` 对应 SRAM 保留位 |
| 链接脚本 | PBL/App 各自独立 `.ld`；`BOOT_MGR` 段 `NOLOAD` 固定地址 |
| FlexNVM 分区 | 如需 EEE 存储标志，产线首次刷写时通过 `PGMPART` 完成 |

### 8.3 移植到新 MCU 的检查清单

- [ ] 实现 `hal_flash_*`：确认扇区粒度、编程对齐、擦写时取指约束
- [ ] 确定 PBL/APP 分区基址与大小，更新 `g_app_table`
- [ ] 确认 RAM 中可保留区域（Retention 或备份域），更新 `BOOT_MGR` 地址
- [ ] 确认 SBL 执行区满足取指性能要求（S32K144 用 SRAM_L）
- [ ] 实现 `hal_set_vtor` / `hal_set_msp` / 跳转
- [ ] 提供刷写模式外设初始化序列
- [ ] 验证正常路径下外设寄存器保持复位值
- [ ] 提供 CRC32 与可选签名校验实现
- [ ] 链接脚本双端保留 `BOOT_MGR`，启动文件不覆写 VTOR
- [ ] 掉电场景启用持久化扇区，并实现 PBL 启动读取/跳转前写回

---

## 9. 关键时序与故障处理

| 场景 | 行为 |
|---|---|
| App 1s 内 HardFault / 看门狗复位 | `attempt_count` 保持递增值，PBL 下次启动继续累计 |
| 连续 3 次失败 | `attempt_count == 3`，PBL 标记该 APP 耗尽，切换下一候选或停留刷写模式 |
| 升级中途掉电 | `upgrade_request` 仍有效（双字校验通过），PBL 重启后停留刷写模式等待重传 |
| 刷写完成复位 | PBL 清零 `upgrade_request` 与 `attempt_count`，正常路径跳转新 App |
| BootManager 反码不匹配 | 视为未初始化，PBL 重新初始化结构体，不信任任何字段 |
| 无有效 APP | 停留刷写模式，等待上位机下发 SBL + App |

---

## 10. 目录结构建议

```
amboot/
├── include/amboot/         # 公共头文件与平台配置（boot_table.h 等）
├── core/                  # L3 平台无关核心
│   ├── boot_main.c        # PBL 决策/入口 + 共用刷写模式入口（按 AMBOOT_IS_PBL 裁剪）
│   ├── boot_manager.c
│   ├── app_table.c        # PBL App 候选表（不参与 SBL 刷写范围）
│   ├── boot_jump.c
│   ├── flash_engine.c     # SBL Flash 擦写/校验引擎，使用 BootTable
│   ├── sbl_loader.c
│   ├── boot_persist.c
│   ├── crc32.c
│   └── amboot_app.c
├── pbl/protocol/              # L4
│   ├── isotp.c
│   ├── flash_service.c    # SBL 侧使用 BootTable 校验下载/擦除范围
│   ├── uds_server.c
│   └── boot_protocol.c
├── hal/                   # L1 接口头 + L2 平台适配层
│   └── pal/
│       ├── common/
│       ├── sim/
│       └── s32k144/
├── pbl/                   # PBL 启动文件与链接脚本
├── sbl/                   # SBL 入口、BootTable、启动文件与链接脚本
│   ├── boot_table.c       # SBL 内嵌刷写段表（PBL 不链接）
│   ├── sbl_api.c                # SBL 函数表（待实现）
│   ├── startup_s32k144.S
│   └── s32k144_sbl.ld
├── tests/                 # 主机模拟测试（CTest）
├── CMakeLists.txt         # 主机测试 + S32K144 交叉目标（CMake + GCC）
└── README.md
```

项目统一文档位于仓库根目录 `doc/`（`README.md`、`architecture.md`、`api.md`、`porting-guide.md`、`s32k144-memory.md`、`sbl-build.md`、`solution-evaluation.md`）。

---

## 11. Agent 使用须知

- **修改启动流程前**：确认不引入阶段 1 的外设访问；新增判断若需外设，必须归入 `boot_flash_mode_init()` 之后。
- **新增共享字段**：必须在 `BootManager_t` 中成对定义原值/反码，并使用 `boot_mgr_write_pair` / `boot_mgr_read_pair`。
- **新增 APP 分区**：更新 PBL 启动候选表及对应 App 链接脚本，保持 4KB 对齐，确认描述符表按优先级排序；**SBL 刷写段**只更新 `boot/sbl/boot_table.c` 的 BootTable 条目与对应 App 链接脚本，不得修改 PBL 来适配刷写段变化。
- **保持 SBL 独立裁剪**：SBL 不链接 `app_table.c`、`boot_jump.c`、`sbl_loader.c`、`amboot_app.c`；PBL 不链接 `flash_engine.c` 与 `sbl/boot_table.c`。构建脚本必须显式维护两套源码清单，新增模块时按归属加入对应目标。
- **移植新 MCU**：只改 L1/L2，不修改 L3 逻辑；按 8.3 清单逐项验证。
- **构建方式**：使用 CMake + GCC（主机测试默认 CTest；S32K144 交叉目标使用 `arm-none-eabi-gcc`），不要新增或恢复 Makefile。
- **禁止**：在 App 中直接擦写持久化扇区；在 PBL 正常路径启动看门狗；将 `VTOR` 写 0 后不恢复；在 PBL 中解析/硬编码 SBL 刷写段表。

---

## 12. SBL 独立裁剪与构建目标

为确保 C1 与刷写策略可独立演进，源码按目标裁剪：

| 目标 | 必须包含 | 明确排除 |
|---|---|---|
| PBL（`AMBOOT_PLATFORM_S32K144`） | `pbl/core/app_table.c`、`pbl/core/boot_jump.c`、`pbl/core/boot_main.c`、`common/core/boot_manager.c`、`pbl/core/boot_persist.c`、`boot/pbl/core/crc32.c`、`pbl/core/sbl_loader.c`、`pbl/protocol/*`、PAL | `sbl/flash_engine.c`、`sbl/boot_table.c`、`common/core/amboot_app.c` |
| RAM SBL（`AMBOOT_PLATFORM_S32K144`） | `sbl/boot_table.c`、`sbl/sbl_api.c`、`sbl/flash_engine.c`、`sbl/boot_persist.c`（保存/擦除）、Flash/中断/内存 PAL（不含 `pbl/protocol/*`） | `pbl/core/app_table.c`、`pbl/core/boot_jump.c`、`pbl/core/sbl_loader.c`、`common/core/amboot_app.c` |
| App（`amboot/app`） | `common/core/amboot_app.c`、`common/core/boot_manager.c`、`hal_system` PAL | 全部 bootloader 协议与刷写代码（PBL/SBL 负责） |

- 主机模拟测试同样区分 PBL/SBL 库：`test_uds_sbl` 使用裁剪后的 SBL 源码集合链接，确保 SBL 不依赖 PBL 专属符号。
- SBL 链接窗口 `0x1FFF8000` 大小 16 KB；新增 SBL 模块后需检查 `.text + .rodata + .data + .bss` 不超过 16 KB。
- CMake 目标：`arm-pbl`、`arm-sbl`；主机测试由 CTest 执行。App 工程位于 `amboot/app`。

---

## 13. Subagent 并行实现约定

实现新需求或跨模块修改时，应将工作拆分为互不重叠的子任务并行推进，并在主代理侧统一集成与验证：

| Subagent 任务 | 负责范围 | 交付与约束 |
|---|---|---|
| 架构/文档 | `.agent/agent.md`、根目录 `doc/*`、`amboot/README.md` | 记录软件架构、API、移植、S32K144 内存方案、SBL 独立编译/生产 BIN、BootTable、CMake 构建与验证步骤；不修改核心代码 |
| 核心/启动 | `core/`、`include/amboot/` | 保持 C1–C8；不引入平台头文件；核心不链接 BootTable 到 PBL |
| SBL/BootTable/PAL | `sbl/`、`hal/pal/`、`hal/pal/s32k144/` | SBL 独立裁剪源码清单；BootTable 仅在 SBL；S32K144 寄存器实现与链接脚本 |
| 协议/UDS | `pbl/protocol/` | BootTable 范围校验收口在 SBL 侧；PBL 不解析 BootTable；保持 UDS 行为与测试 |
| 测试 | `tests/` | 覆盖 BootTable 校验、PBL/SBL 裁剪链接、刷写流程、零外设路径、BootManager、ISO-TP；只改 tests |
| 构建集成 | `CMakeLists.txt` | CMake + GCC 主机测试与 ARM 交叉目标；不得恢复 Makefile；验证两套裁剪源码清单 |

并行实现要求：
- 每个 subagent 只修改自己负责的文件范围，禁止跨范围改写；主代理负责最终 review、冲突合并和全量测试。
- 涉及 BootTable 接口（`boot_table.h`）变更时，先由主代理确定接口，再并行分派测试与文档任务。
- 交叉工具链不可用时，主机测试必须全部通过，并对 S32K144 源码做 ARM 语法/汇编检查；交付说明需明确未上板验证项。
- 每次完成实现后，将新增约束、接口变更与验证结果同步写入本文件，避免架构文档与实现漂移。
