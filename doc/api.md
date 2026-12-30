#  API 参考

本文档列出 `` 的公共 API、HAL 接口、协议 API 与配置宏。所有接口为 C99，禁止动态内存分配；除特别说明外，返回 `0` 表示成功，负值表示失败。

平台选择宏：

- `AMBOOT_PLATFORM_S32K144`：S32K144 目标平台；
- `AMBOOT_PLATFORM_SIM`：主机模拟平台；

---

## 1. 编译期配置宏

头文件：`boot/common/include/amboot/ambootcfg.h`、`ambootcfg_s32k144.h`、`ambootcfg_sim.h`。

### 1.1 通用配置（`ambootcfg.h`）

| 宏 | 默认值 | 说明 |
|---|---|---|
| `AMBOOT_BOOT_MGR_STRUCT_MAGIC` / `_INV` | `0xA5A55A5A` / 取反 | BootManager 结构魔法与反码 |
| `AMBOOT_BOOT_REQ_NONE` / `AMBOOT_BOOT_REQ_UPGRADE` | `0x0` / `0x5A5AA5A5` | 升级请求值 |
| `AMBOOT_BOOT_RESET_RSP_NONE/HARD/KEY_OFF_ON/SOFT` | `0` / `1` / `2` / `3` | 待由 PBL 补发的 `0x11` 正响应子功能；值即 UDS reset 子功能字节 |
| `AMBOOT_BOOT_MAX_ATTEMPTS` | `3` | 连续失败上限 |
| `AMBOOT_BOOT_MGR_INVALID_APP` | `0xFFFFFFFF` | 无效 App 索引 |
| `AMBOOT_BOOT_MGR_SIZE` | `64` | BootManager 区域大小 |
| `AMBOOT_MAX_APPS` | `8` | 全局最大 App 槽位数 |
| `AMBOOT_APP_VALID_MAGIC` | `0x55AA55AA` | App 槽位末尾有效魔法 |
| `AMBOOT_APP_VECTOR_WORDS` | `2` | 向量表校验字数（MSP、PC） |
| `AMBOOT_PERSIST_ENABLED` | `0` | 是否启用 Flash 持久化镜像（默认关闭） |
| `AMBOOT_PERSIST_MAGIC` / `_INV` | `0x7E7E8181` / 取反 | 持久化镜像魔数 |
| `AMBOOT_TP_BUFFER_SIZE` | `4096` | ISO-TP 接收缓冲大小 |
| `AMBOOT_CAN_REQUEST_ID` | `0x682` | 默认请求 CAN ID |
| `AMBOOT_CAN_RESPONSE_ID` | `0x602` | 默认响应 CAN ID |
| `AMBOOT_CAN_EXTENDED` | `0` | 是否扩展帧 |
| `AMBOOT_CAN_FD_ENABLED` | `0` | 是否启用 CAN-FD ISO-TP（S32K144 PAL 当前为经典 CAN） |
| `AMBOOT_UDS_S3_TIMEOUT_MS` | `5000` | S3 会话超时 |
| `AMBOOT_UDS_P2_TIMEOUT_MS` | `50` | P2 时间参数（预留/工具使用） |
| `AMBOOT_UDS_P2_STAR_TIMEOUT_MS` | `5000` | P2* 时间参数 |
| `AMBOOT_UDS_MAX_BLOCK_LENGTH` | `1024` | `0x36` 最大数据长度 |
| `AMBOOT_SECURITY_REQUEST_SEED` / `AMBOOT_SECURITY_SEND_KEY` | `07` / `08` | 编程解锁子功能 |
| `AMBOOT_SECURITY_SIZE` | `16` | 种子和密钥长度，联调算法生产前必须替换 |
| `AMBOOT_SECURITY_MAX_ATTEMPTS` / `AMBOOT_SECURITY_DELAY_MS` | `3` / `10000` | 错误次数及延时 |
| `AMBOOT_AUTO_ERASE_ON_DOWNLOAD` | `0` | 只接受显式 `FF00` 擦除 |
| `AMBOOT_CS_SIGNATURE_ENABLED` | `0` | 未定义签名协议前禁止开启 |
| `AMBOOT_FLASH_TIMEOUT_LOOPS` | `2000000` | Flash 命令忙等超时循环数 |
| `AMBOOT_CAN_TIMEOUT_LOOPS` | `2000000` | CAN 忙等超时循环数 |
| `AMBOOT_WDOG_ENABLE` | `0` | 刷写模式是否启用看门狗 |

### 1.2 平台配置（`ambootcfg_s32k144.h`）

| 宏 | 值 | 说明 |
|---|---|---|
| `AMBOOT_PLATFORM_NAME` | `"S32K144"` | 平台名称 |
| `AMBOOT_FLASH_BASE/SIZE` | `0x00000000` / `0x80000` | 512 KB P-Flash |
| `AMBOOT_FLASH_SECTOR_SIZE` | `0x1000` | 4 KB 扇区 |
| `AMBOOT_FLASH_WRITE_ALIGN` | `8` | 8 字节短语编程 |
| `AMBOOT_PBL_BASE/SIZE` | `0x00000000` / `0xC000` | PBL 48 KB |
| `AMBOOT_APP_COUNT` | `3` | APP0/APP1/APP2 |
| `AMBOOT_APP0_BASE/SIZE` | `0xC000` / `0x60000` | APP0 384 KiB |
| `AMBOOT_APP1_BASE/SIZE` | `0x6C000` / `0x9000` | APP1 36 KiB |
| `AMBOOT_APP2_BASE/SIZE` | `0x75000` / `0x9000` | APP2 36 KiB |
| `AMBOOT_FINGERPRINT_ADDR` | `0x7E000` | 独立 F107 扇区 |
| `AMBOOT_PERSIST_ADDR/SIZE` | `0x7F000` / `0x1000` | 持久化扇区 |
| `AMBOOT_BOOT_MGR_ADDR/SIZE` | `0x20000000` / `64` | BootManager 共享区 |
| `AMBOOT_RAM_L_BASE/SIZE` | `0x1FFF8000` / `0x8000` | SRAM_L 32 KB |
| `AMBOOT_RAM_U_BASE/SIZE` | `0x20000000` / `0x8000` | SRAM_U 32 KB |
| `AMBOOT_SBL_BASE/SIZE` | `0x1FFF8000` / `0x4000` | SBL 执行窗口 16 KB |
| `AMBOOT_CPU_CLOCK_HZ` / `AMBOOT_BUS_CLOCK_HZ` | `8000000` / `8000000` | SIRC 8 MHz |

---

## 2. 核心 API（L3）

### 2.1 启动入口与决策：`amboot/boot_main.h`

```c
typedef enum {
    AMBOOT_DECISION_JUMP = 0,
    AMBOOT_DECISION_FLASH
} amboot_boot_decision_t;

amboot_boot_decision_t boot_decide(uint32_t *app_index);
void boot_main(void);
void boot_flash_mode_init(void);
void boot_main_init(void);
void boot_main_step(void);
amboot_boot_state_t boot_main_get_state(void);
void boot_flash_mode_step(void);
```

| 接口 | 说明 |
|---|---|
| `boot_decide(uint32_t *app_index)` | PBL 专用纯决策函数：检查升级请求、遍历 App 候选表、更新 `attempt_count` / `active_app_index`；返回 `AMBOOT_DECISION_JUMP` 时写入选中的 `*app_index`，返回 `AMBOOT_DECISION_FLASH` 表示进入刷写模式。不执行跳转 |
| `boot_main(void)` | PBL 完整启动流程：检查/初始化 BootManager、调用 `hal_retention_prepare()`、决策跳转 App 或进入刷写模式；成功跳转/进入刷写循环后不返回。仅 PBL 编译 |
| `boot_flash_mode_init(void)` | PBL 刷写模式初始化时钟、引脚、时间、中断、CAN 和看门狗（`AMBOOT_WDOG_ENABLE` 决定启用或关闭）；Flash 驱动由 SBL 初始化 |
| `boot_main_step(void)` | 状态机一次 tick：窗口内检查升级标志，窗口结束决策并跳转，或进入刷写模式后每 tick 喂狗与协议轮询 |
| `boot_flash_mode_step(void)` | 刷写模式单 tick：喂狗并执行协议轮询 |

### 2.2 App 跳转：`amboot/boot_jump.h`

```c
int boot_jump_to_app(uint32_t app_index);
```

校验 App 槽位向量表（MSP 对齐/落在合法 RAM，PC 为 Thumb 地址且属于该槽位），执行关中断、VTOR、DMB/ISB、MSP、跳转。成功不返回；向量表非法返回负值。

### 2.3 BootManager：`amboot/boot_manager.h`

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
| `bool boot_mgr_get_active_app(uint32_t *index)` / `bool boot_mgr_set_active_app(uint32_t index)` | 读取/设置当前尝试 App 索引（`INVALID` 或 `< AMBOOT_APP_COUNT`） |
| `bool boot_mgr_get_attempt_count(uint32_t *count)` / `bool boot_mgr_set_attempt_count(uint32_t count)` | 读取/设置失败计数（`0..AMBOOT_BOOT_MAX_ATTEMPTS`） |
| `bool boot_mgr_get_reset_response(uint32_t *response)` / `bool boot_mgr_set_reset_response(uint32_t response)` | 读取/设置待发 `0x51` 子功能（仅 `NONE`/`HARD`/`KEY_OFF_ON`/`SOFT` 合法） |
| `void boot_mgr_clear_upgrade_request(void)` | 置升级请求为 `NONE` 并清除 `reset_response` |
| `void boot_mgr_clear_reset_response(void)` | 置 `reset_response` 为 `NONE` |
| `void boot_mgr_reset_attempts(void)` | 清零 `attempt_count` |

### 2.4 PBL App 描述符表：`amboot/app_table.h`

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

### 2.5 SBL BootTable：`amboot/boot_table.h`

> 仅 SBL 链接和读取；PBL 不链接 `sbl/boot_table.c`、不解析 BootTable。

```c
#define AMBOOT_BOOT_TABLE_MAGIC        0x42543031UL /* "BT01" */
#define AMBOOT_BOOT_TABLE_VERSION      1U
#define AMBOOT_BOOT_TABLE_MAX_ENTRIES  8U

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
    BootTableEntry_t entries[AMBOOT_BOOT_TABLE_MAX_ENTRIES];
} BootTable_t;
```

| 接口 | 说明 |
|---|---|
| `const BootTable_t *boot_table_get_instance(void)` | 获取 SBL 内嵌只读 BootTable 指针 |
| `bool boot_table_is_valid(void)` | 校验魔数/版本/条目数/4 KB 对齐/Flash 范围/PBL 与持久化保护/条目互不重叠 |
| `uint32_t boot_table_count(void)` | 表有效时的条目数，否则返回 0 |
| `const BootTableEntry_t *boot_table_get(uint32_t index)` | 获取指定 enabled 条目；越界或 disabled 返回 `NULL` |
| `bool boot_table_find_by_address(uint32_t addr, uint32_t len, uint32_t *index)` | 查找 `[addr, addr+len)` 完整落入的 enabled 刷写段，输出条目索引 |

`31 01 FF 00` 的槽位索引即 BootTable 条目索引。PBL、SBL 分别从同一组分区宏生成表，分区变更须同步构建。

### 2.6 Flash 引擎：`amboot/flash_engine.h`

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
| `flash_engine_program(addr, data, len)` | 要求 `addr` 和 `len` 均按 `AMBOOT_FLASH_WRITE_ALIGN`（8 字节）对齐，范围完整落入 enabled 段 |
| `flash_engine_read(addr, buf, len)` | Flash 内存映射读取（全 Flash 范围允许读） |
| `flash_engine_verify(addr, data, len)` | 256 字节分块比对，返回 0 匹配，`-2` 数据不一致 |
| `flash_engine_crc(addr, len, crc_out)` | 分块计算 IEEE 802.3 CRC32 并写入 `*crc_out` |
| `flash_engine_erase_app(index)` | 按 BootTable 条目擦除整个刷写段 |
| `flash_engine_mark_app_valid(index)` | 在 `base + size - 8` 写入 8 字节短语 `{0xFFFFFFFF, valid_magic}`（`valid_magic` 位于 `slot_end - 4`） |

该模块是 SBL 专用，PBL 构建不包含 `sbl/flash_engine.c`。

### 2.7 SBL RAM 加载器：`amboot/sbl_loader.h`

```c
typedef enum {
    SBL_LOADER_IDLE = 0,
    SBL_LOADER_RECEIVING,
    SBL_LOADER_READY,
    SBL_LOADER_LOADED
} sbl_loader_state_t;

int sbl_loader_begin(uint32_t size);
int sbl_loader_write(uint32_t offset, const uint8_t *data, uint32_t len);
int sbl_loader_validate(uint32_t expected_crc, bool has_crc);
int sbl_loader_call_init(void);
const sbl_api_t *sbl_loader_api(void);
void sbl_loader_abort(void);
sbl_loader_state_t sbl_loader_get_state(void);
uint32_t sbl_loader_get_received(void);
```

| 接口 | 说明 |
|---|---|
| `sbl_loader_begin(size)` | 开始接收；要求 `8 <= size <= AMBOOT_SBL_SIZE`（S32K144 为 16 KB） |
| `sbl_loader_write(offset, data, len)` | 严格顺序写入（`offset == received`），直接通过 `hal_ram_write()` 写 SRAM_L，并累计 CRC32 |
| `sbl_loader_validate(expected_crc, has_crc)` | 校验接收长度、v2 表头、内嵌 CRC 及 Thumb 函数地址；`has_crc` 时额外核对传输 CRC |
| `sbl_loader_call_init()` / `sbl_loader_api()` | 初始化并取得已验证的 SBL 函数表，未就绪时不提供入口 |
| `sbl_loader_abort(void)` | 回到 IDLE 并清空接收状态 |
| `sbl_loader_get_state/get_received` | 查询当前状态/已接收字节数（用于诊断/测试） |

### 2.8 持久化镜像（可选）：`amboot/boot_persist.h`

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

默认 `AMBOOT_PERSIST_ENABLED=0`，函数返回 `false`。启用后使用 `AMBOOT_PERSIST_ADDR` 扇区：PBL 在 RAM BootManager 无效时只读加载；保存/擦除仅允许在 RAM SBL 中调用（`0x11` 复位前保存）。

### 2.9 CRC32：`amboot/crc32.h`

```c
#define AMBOOT_CRC32_INIT  0xFFFFFFFFUL
uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len);
uint32_t crc32_final(uint32_t crc);
uint32_t crc32_compute(const uint8_t *data, uint32_t len);
```

IEEE 802.3 反射多项式 `0xEDB88320`，初值/终值异或 `0xFFFFFFFF`，与常见 CRC-32/ISO-HDLC 一致。

### 2.10 App 集成与协议入口

```c
/* amboot/amboot_app.h */
void amboot_app_boot_confirm(void);     /* 启动稳定运行 1s 后调用一次，清零 attempt_count */
void amboot_app_request_upgrade(void);   /* 置 upgrade_request = UPGRADE 并清除待发 0x51，随后由 App 软复位 */
void amboot_app_request_reset_to_boot(uint32_t reset_type); /* 置 upgrade_request = UPGRADE 并登记待发 0x51 <sub>，由 PBL 复位后发送 */

/* amboot/boot_protocol.h */
void boot_protocol_init(void);
void boot_protocol_poll(void);
```

App 集成要求：

1. 链接 `common/core/boot_manager.c`、`common/core/amboot_app.c` 以及平台 `hal_system`（提供 `hal_dmb()`）。
2. 链接脚本必须声明与 PBL 完全一致的 `BOOT_MGR` 区域（`0x20000000`，64 B），以 `.boot_mgr (NOLOAD)` 承载 `g_boot_mgr`，从 `.bss`/栈排除。
3. App 启动文件必须把 `SCB->VTOR` 设置为自身槽位基址（例如 APP0 `0x0000C000`），禁止写 0 后不恢复。
4. App 不得擦写 Flash/持久化扇区；只通过 BootManager 请求升级后复位。

---

## 3. HAL 接口（L1）

所有平台实现位于 `boot/hal/pal/<platform>/`；除 `hal_clock_init` / `hal_pinmux_init` / `hal_comm_init` / `hal_time_init` / `hal_irq_init` / `hal_wdog_init` / `hal_flash_init` 仅允许在刷写模式入口调用外，正常启动路径只能使用核心寄存器控制与只读 Flash/RAM 校验接口。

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
void hal_branch_to(uint32_t pc) AMBOOT_NORETURN;
void hal_system_reset(void) AMBOOT_NORETURN;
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
void hal_wdog_disable(void);
void hal_wdog_init(void);
void hal_wdog_feed(void);
```

`hal_wdog_disable()` 仅在 `boot_main()` 入口调用，关闭复位默认使能的看门狗，正常启动路径唯一的外设访问。`hal_wdog_init()` 仅刷写模式调用：`AMBOOT_WDOG_ENABLE=0` 时再次关闭看门狗，`=1` 时配置并启动。时基使用 SysTick 1 ms 轮询（无中断）；`hal_wdog_feed()` 在看门狗未启用时为空操作。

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

### 4.1 ISO-TP：`pbl/protocol/isotp.h`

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
    uint8_t rx_buf[AMBOOT_TP_BUFFER_SIZE];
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

### 4.2 Flash 服务：`pbl/protocol/flash_service.h`

接口详见 [flash_service.h](../boot/pbl/protocol/flash_service.h)。切换会话或 S3 超时清空全部事务；错误后，指纹写入前重装 SBL，写入后重新擦除 App。

| 接口 | 说明 |
|---|---|
| `flash_service_begin_download` | 接收 SBL 或已擦除的 App 段，排除最后 8 字节标记 |
| `flash_service_transfer` | PBL 校验 BSC 与剩余长度、累计 CRC32；SBL 镜像顺序写 RAM，App 数据每凑满 8 字节调用 SBL 编程 |
| `flash_service_transfer_exit` | 接收完整；App 尾部不足 8 字节补 `0xFF` 编程 |
| `flash_service_validate_sbl` | `FF03` 校验并初始化 RAM SBL |
| `flash_service_write_fingerprint` | SBL 擦写并回读指纹，PBL 保存本次内容 |
| `flash_service_erase` | 校验段索引和地址，由 SBL 从最后一扇区开始擦除 |
| `flash_service_check_crc` | 仅对下载有效字节回读，校验 IEEE CRC32 |
| `flash_service_finalize` | 检查 CRC 状态、范围、指纹及向量，经 SBL 标记有效，清除升级请求和计数 |

### 4.3 UDS 服务：`pbl/protocol/uds_server.h`

```c
void uds_server_init(void);
void uds_server_poll(void);
```

通过 `boot_protocol_init/poll` 调用。当前支持服务：

| SID | 服务 | 会话/安全要求 | 说明 |
|---|---|---|---|
| `0x10` | DiagnosticSessionControl | 所有会话，无安全 | 支持默认 `0x01`、编程 `0x02`、扩展 `0x03`；支持抑制正响应位 `0x80` |
| `0x11` | ECUReset | 编程会话 + 安全等级 1 + 已提交 | 支持 `0x01/0x02/0x03`；按配置保存持久化数据，确认正响应发出后延迟复位。App 的待发响应由 PBL 初始化时补发 |
| `0x22` | ReadDataByIdentifier | 无安全 | `F107` 仅编程会话；原 `F180`/`F186`/`F189`/`F190`/`F195` 全会话 |
| `0x27` | SecurityAccess | 仅编程会话 | 读指纹后 `07/08`，16 字节联调算法 |
| `0x2E` | WriteDataByIdentifier | 编程会话 + 安全等级 1 | `F107`，30 字节，需 SBL 加载成功 |
| `0x31` | RoutineControl | 编程会话 + 安全等级 1 | `FF03` 校验 SBL、`FF00` 擦除、`0202` 回读 CRC、`FF01` 依赖；结果 `00/01`。预检查 `0203` 无门控 |
| `0x34` | RequestDownload | 编程会话 + 安全等级 1 | `34 00 44 <地址 BE32> <长度 BE32>` → `74 20 04 02`，不自动擦除 |
| `0x36` | TransferData | 编程会话 + 安全等级 1 | BSC 从 1 递增；数据长度不超过 `AMBOOT_UDS_MAX_BLOCK_LENGTH`+2 请求字节 |
| `0x37` | RequestTransferExit | 编程会话 + 安全等级 1 | 仅单字节请求 |
| `0x3E` | TesterPresent | 所有会话，无安全 | 子功能 `0x00`，重启 S3 定时器，支持抑制正响应 |

常用负响应码：`0x11` 服务不支持、`0x12` 子功能不支持、`0x13` 长度错误、`0x22` 条件不满足（如未加载 SBL 即请求擦除）、`0x24` 请求顺序错误、`0x31` 请求超范围、`0x33` 安全拒绝、`0x35` 无效 Key、`0x36` 尝试超限、`0x37` 延时未到、`0x71` 传输挂起、`0x72` 通用编程失败、`0x73` BSC 错误、`0x78` 响应挂起、`0x7F` 当前会话不支持。

---

## 5. S32K144 PAL 内部接口说明

`boot/hal/pal/s32k144/` 提供 `hal/*` 的具体实现，不直接暴露给核心：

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
#include "amboot/amboot_app.h"

void app_startup_task_1s(void)
{
    /* 启动并运行 1 s 后调用一次（或使用周期任务保证只调用一次） */
    amboot_app_boot_confirm();
}

void app_request_firmware_upgrade(void)
{
    amboot_app_request_upgrade();
    /* 调用平台软复位，例如：
     * - S32K144 PAL: hal_system_reset();
     * - 或 NVIC_SystemReset();
     */
}

/* 3) 收到 UDS 0x11 ECUReset 时调用：跳入刷写模式，默认由 PBL 在复位后
 *    发送一次 0x51 <sub>（reset_type 取 AMBOOT_BOOT_RESET_RSP_*）。 */
void app_handle_ecu_reset(uint32_t reset_type)
{
    amboot_app_request_reset_to_boot(reset_type);
    /* 调用平台软复位 */
}
```

**App 侧 `0x11` 正响应位置配置**：编程入口 `11 02` 必须先进入 `10 02` 编程会话，否则返回 `7F 11 24`。未抑制正响应时固定由 PBL 补发 `51 02`。以下 `app/config/Uds_Cfg.h` 中的 `UDS_RESET_RESPONSE_IN_BOOT` 配置适用于 `11 01/03`。

- 默认 `1`：App 收到 `0x11 0x01`/`0x11 0x03` 后调用 `amboot_app_request_reset_to_boot(sub)`，不发送 `0x51`；PBL 进入刷写模式并完成通信/时间初始化后，在 `uds_server_init()` 中发送一次 `[0x51, sub]` 并清除 BootManager `reset_response`。
- 设为 `0`：App 调用 `amboot_app_request_upgrade()` 并在复位前自行发送 `0x51 <sub>`；`reset_response` 保持 `NONE`，PBL 不补发。正响应被抑制（`0x80`）时两种配置均不发送 `0x51`。
- `0x31 01 00 80`（JumpToBoot）调用 `amboot_app_request_upgrade()`，会清除残留 `reset_response`，PBL 不发送 `0x51`。

App 参考实现见仓库根目录 `amboot/app`：`App_Main.c` 调用 `amboot_app_boot_confirm()`；`uds/Uds_Reset.c` 根据 `UDS_RESET_RESPONSE_IN_BOOT`（默认 `1`）调用 `amboot_app_request_reset_to_boot()` 或 `amboot_app_request_upgrade()`。
