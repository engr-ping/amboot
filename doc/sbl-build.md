# SBL 独立编译与生产 BIN 方案

本文档说明 `aboot` 的 **SBL（Secondary Bootloader，Flash 服务镜像）** 如何作为独立裁剪镜像编译，生成用于 UDS 下载的 `.bin`，并给出校验与发布要求。职责边界以 `doc/architecture.md` §0 为准。

## 0. 职责（需求基线）

- **SBL 只负责两件事**：
  1. **Flash 驱动**：段擦除、8 字节短语编程、回读校验、写 App 有效标记（FTFC）；
  2. **Flash 表**：内嵌 `BootTable`，定义允许擦写的段、段边界与段有效魔数。
- **SBL 不做的事**：不实现 UDS，不处理 ISO-TP，不直接驱动 CAN，不做启动决策，不跳转 App，不接管通信。
- **SBL 独立编译、独立生成 BIN**，不与 PBL 共享链接清单，不内嵌于 PBL。
- **调用方式**：PBL 把 SBL 镜像通过 UDS `0x34` / `0x36` / `0x37` 下载到 RAM `0x1FFF8000`，经 `0x31 FF01` 校验后，以 SBL 函数表（§3.1）**调用** SBL 的 Flash 函数。SBL 执行完毕返回 PBL，不被跳转接管。

相关文件：

- `aboot/CMakeLists.txt`：CMake + GCC/ARM 工具链构建定义（`arm-sbl` 目标）
- `aboot/sbl/sbl_api.c`：SBL 函数表（镜像起始，含 `init`）
- `aboot/sbl/boot_table.c`：SBL 内嵌 BootTable
- `aboot/sbl/s32k144_sbl.ld`：SBL 链接脚本（无向量表、无 Reset、无 main）
- `aboot/s32ds/aboot_sbl/`：SBL 的 S32DS 工程（链接同一套源码）

---

## 1. 源码归属与独立裁剪

### 1.1 三个镜像的裁剪原则

| 模块 | PBL（Flash 0x0，常驻） | SBL（RAM 0x1FFF8000，按需调用） | App（`amboot/app`） |
|---|---|---|---|
| UDS / ISO-TP（`protocol/*`） | **包含**（全部 UDS） | **排除**（C9） | App 业务诊断（不含刷写服务） |
| Flash 驱动（`core/flash_engine.c`、`hal/pal/.../hal_flash_s32k144.c`） | **排除**（C10） | **包含** | 排除 |
| Flash 表（`sbl/boot_table.c`） | **排除** | **包含** | 排除 |
| SBL 函数表（`sbl/sbl_api.c`） | 排除 | **包含** | 排除 |
| SBL 镜像下载与校验（`core/sbl_loader.c`） | **包含** | 排除 | 排除 |
| App 候选表与跳转（`core/app_table.c`、`core/boot_jump.c`） | **包含** | 排除 | 排除 |
| 启动决策（`core/boot_main.c`） | **包含** | 仅刷写模式辅助部分（如 `#if` 裁剪后的初始化） | 排除 |
| BootManager（`core/boot_manager.c`） | 包含 | 排除（SBL 不访问 BootManager，见 architecture §9.2） | 包含（`aboot_app_*` 所需） |
| 持久化（`core/boot_persist.c`） | 只读加载 | 保存 / 擦除（经 SBL 函数表暴露） | 排除 |
| 通用（`core/crc32.c`、`hal/pal/common/hal_crc_sw.c`） | 包含 | 包含 | 排除 |
| 公共 PAL（时钟、引脚、时基、中断、看门狗、系统） | 包含 | 仅 Flash 所需部分（中断屏蔽、内存访问、系统相关） | 仅 `hal_system` |

### 1.2 目标源码清单（架构基线）

SBL 目标链接清单：

```text
sbl/startup_s32k144.S          （仅 .isr_vector 替换为 SBL 函数表头，见 §3.1）
sbl/sbl_api.c
sbl/boot_table.c
core/flash_engine.c
core/boot_persist.c            （保存 / 擦除部分，ABOOT_TARGET_SBL 裁剪）
core/crc32.c
hal/pal/common/hal_crc_sw.c
hal/pal/s32k144/hal_flash_s32k144.c
hal/pal/s32k144/hal_irq_s32k144.c   （FTFC 命令期间屏蔽中断）
hal/pal/s32k144/hal_memory_s32k144.c
hal/pal/s32k144/hal_system_s32k144.c
```

PBL 目标链接清单（不含 Flash 驱动与 BootTable）：

```text
pbl/startup_s32k144.S
core/app_table.c
core/boot_jump.c
core/boot_main.c
core/boot_manager.c
core/boot_persist.c            （只读加载）
core/crc32.c
core/sbl_loader.c
protocol/boot_protocol.c
protocol/flash_service.c       （PBL 侧：把 UDS 转换为 SBL 函数调用）
protocol/isotp.c
protocol/uds_server.c
hal/pal/common/hal_crc_sw.c
hal/pal/s32k144/hal_clock_s32k144.c
hal/pal/s32k144/hal_comm_s32k144.c
hal/pal/s32k144/hal_irq_s32k144.c
hal/pal/s32k144/hal_memory_s32k144.c
hal/pal/s32k144/hal_pinmux_s32k144.c
hal/pal/s32k144/hal_system_s32k144.c
hal/pal/s32k144/hal_time_s32k144.c
hal/pal/s32k144/hal_wdog_s32k144.c
```

### 1.3 当前实现与目标的差距（待办）

本节列出尚未对齐的部分，改造完成后删除本表。

| 项目 | 当前 `CMakeLists.txt` / 代码 | 目标 |
|---|---|---|
| SBL 源文件 | 仍链接 `protocol/*`（UDS / ISO-TP）与 `sbl/sbl_main.c` | 移除 `protocol/*`，改为 `sbl/sbl_api.c` |
| SBL 入口 | `sbl/startup_s32k144.S` 为向量表，`sbl_main.c` 运行 UDS | 镜像起始为 §3.1 函数表头，不运行 UDS |
| PBL 对 SBL 的使用 | `sbl_loader_jump()` 跳转并接管 | `sbl_loader_validate()` 后改为 SBL 函数表调用 |
| flash 操作路径 | PBL 的 `flash_service` 仍有直接 Flash 调用的分支 | 全部经 SBL 函数表（C10） |
| `arm-app` 目标 | 已删除（示例 App 并入 `amboot/app`） | — |

---

## 2. SBL 单独编译方法（CMake + arm-none-eabi-gcc）

### 2.1 准备环境

- CMake >= 3.16
- `arm-none-eabi-gcc` 与 `arm-none-eabi-objcopy`（若不在 `PATH`，可在配置时显式指定）：

```bash
cmake -S . -B build -DABOOT_BUILD_ARM=ON \
  -DABOOT_ARM_GCC=/opt/gcc-arm/bin/arm-none-eabi-gcc \
  -DABOOT_ARM_OBJCOPY=/opt/gcc-arm/bin/arm-none-eabi-objcopy
```

### 2.2 只编译 SBL

```bash
cd aboot
cmake -S . -B build -DABOOT_BUILD_ARM=ON
cmake --build build --target arm-sbl
```

`arm-sbl` 是独立的 custom target，只编译 SBL 源文件，不需要先构建 PBL 或 App。修改 `sbl/` 或 SBL 使用的 `core/`、`hal/pal/` 源文件后执行同一条命令即可重新生成 SBL。

生成产物（默认位于 `aboot/build/arm/`）：

| 文件 | 说明 |
|---|---|
| `aboot-sbl.elf` | 带调试信息的 ELF，链接地址 `0x1FFF8000` |
| `aboot-sbl.bin` | **生产下载使用**：`objcopy -O binary` 生成的平坦二进制，加载地址固定 `0x1FFF8000` |
| `aboot-sbl.map` | 链接 map，用于检查段地址、`.bss` 末尾和链接窗口占用 |

可选生成 HEX（供调试器/编程器使用）：

```bash
arm-none-eabi-objcopy -O ihex build/arm/aboot-sbl.elf build/arm/aboot-sbl.hex
```

### 2.3 编译参数（来自 `CMakeLists.txt`）

```text
arm-none-eabi-gcc
  -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
  -std=c99 -Os -Wall -Wextra -Werror
  -ffreestanding -fno-builtin -fdata-sections -ffunction-sections
  -DABOOT_PLATFORM_S32K144 -DABOOT_TARGET_SBL
  -Iinclude -I.
  -T sbl/s32k144_sbl.ld -nostdlib
  -Wl,--gc-sections
  -Wl,-Map=<build>/arm/aboot-sbl.map
  <SBL 源文件清单>
  -lgcc -o <build>/arm/aboot-sbl.elf

arm-none-eabi-objcopy -O binary <build>/arm/aboot-sbl.elf <build>/arm/aboot-sbl.bin
```

> 源文件清单以 `CMakeLists.txt` 为准。改造前，`CMakeLists.txt` 中的 SBL 清单仍包含 `protocol/*`（见 §1.3）。

### 2.4 S32DS 工程

`aboot/s32ds/aboot_sbl/` 是 SBL 的 S32DS 工程，链接的源码与 CMake 目标一致，输出同一套 `.elf` / `.bin`：

```bash
aboot/s32ds/build_pbl.sh   # 目前只覆盖 PBL；SBL 构建脚本待补充
```

---

## 3. SBL 镜像规格

### 3.1 镜像结构（SBL 函数表头）

- **格式**：原始平坦二进制（raw binary），无外部文件头。
- **加载地址**：固定 `ABOOT_SBL_BASE = 0x1FFF8000`（SRAM_L 前 16 KB）。UDS `0x34` 的地址必须为该值，长度为 `.bin` 字节数。
- **最大长度**：`<= ABOOT_SBL_SIZE = 0x4000`（16384 字节）。
- **镜像起始为函数表头**（取代旧的向量表）：

```c
typedef struct {
    uint32_t magic;          /* ABOOT_SBL_API_MAGIC = 0x53424C31 ('SBL1') */
    uint32_t version;        /* ABOOT_SBL_API_VERSION = 1 */
    uint32_t image_size;     /* 镜像字节数，须与 PBL 下载长度一致 */
    uint32_t reserved;
    /* 函数指针（Thumb 地址，位于镜像范围内） */
    int32_t (*erase_segment)(uint32_t seg_index);
    int32_t (*program_phrase)(uint32_t addr, const uint8_t *data8);
    int32_t (*table_query)(uint32_t addr, uint32_t len);
    int32_t (*mark_app_valid)(uint32_t seg_index);
    int32_t (*persist_save)(void);       /* 未启用时为 NULL */
    int32_t (*persist_erase)(void);      /* 未启用时为 NULL */
} sbl_api_t;
```

- **段内容**：`.sbl_api`（偏移 0）、`.text`、`.rodata`、`.data`（LMA==VMA，位于平坦镜像中）。
- **不包含** `.bss`（`NOLOAD`）、`.boot_mgr`（`NOLOAD`，位于 `0x20000000` 保留区）、符号表、调试信息。
- `.bss` 由 SBL 的 `sbl_api_init()` 在 PBL 调用前清零（位于 SRAM_L 窗口内，计入容量）。
- **BootTable 内嵌在 `.rodata` 中**（`sbl/boot_table.c`），随 `.bin` 一起下载。

### 3.2 构建后检查（生产门禁）

```bash
# 1) ELF 段布局与大小
arm-none-eabi-size build/arm/aboot-sbl.elf
arm-none-eabi-objdump -h build/arm/aboot-sbl.elf | sed -n '1,40p'

# 2) BIN 文件大小
wc -c build/arm/aboot-sbl.bin          # 必须 <= 16384 (0x4000)

# 3) 函数表头（前 16 字节）
od -An -tx1 -N16 build/arm/aboot-sbl.bin
# 期望：magic 小端 31 4C 42 53（'1LBS'），version 01 00 00 00

# 4) 链接窗口占用
arm-none-eabi-nm -n build/arm/aboot-sbl.elf | grep -E '_sbss|_ebss|_sdata|_edata'
# 期望：_ebss <= 0x1FFFC000

# 5) 计算生产下载用 CRC32（IEEE 802.3，与 PBL 协议一致）
python3 -c "import zlib,sys; d=open(sys.argv[1],'rb').read(); print('size =', len(d), 'crc32 = 0x%08X' % (zlib.crc32(d) & 0xFFFFFFFF))" build/arm/aboot-sbl.bin
```

检查通过标准：

1. 镜像首 16 字节为合法函数表头（magic、version、image_size 与 `.bin` 大小一致）；
2. 函数表中所有非 NULL 指针位于 `[0x1FFF8000, 0x1FFF8000 + size)` 且为 Thumb 地址（bit0 = 1）；
3. `.bin` 大小 `<= 0x4000`，且 `_ebss <= 0x1FFFC000`（`.text + .rodata + .data + .bss` 全部位于 16 KB 窗口）；
4. 若启用 `ABOOT_REQUIRE_DOWNLOAD_CRC=1`，PBL 与 SBL 的编译定义一致。

### 3.3 产线 / UDS 下载流程（PBL 调用 SBL）

1. 产线工具读取 `aboot-sbl.bin`，记录 `size` 与 `CRC32`（对完整文件字节计算）。
2. PBL 进入刷写模式后：
   - `0x10 0x02` 进入编程会话；
   - `0x27` 种子/密钥解锁（当前为占位算法，生产必须替换）；
   - `0x34 0x00 0x44 0x1FFF8000 <size_be32>`：下载地址固定 `0x1FFF8000`，长度为 `.bin` 字节数；
   - 多次 `0x36` 传输 `.bin` 全部字节（块序号从 1 递增）；
   - `0x37` 结束传输，可选携带 4 字节大端 CRC32；
   - `0x31 0x01 0xFF 0x01`（可选携带 CRC32）：PBL 校验 SBL 镜像（长度、CRC、函数表头），状态置为 `LOADED`，**不跳转**。
3. App 刷写由 PBL 经 SBL 完成：
   - `0x34 <App 段地址> <长度>`：PBL 调用 SBL `table_query()` 判定段，再调用 `erase_segment()` 擦除；
   - `0x36`：PBL 暂存数据，满 8 字节调用 `program_phrase()`；
   - `0x37` 与 `0x31 0x01 0xFF 0x01`：PBL 校验 CRC，调用 `mark_app_valid()`；
   - `0x11 0x01`：复位（启用持久化时先调用 `persist_save()`）。
4. 复位后 PBL 正常启动路径跳转新 App。

> 若希望强制下载 CRC，在编译时向 PBL 与 SBL 都加入 `-DABOOT_REQUIRE_DOWNLOAD_CRC=1`；上位机须携带大端 CRC32。默认配置为 0。

### 3.4 生产发布清单

- [ ] 已替换占位安全算法（`ABOOT_SECURITY_SEED` / `ABOOT_SECURITY_KEY_MASK`；当前 `0x27` 仅为联调占位，禁止直接量产）
- [ ] `sbl/boot_table.c` 中的刷写段地址/大小与产品 Flash 布局、App 链接脚本一致；BootTable 魔数/版本变更时同步测试
- [ ] SBL ELF / BIN / MAP 已归档；`.bin` 大小 `<= 0x4000`，`_ebss <= 0x1FFFC000`
- [ ] 函数表头检查通过（magic、version、image_size，所有函数指针在镜像范围内）
- [ ] PBL BIN 大小 `<= 0x8000`；App 槽位末尾 8 字节保留给有效标记（由 SBL 的 `mark_app_valid()` 写入）
- [ ] 主机测试全部通过：`cmake --build build && (cd build && ctest --output-on-failure)`
- [ ] 若启用持久化：确认 `0x7F000` 不在任何 BootTable / App 槽位内，且保存只经 SBL 函数表执行
- [ ] 实际 S32K144 板卡验证 Flash 擦写时序、CAN 500 kbps 通信、看门狗与复位后 BootManager 保留区行为

---

## 4. 三个镜像的产物说明

| 镜像 | CMake 目标 | 产物（`build/arm/`） | 加载地址 | 大小限制 | 说明 |
|---|---|---|---|---|---|
| PBL | `arm-pbl` | `aboot-pbl.elf` / `.bin` / `.map` | `0x00000000`（P-Flash） | `<= 0x8000`（32 KB） | 常驻 Flash；全部 UDS；`.boot_mgr` NOLOAD |
| **SBL** | `arm-sbl` | `aboot-sbl.elf` / **`.bin`** / `.map` | `0x1FFF8000`（SRAM_L） | `<= 0x4000`（16 KB） | 独立 BIN；经 UDS 下载到 RAM，由 PBL 调用；不烧录到 Flash |
| App | 见 `amboot/app` 工程 | App 镜像（按槽位） | APP0 `0x00008000` 起 | 按槽位大小 | 独立工程（`amboot/app`），通过 `../aboot` 链接 BootManager 与 App 接口；不包含刷写服务 |

所有 `.bin` 均由 `arm-none-eabi-objcopy -O binary` 生成，为平坦二进制、无额外包装头；下载地址由 UDS `0x34` 请求显式指定。PBL 烧录到 Flash 起始 `0x00000000`；SBL 只经 UDS 下载到 RAM，不占用 P-Flash；App 由 PBL/SBL 写入对应 BootTable 段。
