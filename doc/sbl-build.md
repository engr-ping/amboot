# SBL 独立编译与生产 BIN 方案

本文档说明 `` 的 **SBL（Secondary Bootloader，Flash 服务镜像）** 如何作为独立裁剪镜像编译，生成用于 UDS 下载的 `.bin`，并给出校验与发布要求。职责边界以 `doc/architecture.md` §0 为准。

## 0. 职责（需求基线）

- **SBL 只负责两件事**：
  1. **Flash 驱动**：段擦除、8 字节短语编程、回读校验、写 App 有效标记（FTFC）；
  2. **Flash 表**：内嵌 `BootTable`，定义允许擦写的段、段边界与段有效魔数。
- **SBL 不做的事**：不实现 UDS，不处理 ISO-TP，不直接驱动 CAN，不做启动决策，不跳转 App，不接管通信。
- **SBL 独立编译、独立生成 BIN**，不与 PBL 共享链接清单，不内嵌于 PBL。
- **调用方式**：PBL 把 SBL 镜像通过 UDS `0x34` / `0x36` / `0x37` 下载到 RAM `0x1FFF8000`，经 `0x31 01 FF 03` 校验后，以 SBL 函数表（§3.1）**调用** SBL 的 Flash 函数。SBL 执行完毕返回 PBL，不被跳转接管。

相关文件：

- `boot/CMakeLists.txt`：CMake + GCC/ARM 工具链构建定义（`arm-sbl` 目标）
- `boot/sbl/sbl_api.c`：SBL 函数表（镜像起始，含 `init`）
- `boot/sbl/boot_table.c`：SBL 内嵌 BootTable
- `boot/sbl/s32k144_sbl.ld`：SBL 链接脚本（无向量表、无 Reset、无 main）
- `boot/tools/seal_sbl.c`：主机端镜像 CRC 封装工具

---

## 1. 源码归属与独立裁剪

### 1.1 三个镜像的裁剪原则

| 模块 | PBL（Flash 0x0，常驻） | SBL（RAM 0x1FFF8000，按需调用） | App（`amboot/app`） |
|---|---|---|---|
| UDS / ISO-TP（`pbl/protocol/*`） | **包含**（全部 UDS） | **排除**（C9） | App 业务诊断（不含刷写服务） |
| Flash 驱动（`sbl/flash_engine.c`、`hal/pal/s32k144/mcal/hal_flash_fls.c`） | **排除**（C10） | **包含** | 排除 |
| Flash 表（`sbl/boot_table.c`） | **排除** | **包含** | 排除 |
| SBL 函数表（`sbl/sbl_api.c`） | 排除 | **包含** | 排除 |
| SBL 镜像下载与校验（`pbl/core/sbl_loader.c`） | **包含** | 排除 | 排除 |
| App 候选表与跳转（`pbl/core/app_table.c`、`pbl/core/boot_jump.c`） | **包含** | 排除 | 排除 |
| 启动决策（`pbl/core/boot_main.c`） | **包含** | 排除 | 排除 |
| BootManager（`common/core/boot_manager.c`） | 包含 | 排除（SBL 不访问 BootManager，见 architecture §9.2） | 包含（`amboot_app_*` 所需） |
| 持久化 | `pbl/core/boot_persist.c` 只读加载 | `sbl/boot_persist.c` 保存 / 擦除 | 排除 |
| 镜像 CRC32 | 包含 | 镜像 CRC 由主机工具写入，PBL 校验 | 排除 |
| 公共 PAL | 包含 | 仅 Flash 和系统相关 | 时钟、引脚、时基、CAN、看门狗和系统 |

### 1.2 目标源码清单（架构基线）

以 [sources.json](../boot/sources.json) 的 ARM 清单为准。`sbl_core` 包含函数表、BootTable、Flash 引擎和持久化写入，`sbl_mcal`、`sbl_rtd`、`sbl_config` 提供 FTFC 驱动及配置。PBL 只链接只读 Flash 接口，不链接 FTFC。

---

## 2. SBL 单独编译方法（CMake + arm-none-eabi-gcc）

### 2.1 准备环境

- CMake >= 3.20、主机 C 编译器（构建 `seal_sbl`）
- `arm-none-eabi-gcc` 与 `arm-none-eabi-objcopy`（若不在 `PATH`，可在配置时显式指定）：

```bash
cmake -S . -B build -DAMBOOT_BUILD_ARM=ON \
  -DAMBOOT_ARM_GCC=/opt/gcc-arm/bin/arm-none-eabi-gcc \
  -DAMBOOT_ARM_OBJCOPY=/opt/gcc-arm/bin/arm-none-eabi-objcopy
```

### 2.2 只编译 SBL

```bash
cd boot
cmake -S . -B build -DAMBOOT_BUILD_ARM=ON
cmake --build build --target arm-sbl
```

`arm-sbl` 是独立的 custom target，只编译 SBL 源文件，不需要先构建 PBL 或 App。修改 `sbl/` 或 SBL 使用的 `core/`、`hal/pal/` 源文件后执行同一条命令即可重新生成 SBL。

生成产物（默认位于 `boot/build/arm/`）：

| 文件 | 说明 |
|---|---|
| `amboot-sbl.elf` | 带调试信息的 ELF，链接地址 `0x1FFF8000` |
| `amboot-sbl.bin` | **生产下载使用**：`objcopy -O binary` 生成的平坦二进制，加载地址固定 `0x1FFF8000` |
| `amboot-sbl.map` | 链接 map，用于检查段地址、`.bss` 末尾和链接窗口占用 |

可选生成 HEX（供调试器/编程器使用）：

```bash
arm-none-eabi-objcopy -O ihex build/arm/amboot-sbl.elf build/arm/amboot-sbl.hex
```

### 2.3 镜像封装

[CMake](../boot/CMakeLists.txt) 先链接 `sbl-unsealed.elf` 并提取平坦镜像。主机工具 `seal_sbl` 核对表头和长度、计算 CRC32，随后 `objcopy --update-section` 把封装后的 `.sbl_api` 写入最终 ELF。BIN 和 S19 均从最终 ELF 生成。其他构建系统也必须完成此步骤。

---

## 3. SBL 镜像规格

### 3.1 镜像结构（SBL 函数表头）

- **格式**：原始平坦二进制（raw binary），无外部文件头。
- **加载地址**：固定 `AMBOOT_SBL_BASE = 0x1FFF8000`（SRAM_L 前 16 KB）。UDS `0x34` 的地址必须为该值，长度为 `.bin` 字节数。
- **最大长度**：`<= AMBOOT_SBL_SIZE = 0x4000`（16384 字节）。
- **镜像起始为函数表头**（取代旧的向量表）：

```c
typedef struct {
    uint32_t magic;          /* AMBOOT_SBL_API_MAGIC = 0x53424C31 ('SBL1') */
    uint32_t version;        /* AMBOOT_SBL_API_VERSION = 2 */
    uint32_t image_size;     /* 镜像字节数，须与 PBL 下载长度一致 */
    uint32_t image_crc;      /* CRC32 IEEE，计算时本字段置零 */
    /* 函数指针（Thumb 地址，位于镜像范围内） */
    int32_t (*init)(void);
    int32_t (*erase_segment)(uint32_t seg_index, uint32_t step);
    int32_t (*program_phrase)(uint32_t addr, const uint8_t *data8);
    int32_t (*table_query)(uint32_t addr, uint32_t len);
    int32_t (*mark_app_valid)(uint32_t seg_index);
    int32_t (*persist_save)(uint32_t active, uint32_t attempts);
    int32_t (*persist_erase)(void);      /* 未启用时为 NULL */
    int32_t (*write_fingerprint)(const uint8_t *data);
} sbl_api_t;
```

- **段内容**：`.sbl_api`（偏移 0）、`.text`、`.rodata`、`.data`（LMA==VMA，位于平坦镜像中）。
- **不包含** `.bss`（`NOLOAD`）、`.boot_mgr`（`NOLOAD`，位于 `0x20000000` 保留区）、符号表、调试信息。
- `.bss` 由 PBL 调用 SBL `init()` 时清零，位于 SRAM_L 窗口内，计入容量。
- **BootTable 内嵌在 `.rodata` 中**（`sbl/boot_table.c`），随 `.bin` 一起下载。

### 3.2 构建后检查（生产门禁）

```bash
# 1) ELF 段布局与大小
arm-none-eabi-size build/arm/amboot-sbl.elf
arm-none-eabi-objdump -h build/arm/amboot-sbl.elf | sed -n '1,40p'

# 2) BIN 文件大小
wc -c build/arm/amboot-sbl.bin          # 必须 <= 16384 (0x4000)

# 3) 函数表头（前 16 字节）
od -An -tx1 -N16 build/arm/amboot-sbl.bin
# 期望：magic 小端 31 4C 42 53（'1LBS'），version 02 00 00 00

# 4) 链接窗口占用
arm-none-eabi-nm -n build/arm/amboot-sbl.elf | grep -E '_sbss|_ebss|_sdata|_edata'
# 期望：_ebss <= 0x1FFFC000

# 5) 校验 CMake 的 seal_sbl 已写入 CRC32（头部偏移 12，小端）
python3 -c "import zlib,sys; d=bytearray(open(sys.argv[1],'rb').read()); crc=int.from_bytes(d[12:16],'little'); d[12:16]=bytes(4); assert zlib.crc32(d)==crc" build/arm/amboot-sbl.bin
```

检查通过标准：

1. 镜像首 16 字节为合法函数表头（magic、version、image_size 与 `.bin` 大小一致）；
2. 函数表中所有非 NULL 指针去掉 Thumb 位后位于 `[0x1FFF8030, 0x1FFF8000 + size - 2]` 且为 Thumb 地址（bit0 = 1）；
3. `.bin` 大小 `<= 0x4000`，且 `_ebss <= 0x1FFFC000`（`.text + .rodata + .data + .bss` 全部位于 16 KB 窗口）；
4. 只使用封装后的 `amboot-sbl.bin` 或对应 ELF/S19，不要下载 `sbl-unsealed.*`。CRC 用于检错，不是签名。

### 3.3 产线 / UDS 下载流程（PBL 调用 SBL）

1. 产线工具读取 `amboot-sbl.bin`，记录 `size`，不追加 CRC。
2. PBL 进入刷写模式后：
   - `0x10 0x02` 进入编程会话；
   - `22 F1 07` 读指纹，`27 07/08` 种子/密钥解锁（联调算法，生产必须替换）；
   - `0x34 0x00 0x44 0x1FFF8000 <size_be32>`：下载地址固定 `0x1FFF8000`，长度为 `.bin` 字节数；
   - 多次 `0x36` 传输 `.bin` 全部字节（块序号从 1 递增）；
   - `37` 无参数结束传输；
   - `31 01 FF 03`：PBL 校验 SBL 镜像（长度、CRC、函数表头），调用初始化，**不跳转**。
3. App 刷写由 PBL 经 SBL 完成：
   - `2E F1 07` 写 30 字节指纹；`31 01 FF 00 <索引> <地址 BE32>` 显式擦除；
   - `34 00 44 <App 段地址> <长度>`：PBL 调用 SBL `table_query()` 判定段，检查空白；
   - `0x36`：PBL 暂存数据，满 8 字节调用 `program_phrase()`；
   - `37` 后 `31 01 02 02 <CRC BE32>` 回读校验；`31 01 FF 01` 检查依赖，通过才调用 `mark_app_valid()`；
   - `0x11 0x01`：复位（启用持久化时先调用 `persist_save()`）。
4. 复位后 PBL 正常启动路径跳转新 App。

> 完整报文及重试规则见 [PBL 刷写要求](pbl-flash-requirements.md)。

### 3.4 生产发布清单

- [ ] 已替换占位安全算法（`AMBOOT_SECURITY_SEED` / `AMBOOT_SECURITY_KEY_MASK`；当前 `0x27` 仅为联调占位，禁止直接量产）
- [ ] `sbl/boot_table.c` 中的刷写段地址/大小与产品 Flash 布局、App 链接脚本一致；BootTable 魔数/版本变更时同步测试
- [ ] SBL ELF / BIN / MAP 已归档；`.bin` 大小 `<= 0x4000`，`_ebss <= 0x1FFFC000`
- [ ] 函数表头检查通过（magic、version、image_size，所有函数指针在镜像范围内）
- [ ] PBL BIN 大小 `<= 0xC000`；App 槽位末尾 8 字节保留给有效标记（由 SBL 的 `mark_app_valid()` 写入）
- [ ] 主机测试全部通过：`cmake --build build && (cd build && ctest --output-on-failure)`
- [ ] 若启用持久化：确认 `0x7F000` 不在任何 BootTable / App 槽位内，且保存只经 SBL 函数表执行
- [ ] 实际 S32K144 板卡验证 Flash 擦写时序、CAN 500 kbps 通信、看门狗与复位后 BootManager 保留区行为

---

## 4. 三个镜像的产物说明

| 镜像 | CMake 目标 | 产物（`build/arm/`） | 加载地址 | 大小限制 | 说明 |
|---|---|---|---|---|---|
| PBL | `arm-pbl` | `amboot-pbl.elf` / `.bin` / `.map` | `0x00000000`（P-Flash） | `<= 0xC000`（48 KiB） | 常驻 Flash；全部 UDS；`.boot_mgr` NOLOAD |
| **SBL** | `arm-sbl` | `amboot-sbl.elf` / **`.bin`** / `.map` | `0x1FFF8000`（SRAM_L） | `<= 0x4000`（16 KB） | 独立 BIN；经 UDS 下载到 RAM，由 PBL 调用；不烧录到 Flash |
| App | `app` 工程 `flash-images` | `app/build/PBL/APP.bin` 或 `.s19` | APP0 `0x0000C000` 起 | `<= 0x5FFF8` | 仅 App，不含 PBL 与有效标记 |
| JTAG 合并镜像 | 同上 | `app/build/JTAG/PBL_APP.hex` 或 `.bin` | `0x00000000` 起 | BIN `0x6C000` | PBL、APP0 及有效标记，不能作为诊断下载数据 |

所有 `.bin` 均由 `arm-none-eabi-objcopy -O binary` 生成，为平坦二进制、无额外包装头；下载地址由 UDS `0x34` 请求显式指定。PBL 烧录到 Flash 起始 `0x00000000`；SBL 只经 UDS 下载到 RAM，不占用 P-Flash；App 由 PBL/SBL 写入对应 BootTable 段。
