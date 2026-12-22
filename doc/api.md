# aboot API 参考

本文档列出 `aboot` 的公共 API、HAL 接口、协议 API 与配置宏。所有接口为 C99，禁止动态内存分配；除特别说明外，返回 `0` 表示成功，负值表示失败。

平台选择宏：

- `ABOOT_PLATFORM_S32K144`：S32K144 目标平台；
- `ABOOT_PLATFORM_SIM`：主机模拟平台；
- `ABOOT_TARGET_SBL`：构建 RAM SBL 时定义，使 `ABOOT_IS_PBL == 0`；未定义时为 PBL（`ABOOT_IS_PBL == 1`）。

---

## 1. 编译期配置宏

头文件：`aboot/include/aboot/aboot_config.h`、`aboot_config_s32k144.h`、`aboot_config_sim.h`。

### 1.1 通用配置（`aboot_config.h`）

| 宏 | 默认值 | 说明 |
|---|---|---|
| `ABOOT_BOOT_MGR_STRUCT_MAGIC` / `_INV` | `0xA5A55A5A` / 取反 | BootManager 结构魔法与反码 |
| `ABOOT_BOOT_REQ_NONE` / `ABOOT_BOOT_REQ_UPGRADE` | `0x0` / `0x5A5AA5A5` | 升级请求值 |
| `ABOOT_BOOT_RESET_RSP_NONE/HARD/KEY_OFF_ON/SOFT` | `0` / `1` / `2` / `3` | 待由 PBL 补发的 `0x11` 正响应子功能；值即 UDS reset 子功能字节 |
| `ABOOT_BOOT_MAX_ATTEMPTS` | `3` | 连续失败上限 |
| `ABOOT_BOOT_MGR_INVALID_APP` | `0xFFFFFFFF` | 无效 App 索引 |
| `ABOOT_BOOT_MGR_SIZE` | `64` | BootManager 区域大小 |
| `ABOOT_MAX_APPS` | `8` | 全局最大 App 槽位数 |
| `ABOOT_APP_VALID_MAGIC` | `0x55AA55AA` | App 槽位末尾有效魔法 |
| `ABOOT_APP_VECTOR_WORDS` | `2` | 向量表校验字数（MSP、PC） |
| `ABOOT_PERSIST_ENABLED` | `0` | 是否启用 Flash 持久化镜像（默认关闭） |
| `ABOOT_PERSIST_MAGIC` / `_INV` | `0x7E7E8181` / 取反 | 持久化镜像魔数 |
| `ABOOT_TP_BUFFER_SIZE` | `4096` | ISO-TP 接收缓冲大小 |
| `ABOOT_CAN_REQUEST_ID` | `0x7DF` | 默认请求 CAN ID |
| `ABOOT_CAN_RESPONSE_ID` | `0x7CF` | 默认响应 CAN ID |
| `ABOOT_CAN_EXTENDED` | `0` | 是否扩展帧 |
| `ABOOT_CAN_FD_ENABLED` | `0` | 是否启用 CAN-FD ISO-TP（S32K144 PAL 当前为经典 CAN） |
| `ABOOT_UDS_S3_TIMEOUT_MS` | `5000` | S3 会话超时 |
| `ABOOT_UDS_P2_TIMEOUT_MS` | `50` | P2 时间参数（预留/工具使用） |
| `ABOOT_UDS_P2_STAR_TIMEOUT_MS` | `5000` | P2* 时间参数 |
| `ABOOT_UDS_MAX_BLOCK_LENGTH` | `1024` | `0x36` 最大数据长度 |
| `ABOOT_SECURITY_SEED` | `0x12345678` | 安全访问占位种子（生产必须替换） |
| `ABOOT_SECURITY_KEY_MASK` | `0xA5A55A5A` | 占位 Key 异或掩码 |
| `ABOOT_REQUIRE_DOWNLOAD_CRC` | `0` | 是否强制 `0x37` 携带 4 字节大端 CRC |
| `ABOOT_AUTO_ERASE_ON_DOWNLOAD` | `1` | `0x34` 是否自动擦除目标段 |
| `ABOOT_IS_PBL` | 由 `ABOOT_TARGET_SBL` 决定 | `1`=PBL，`0`=SBL |
| `ABOOT_FLASH_TIMEOUT_LOOPS` | `2000000` | Flash 命令忙等超时循环数 |
| `ABOOT_CAN_TIMEOUT_LOOPS` | `2000000` | CAN 忙等超时循环数 |
| `ABOOT_WDOG_ENABLE` | `0` | 刷写模式是否启用看门狗 |

### 1.2 平台配置（`aboot_config_s32k144.h`）

| 宏 | 值 | 说明 |
|---|---|---|
| `ABOOT_PLATFORM_NAME` | `"S32K144"` | 平台名称 |
| `ABOOT_FLASH_BASE/SIZE` | `0x00000000` / `0x80000` | 512 KB P-Flash |
| `ABOOT_FLASH_SECTOR_SIZE` | `0x1000` | 4 KB 扇区 |
| `ABOOT_FLASH_WRITE_ALIGN` | `8` | 8 字节短语编程 |
| `ABOOT_PBL_BASE/SIZE` | `0x00000000` / `0xC000` | PBL 48 KB |
| `ABOOT_APP_COUNT` | `3` | APP0/APP1/APP2 |
| `ABOOT_APP0_BASE/SIZE` | `0xC000` / `0x28000` | APP0 160 KB |
| `ABOOT_APP1_BASE/SIZE` | `0x34000` / `0x28000` | APP1 160 KB |
| `ABOOT_APP2_BASE/SIZE` | `0x5C000` / `0x23000` | APP2 140 KB |
| `ABOOT_PERSIST_ADDR/SIZE` | `0x7F000` / `0x1000` | 持久化扇区 |
| `ABOOT_BOOT_MGR_ADDR/SIZE` | `0x20000000` / `64` | BootManager 共享区 |
| `ABOOT_RAM_L_BASE/SIZE` | `0x1FFF8000` / `0x8000` | SRAM_L 32 KB |
| `ABOOT_RAM_U_BASE/SIZE` | `0x20000000` / `0x8000` | SRAM_U 32 KB |
| `ABOOT_SBL_BASE/SIZE` | `0x1FFF8000` / `0x4000` | SBL 执行窗口 16 KB |
| `ABOOT_CPU_CLOCK_HZ` / `ABOOT_BUS_CLOCK_HZ` | `8000000` / `8000000` | SIRC 8 MHz |

---

## 2. 核心 API（L3）

### 2.1 启动入口与决策：`aboot/boot_main.h`

```c
typedef enum {
    ABOOT_DECISION_JUMP = 0,
    ABOOT_DECISION_FLASH
} aboot_boot_decision_t;

aboot_boot_decision_t boot_decide(uint32_t *app_index);
void boot_main(void);
void boot_flash_mode_init(void);
void boot_main_init(void);
void boot_main_step(void);
aboot_boot_state_t boot_main_get_state(void);
void boot_flash_mode_step(void);
```

| 接口 | 说明 |
|---|---|
| `boot_decide(uint32_t *app_index)` | PBL 专用纯决策函数：检查升级请求、遍历 App 候选表、更新 `attempt_count` / `active_app_index`；返回 `ABOOT_DECISION_JUMP` 时写入选中的 `*app_index`，返回 `ABOOT_DECISION_FLASH` 表示进入刷写模式。不执行跳转 |
| `boot_main(void)` | PBL 完整启动流程：检查/初始化 BootManager、调用 `hal_retention_prepare()`、决策跳转 App 或进入刷写模式；成功跳转/进入刷写循环后不返回。仅 PBL 编译 |
| `boot_flash_mode_init(void)` | 唯一外设初始化集中点：时钟、引脚、时间、中断、Flash、CAN、看门狗初始化；PBL/SBL 共用 |
| `boot_main_step(void)` | 状态机一次 tick：窗口内检查升级标志，窗口结束决策并跳转，或进入刷写模式后每 tick 喂狗与协议轮询 |
| `boot_flash_mode_step(void)` | 刷写模式单 tick：喂狗并执行协议轮询 |

### 2.2 App 跳转：`aboot/boot_jump.h`

```c
int boot_jump_to_app(uint32_t app_index);
```

校验 App 槽位向量表（MSP 对齐/落在合法 RAM，PC 为 Thumb 地址且属于该槽位），执行关中断、VTOR、DMB/ISB、MSP、跳转。成功不返回；向量表非法返回负值。

### 2.3 BootManager：`aboot/boot_manager.h`

结构体固定 64 字节，每个控制字段成对保存原值与按位取反：

```c
typedef struct {
    uint32_t struct_magic;
    uint32_t struct_magic_inv;
    uint32_t upgrade_request;
    uint32_t upgrade_request_inv;
    uint32_t active_app_index;
    uint32_t active_app_index_inv;
    uint32_t attempt_count;
    uint32_t attempt_count_inv;
    uint32_t reset_response;
    uint32_t reset_response_inv;
    uint32_t reserved[6];
} BootManager_t;

extern volatile BootManager_t g_boot_mgr;
```

| 接口 | 说明 |
|---|---|
| `void boot_mgr_write_pair(volatile uint32_t *field, volatile uint32_t *inv, uint32_t value)` | 先写反码，`hal_dmb()`，再写原值，`hal_dmb()` |
| `bool boot_mgr_read_pair(const volatile uint32_t *field, const volatile uint32_t *inv, uint32_t *value)` | 读原值/反码并校验异或等于 `0xFFFFFFFF`；成功输出 `*value` |
| `bool boot_mgr_is_valid(void)` | 结构魔数成对有效 |
| `void boot_mgr_init(void)` | 写入默认值并最后发布结构魔数 |
| `void boot_mgr_init_if_needed(void)` | 无效则重建；有效则逐字段定点修复非法值 |
| `bool boot_mgr_get_upgrade_request(uint32_t *request)` / `bool boot_mgr_set_upgrade_request(uint32_t request)` | 读取/设置升级请求（仅 `NONE`/`UPGRADE` 合法） |
| `bool boot_mgr_get_active_app(uint32_t *index)` / `bool boot_mgr_set_active_app(uint32_t index)` | 读取/设置当前尝试 App 索引（`INVALID` 或 `< ABOOT_APP_COUNT`） |
| `bool boot_mgr_get_attempt_count(uint32_t *count)` / `bool boot_mgr_set_attempt_count(uint32_t count)` | 读取/设置失败计数（`0..ABOOT_BOOT_MAX_ATTEMPTS`） |
| `bool boot_mgr_get_reset_response(uint32_t *response)` / `bool boot_mgr_set_reset_response(uint32_t response)` | 读取/设置待发 `0x51` 子功能（仅 `NONE`/`HARD`/`KEY_OFF_ON`/`SOFT` 合法） |
| `void boot_mgr_clear_upgrade_request(void)` | 置升级请求为 `NONE` 并清除 `reset_response` |
| `void boot_mgr_clear_reset_response(void)` | 置 `reset_response` 为 `NONE` |
| `void boot_mgr_reset_attempts(void)` | 清零 `attempt_count` |

### 2.4 PBL App 描述符表：`aboot/app_table.h`

```c
typedef struct {
    uint32_t base_addr;
    uint32_t size;
    uint32_t valid_magic;
    uint32_t enabled;
} AppDescriptor_t;
```

| 接口 | 说明 |
|---|---|
| `bool app_table_init(void)` | 校验启用的描述符：扇区对齐、Flash 范围内、位于 PBL 之后、不与持久化扇区/其他槽位重叠；失败后所有决策进入刷写模式 |
| `uint32_t app_table_count(void)` | 描述符数量 |
| `const AppDescriptor_t *app_table_get(uint32_t index)` | 获取描述符（越界返回 `NULL`） |
| `bool app_signature_valid(uint32_t index)` | 读取 `base_addr + size - 4` 校验有效魔法 |
| `bool app_vector_valid(uint32_t index)` | 校验前 8 字节向量表（MSP/PC） |
| `bool app_is_valid(uint32_t index)` | 启用 + 签名 + 向量表均有效 |
| `int32_t app_select_candidate(uint32_t *index, uint32_t *attempt_count)` | 按优先级选择候选；选中当前 active App 时输出保存的尝试次数，否则输出 0；无候选返回 `-1` |
| `void app_mark_exhausted(uint32_t index)` / `void app_clear_exhausted(uint32_t index)` / `bool app_is_exhausted(uint32_t index)` / `void app_table_reset_exhausted(void)` | 管理本次上电周期的耗尽位图 |
| `bool app_find_by_address(uint32_t addr, uint32_t len, uint32_t *index)` | 查找地址范围所属的启用槽位 |

### 2.5 SBL BootTable：`aboot/boot_table.h`

> 仅 SBL 链接和读取；PBL 不链接 `sbl/boot_table.c`、不解析 BootTable。

```c
#define ABOOT_BOOT_TABLE_MAGIC        0x42543031UL /* "BT01" */
#define ABOOT_BOOT_TABLE_VERSION      1U
#define ABOOT_BOOT_TABLE_MAX_ENTRIES  8U

typedef struct {
    uint32_t base_addr;
    uint32_t size;
    uint32_t valid_magic;
    uint32_t enabled;
} BootTableEntry_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t entry_count;
    uint32_t reserved;
    BootTableEntry_t entries[ABOOT_BOOT_TABLE_MAX_ENTRIES];
} BootTable_t;
```

| 接口 | 说明 |
|---|---|
| `const BootTable_t *boot_table_get_instance(void)` | 获取 SBL 内嵌只读 BootTable 指针 |
| `bool boot_table_is_valid(void)` | 校验魔数/版本/条目数/4 KB 对齐/Flash 范围/PBL 与持久化保护/条目互不重叠 |
| `uint32_t boot_table_count(void)` | 表有效时的条目数，否则返回 0 |
| `const BootTableEntry_t *boot_table_get(uint32_t index)` | 获取指定 enabled 条目；越界或 disabled 返回 `NULL` |
| `bool boot_table_find_by_address(uint32_t addr, uint32_t len, uint32_t *index)` | 查找 `[addr, addr+len)` 完整落入的 enabled 刷写段，输出条目索引 |

`0x31 FF00/FF02` 的槽位索引即 BootTable 条目索引。默认条目：APP0/APP1/APP2，与 S32K144 内存布局一致；修改 `aboot/sbl/boot_table.c` 即可调整 SBL 可刷写段，PBL 无需修改。

### 2.6 Flash 引擎：`aboot/flash_engine.h`

```c
int flash_engine_erase(uint32_t addr, uint32_t len);
int flash_engine_program(uint32_t addr, const uint8_t *data, uint32_t len);
int flash_engine_read(uint32_t addr, uint8_t *buf, uint32_t len);
int flash_engine_verify(uint32_t addr, const uint8_t *data, uint32_t len);
int flash_engine_crc(uint32_t addr, uint32_t len, uint32_t *crc_out);
int flash_engine_erase_app(uint32_t index);
int flash_engine_mark_app_valid(uint32_t index);
```

| 接口 | 说明 |
|---|---|
| `flash_engine_erase(addr, len)` | 将范围对齐到扇区并对齐后的范围重新检查，仅允许擦除 SBL BootTable 中 enabled 段；调用 `hal_flash_prepare()` |
| `flash_engine_program(addr, data, len)` | 要求 `addr` 和 `len` 均按 `ABOOT_FLASH_WRITE_ALIGN`（8 字节）对齐，范围完整落入 enabled 段 |
| `flash_engine_read(addr, buf, len)` | Flash 内存映射读取（全 Flash 范围允许读） |
| `flash_engine_verify(addr, data, len)` | 256 字节分块比对，返回 0 匹配，`-2` 数据不一致 |
| `flash_engine_crc(addr, len, crc_out)` | 分块计算 IEEE 802.3 CRC32 并写入 `*crc_out` |
| `flash_engine_erase_app(index)` | 按 BootTable 条目擦除整个刷写段 |
| `flash_engine_mark_app_valid(index)` | 在 `base + size - 8` 写入 8 字节短语 `{0xFFFFFFFF, valid_magic}`（`valid_magic` 位于 `slot_end - 4`） |

该模块是 SBL 专用，PBL 构建不包含 `core/flash_engine.c`。

### 2.7 SBL RAM 加载器：`aboot/sbl_loader.h`

```c
typedef enum {
    SBL_LOADER_IDLE = 0,
    SBL_LOADER_RECEIVING,
    SBL_LOADER_READY
} sbl_loader_state_t;

int sbl_loader_begin(uint32_t size);
int sbl_loader_write(uint32_t offset, const uint8_t *data, uint32_t len);
int sbl_loader_validate(uint32_t expected_crc, bool has_crc);
void sbl_loader_jump(void);
void sbl_loader_abort(void);
sbl_loader_state_t sbl_loader_get_state(void);
uint32_t sbl_loader_get_received(void);
```

| 接口 | 说明 |
|---|---|
| `sbl_loader_begin(size)` | 开始接收；要求 `8 <= size <= ABOOT_SBL_SIZE`（S32K144 为 16 KB） |
| `sbl_loader_write(offset, data, len)` | 严格顺序写入（`offset == received`），直接通过 `hal_ram_write()` 写 SRAM_L，并累计 CRC32 |
| `sbl_loader_validate(expected_crc, has_crc)` | 要求状态 `READY` 且接收完整；`has_crc` 时校验 CRC；校验向量表 MSP/PC 是否落在合法 RAM/SBL 窗口 |
| `sbl_loader_jump(void)` | 再次校验 MSP/PC，关中断、设置 VTOR=ABOOT_SBL_BASE、DMB/ISB、MSP、跳转；不返回 |
| `sbl_loader_abort(void)` | 回到 IDLE 并清空接收状态 |
| `sbl_loader_get_state/get_received` | 查询当前状态/已接收字节数（用于诊断/测试） |

### 2.8 持久化镜像（可选）：`aboot/boot_persist.h`

```c
typedef struct {
    uint32_t magic;
    uint32_t magic_inv;
    uint32_t active_app_index;
    uint32_t active_app_index_inv;
    uint32_t attempt_count;
    uint32_t attempt_count_inv;
    uint8_t  pad[8];
} BootPersist_t;

bool boot_persist_is_valid(void);
bool boot_persist_load(void);
bool boot_persist_save(void);
bool boot_persist_erase(void);
```

默认 `ABOOT_PERSIST_ENABLED=0`，函数返回 `false`。启用后使用 `ABOOT_PERSIST_ADDR` 扇区：PBL 在 RAM BootManager 无效时只读加载；保存/擦除仅允许在 RAM SBL 中调用（`0x11` 复位前保存）。

### 2.9 CRC32：`aboot/crc32.h`

```c
#define ABOOT_CRC32_INIT  0xFFFFFFFFUL
uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len);
uint32_t crc32_final(uint32_t crc);
uint32_t crc32_compute(const uint8_t *data, uint32_t len);
```

IEEE 802.3 反射多项式 `0xEDB88320`，初值/终值异或 `0xFFFFFFFF`，与常见 CRC-32/ISO-HDLC 一致。

### 2.10 App 集成与协议入口

```c
/* aboot/aboot_app.h */
void aboot_app_boot_confirm(void);     /* 启动稳定运行 1s 后调用一次，清零 attempt_count */
void aboot_app_request_upgrade(void);   /* 置 upgrade_request = UPGRADE 并清除待发 0x51，随后由 App 软复位 */
void aboot_app_request_reset_to_boot(uint32_t reset_type); /* 置 upgrade_request = UPGRADE 并登记待发 0x51 <sub>，由 PBL 复位后发送 */

/* aboot/boot_protocol.h */
void boot_protocol_init(void);
void boot_protocol_poll(void);
```

App 集成要求：

1. 链接 `core/boot_manager.c`、`core/aboot_app.c` 以及平台 `hal_system`（提供 `hal_dmb()`）。
2. 链接脚本必须声明与 PBL 完全一致的 `BOOT_MGR` 区域（`0x20000000`，64 B），以 `.boot_mgr (NOLOAD)` 承载 `g_boot_mgr`，从 `.bss`/栈排除。
3. App 启动文件必须把 `SCB->VTOR` 设置为自身槽位基址（例如 APP0 `0x0000C000`），禁止写 0 后不恢复。
4. App 不得擦写 Flash/持久化扇区；只通过 BootManager 请求升级后复位。

---

## 3. HAL 接口（L1）

所有平台实现位于 `aboot/hal/pal/<platform>/`；除 `hal_clock_init` / `hal_pinmux_init` / `hal_comm_init` / `hal_time_init` / `hal_irq_init` / `hal_wdog_init` / `hal_flash_init` 仅允许在刷写模式入口调用外，正常启动路径只能使用核心寄存器控制与只读 Flash/RAM 校验接口。

### 3.1 Flash：`hal/hal_flash.h`

```c
typedef struct {
    uint32_t base;
    uint32_t size;
    uint32_t sector_size;
    uint32_t write_align;
} hal_flash_info_t;

int hal_flash_init(void);
int hal_flash_erase(uint32_t addr, uint32_t len);
int hal_flash_program(uint32_t addr, const uint8_t *data, uint32_t len);
int hal_flash_read(uint32_t addr, uint8_t *buf, uint32_t len);
const hal_flash_info_t *hal_flash_info(void);
void hal_flash_prepare(void);
```

| 接口 | 说明 |
|---|---|
| `hal_flash_init` | 初始化 Flash 控制器（仅刷写模式） |
| `hal_flash_erase` | 擦除按扇区对齐的范围；S32K144 要求 `/4KB`，FTFC 命令 `0x09` |
| `hal_flash_program` | 编程数据；S32K144 要求地址和长度均为 8 字节倍数，FTFC 命令 `0x07` |
| `hal_flash_read` | 只读访问（正常启动路径可读取向量/魔法，不得有副作用） |
| `hal_flash_info` | 返回静态几何信息，供 App 表/BootTable/Flash 引擎校验 |
| `hal_flash_prepare` | 擦写前钩子；S32K144 关闭 MSCM OCMDR0/1 预取 |

### 3.2 系统控制：`hal/hal_system.h`

```c
void hal_disable_irq(void);
void hal_enable_irq(void);
void hal_set_vtor(uint32_t base);
void hal_set_msp(uint32_t msp);
void hal_branch_to(uint32_t pc) ABOOT_NORETURN;
void hal_system_reset(void) ABOOT_NORETURN;
void hal_dmb(void);
void hal_isb(void);
void hal_retention_prepare(void);
```

| 接口 | 说明 |
|---|---|
| `hal_disable_irq` / `hal_enable_irq` | 全局中断屏蔽/开启 |
| `hal_set_vtor(base)` | 设置 `SCB->VTOR`；Cortex-M 写后需 `DSB/ISB` |
| `hal_set_msp(msp)` | 设置主栈指针 |
| `hal_branch_to(pc)` | 跳转不返回（保持 Thumb 位） |
| `hal_system_reset()` | 系统复位不返回（Cortex-M 写 AIRCR SYSRESETREQ） |
| `hal_dmb` / `hal_isb` | 数据/指令屏障 |
| `hal_retention_prepare()` | 配置跨复位 SRAM 保留；S32K144 清零 `SIM->CHIPCTL.SRAMU_RETEN`（bit20），正常路径可安全调用 |

### 3.3 时钟与引脚：`hal/hal_clock.h`、`hal/hal_pinmux.h`

```c
void hal_clock_init(void);
uint32_t hal_clock_get_cpu_hz(void);
uint32_t hal_clock_get_bus_hz(void);
void hal_pinmux_init(void);
```

仅刷写模式调用；S32K144 使用 SIRC 8 MHz，CPU/总线分频 `/1`，并使能 FTFC、FlexCAN0、PORTA/D/E 的 PCC 时钟门控；引脚配置 PTE4/PTE5 ALT5 与 PTD0、PTE0 GPIO 输出低（TJA1050 STB，低电平=正常收发）。

### 3.4 通信：`hal/hal_comm.h`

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
int hal_comm_recv(hal_comm_frame_t *out, uint32_t timeout_ms);

/* Identifier + payload-buffer interface (inline, built on the two calls above). */
int hal_comm_send_raw(uint32_t id, bool extended,
                      const uint8_t *data, uint8_t len, uint32_t timeout_ms);
int hal_comm_recv_raw(uint32_t *id, bool *extended,
                      uint8_t *data, uint8_t *len, uint32_t timeout_ms);
```

| 接口 | 说明 |
|---|---|
| `hal_comm_init()` | 初始化诊断传输（S32K144：FlexCAN0 轮询，500 kbps 经典 CAN） |
| `hal_comm_send(frame, timeout_ms)` | 发送一帧；返回 0 成功，负值失败/超时 |
| `hal_comm_recv(frame, timeout_ms)` | 接收一帧；`timeout_ms == 0` 时非阻塞立即返回，无帧返回负值；`>0` 时等待 |
| `hal_comm_send_raw(id, extended, data, len, timeout_ms)` | 按 CAN ID 与数据缓冲区发送一帧（`len` 0..8，标准帧 ID ≤ 0x7FF，扩展帧 ID ≤ 0x1FFFFFFF）；返回 0 成功，-1 参数错误或失败 |
| `hal_comm_recv_raw(&id, &extended, data, &len, timeout_ms)` | 接收一帧并返回 ID、帧格式、DLC 与数据；`data` 至少 8 字节；返回 0 表示收到帧，-1 表示超时或参数错误 |

### 3.5 时间与看门狗：`hal/hal_time.h`、`hal/hal_wdog.h`

```c
void hal_time_init(void);
uint32_t hal_time_get_ms(void);
void hal_time_delay_ms(uint32_t ms);
void hal_wdog_init(void);
void hal_wdog_feed(void);
```

仅刷写模式使用。S32K144 时基使用 SysTick 1 ms 轮询（无中断）；看门狗由 `ABOOT_WDOG_ENABLE` 控制，默认禁用且 `feed` 为空操作。

### 3.6 中断控制器：`hal/hal_irq.h`

```c
void hal_irq_init(void);
```

仅刷写模式调用；当前轮询方案保持全局中断屏蔽，无 NVIC 外设中断使能。

### 3.7 内存访问：`hal/hal_memory.h`

```c
int hal_ram_write(uint32_t addr, const uint8_t *data, uint32_t len);
int hal_ram_read(uint32_t addr, uint8_t *buf, uint32_t len);
bool hal_ram_range_valid(uint32_t addr, uint32_t len);
```

`hal_ram_range_valid` 必须按独立 RAM 区域分别校验（S32K144 分别校验 SRAM_L 与 SRAM_U，拒绝跨边界范围与零长度）。

### 3.8 CRC：`hal/hal_crc.h`

```c
uint32_t hal_crc32(const uint8_t *data, uint32_t len);
```

默认由 `hal/pal/common/hal_crc_sw.c` 调用软件 CRC32；平台可覆盖为硬件 CRC（需保证 IEEE 802.3 位序/初值/终值一致）。

---

## 4. 协议 API（L4）

### 4.1 ISO-TP：`protocol/isotp.h`

```c
typedef enum {
    ISOTP_RX_IDLE = 0,
    ISOTP_RX_IN_PROGRESS,
    ISOTP_RX_COMPLETE
} isotp_rx_state_t;

typedef struct {
    uint32_t rx_id;
    uint32_t tx_id;
    bool extended;
    bool fd;
    uint8_t rx_buf[ABOOT_TP_BUFFER_SIZE];
    uint32_t rx_len;
    uint32_t rx_pos;
    uint8_t rx_sn;
    uint8_t rx_state;
    uint32_t rx_last_ms;
} isotp_channel_t;

void isotp_init(isotp_channel_t *channel, uint32_t rx_id, uint32_t tx_id,
                bool extended, bool fd);
void isotp_poll(isotp_channel_t *channel);
bool isotp_rx_ready(const isotp_channel_t *channel);
int isotp_recv(isotp_channel_t *channel, uint8_t *data, uint32_t *len,
               uint32_t timeout_ms);
int isotp_send(isotp_channel_t *channel, const uint8_t *data, uint32_t len,
               uint32_t timeout_ms);
void isotp_reset(isotp_channel_t *channel);
```

- 支持经典 CAN（8 字节帧，SF 最多 7 字节，FF 12 位长度，CF 最多 7 字节）与可选 CAN-FD（64 字节帧，SF 1 字节头 <=7 或 2 字节 `[0x00,len]` 8..62，FF 4 字节长度，CF 最多 63 字节）。
- 接收为非阻塞状态机（`isotp_poll` 驱动）；发送为阻塞流程（FF → 等待 FC → 按 BS 分块 CF，遵守 STmin）。
- `isotp_recv(..., timeout_ms=0)` 完成一次轮询后立即返回；`timeout_ms>0` 时按毫秒等待完成。

### 4.2 Flash 服务：`protocol/flash_service.h`

```c
typedef enum {
    FLASH_SERVICE_OK = 0,
    FLASH_SERVICE_ERR_PARAM = -1,
    FLASH_SERVICE_ERR_SEQUENCE = -2,
    FLASH_SERVICE_ERR_RANGE = -3,
    FLASH_SERVICE_ERR_BSC = -4,
    FLASH_SERVICE_ERR_CRC = -5,
    FLASH_SERVICE_ERR_FLASH = -6
} flash_service_result_t;

void flash_service_init(void);
void flash_service_abort(void);
bool flash_service_download_active(void);
uint32_t flash_service_get_expected_bsc(void);
uint32_t flash_service_get_received(void);

flash_service_result_t flash_service_check_download(uint32_t addr,
                                                    uint32_t len,
                                                    uint32_t *slot_index);
flash_service_result_t flash_service_begin_download(uint32_t addr,
                                                    uint32_t len,
                                                    bool erase);
flash_service_result_t flash_service_transfer(uint8_t bsc,
                                              const uint8_t *data,
                                              uint32_t len);
flash_service_result_t flash_service_transfer_exit(const uint8_t *crc,
                                                   uint32_t crc_len,
                                                   uint32_t *crc_out);
flash_service_result_t flash_service_finalize(const uint8_t *crc,
                                              uint32_t crc_len);
flash_service_result_t flash_service_erase(const uint8_t *params,
                                           uint32_t params_len);
```

| 接口 | 说明 |
|---|---|
| `flash_service_check_download` | PBL 校验目标为 SBL RAM 窗口 `0x1FFF8000`；SBL 校验目标为 BootTable enabled 段起始且长度不越界 |
| `flash_service_begin_download` | 重置下载上下文，PBL 调用 `sbl_loader_begin`；SBL 可选自动擦除目标段 |
| `flash_service_transfer` | 校验 BSC 递增序号与剩余长度；PBL 顺序写 RAM；SBL 暂存满 8 字节短语编程到 Flash，并累计 CRC32 |
| `flash_service_transfer_exit` | 要求接收完整；校验可选 4 字节大端 CRC；PBL 校验 SBL 向量表；SBL 将尾部不足 8 字节补 `0xFF` 编程 |
| `flash_service_finalize` | PBL 重新校验 SBL 并准备好延迟跳转；SBL 校验 Flash CRC、写 App 有效魔法短语、清除升级请求并重置尝试计数 |
| `flash_service_erase` | PBL 返回范围错误（由 UDS 映射为 NRC 0x22）；SBL 按可选参数擦除指定或全部 enabled BootTable 段 |

### 4.3 UDS 服务：`protocol/uds_server.h`

```c
void uds_server_init(void);
void uds_server_poll(void);
```

通过 `boot_protocol_init/poll` 调用。当前支持服务：

| SID | 服务 | 会话/安全要求 | 说明 |
|---|---|---|---|
| `0x10` | DiagnosticSessionControl | 所有会话，无安全 | 支持默认 `0x01`、编程 `0x02`、扩展 `0x03`；支持抑制正响应位 `0x80` |
| `0x11` | ECUReset | 编程会话 + 安全等级 1 | 支持 `0x01/0x02/0x03`；正响应后延迟复位（SBL 若启用持久化先保存）；PBL 启动时若 BootManager `reset_response` 非 `NONE`，在 `uds_server_init()` 发送一次 `0x51 <sub>` 并清除（App 延迟响应） |
| `0x22` | ReadDataByIdentifier | 所有会话，无安全 | DID：`F180`/`F186`/`F189`/`F190`/`F195` |
| `0x27` | SecurityAccess | 仅编程会话 | 占位算法：seed=`0x12345678`，key=`seed ^ 0xA5A55A5A`；生产必须替换 |
| `0x31` | RoutineControl | 编程会话 + 安全等级 1 | `0xFF00` 擦除（可选段索引/全部）、`0xFF01` Finalize/CRC、`0xFF02` 擦除 App 段；正响应 `[0x71, sub, ridHi, ridLo, 0x00]` |
| `0x34` | RequestDownload | 编程会话 + 安全等级 1 | 数据格式 `0x00`，地址/长度格式标识；正响应 `[0x74, 0x20, maxBlockHi, maxBlockLo]`，maxBlock=`0x0402`；SBL 自动擦除时先发 NRC `0x78` |
| `0x36` | TransferData | 编程会话 + 安全等级 1 | BSC 从 1 递增；数据长度不超过 `ABOOT_UDS_MAX_BLOCK_LENGTH`+2 请求字节 |
| `0x37` | RequestTransferExit | 编程会话 + 安全等级 1 | 接收完整后完成；可选 4 字节大端 CRC32 |
| `0x3E` | TesterPresent | 所有会话，无安全 | 子功能 `0x00`，重启 S3 定时器，支持抑制正响应 |

常用负响应码：`0x11` 服务不支持、`0x12` 子功能不支持、`0x13` 长度错误、`0x22` 条件不满足（PBL 拒绝擦除例程）、`0x24` 请求顺序错误、`0x31` 请求超范围、`0x33` 安全拒绝、`0x35` 无效 Key、`0x71` 传输挂起、`0x72` 通用编程失败、`0x73` BSC 错误、`0x78` 响应挂起、`0x7F` 当前会话不支持。

---

## 5. S32K144 PAL 内部接口说明

`aboot/hal/pal/s32k144/` 提供 `hal/*` 的具体实现，不直接暴露给核心：

- `s32k144_regs.h`：自包含寄存器基址、字段位定义（不依赖 NXP SDK，不在核心引用）。
- `hal_clock_s32k144.c`：SIRC 8 MHz、RCCR 分频 `/1`、PCC 门控（FTFC/FlexCAN0/PORTA/PORTD/PORTE）。
- `hal_pinmux_s32k144.c`：PTE4/PTE5 ALT5 CAN 引脚，PTD0、PTE0 GPIO 输出低（TJA1050 STB，低电平=正常收发）。
- `hal_flash_s32k144.c`：FTFC 4 KB 扇区擦除 `0x09`、8 字节短语编程 `0x07`、忙等/超时/错误标志清除、关闭 MSCM 预取。
- `hal_comm_s32k144.c`：FlexCAN0 轮询，标准/扩展 RX MB0/MB1、TX MB2，500 kbps（SIRC 8 MHz，16 tq）。
- `hal_time_s32k144.c`：SysTick 1 ms 轮询时基（无中断）。
- `hal_wdog_s32k144.c`：WDOG 基址 `0x40052000`，解锁/配置/刷新。
- `hal_system_s32k144.c`：Cortex-M4 VTOR/MSP/跳转/AIRCR 复位/DMB/ISB/Retention。
- `hal_memory_s32k144.c`：SRAM_L/SRAM_U 分区校验与读写。
- `hal_irq_s32k144.c`：刷写模式保持全局中断屏蔽。

---

## 6. App 集成示例

```c
#include "aboot/aboot_app.h"

void app_startup_task_1s(void)
{
    /* 启动并运行 1 s 后调用一次（或使用周期任务保证只调用一次） */
    aboot_app_boot_confirm();
}

void app_request_firmware_upgrade(void)
{
    aboot_app_request_upgrade();
    /* 调用平台软复位，例如：
     * - S32K144 PAL: hal_system_reset();
     * - 或 NVIC_SystemReset();
     */
}

/* 3) 收到 UDS 0x11 ECUReset 时调用：跳入刷写模式，默认由 PBL 在复位后
 *    发送一次 0x51 <sub>（reset_type 取 ABOOT_BOOT_RESET_RSP_*）。 */
void app_handle_ecu_reset(uint32_t reset_type)
{
    aboot_app_request_reset_to_boot(reset_type);
    /* 调用平台软复位 */
}
```

**App 侧 `0x11` 正响应位置配置**：`app/config/Uds_Cfg.h` 中的 `UDS_RESET_RESPONSE_IN_BOOT` 默认 `1`，可通过编译命令 `-DUDS_RESET_RESPONSE_IN_BOOT=0` 覆盖。

- 默认 `1`：App 收到 `0x11 0x01`/`0x11 0x03` 后调用 `aboot_app_request_reset_to_boot(sub)`，不发送 `0x51`；PBL 进入刷写模式并完成通信/时间初始化后，在 `uds_server_init()` 中发送一次 `[0x51, sub]` 并清除 BootManager `reset_response`。
- 设为 `0`：App 调用 `aboot_app_request_upgrade()` 并在复位前自行发送 `0x51 <sub>`；`reset_response` 保持 `NONE`，PBL 不补发。正响应被抑制（`0x80`）时两种配置均不发送 `0x51`。
- `0x31 01 00 80`（JumpToBoot）调用 `aboot_app_request_upgrade()`，会清除残留 `reset_response`，PBL 不发送 `0x51`。

App 参考实现见仓库根目录 `amboot/app`：`App_Main.c` 调用 `aboot_app_boot_confirm()`；`uds/Uds_Reset.c` 根据 `UDS_RESET_RESPONSE_IN_BOOT`（默认 `1`）调用 `aboot_app_request_reset_to_boot()` 或 `aboot_app_request_upgrade()`。
