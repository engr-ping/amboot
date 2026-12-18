# SBL 独立编译与生产 BIN 方案

本文档说明如何将 `aboot` 的 RAM SBL（Secondary Bootloader）作为**独立裁剪镜像**编译，并生成用于产线/UDS 下载的 `.bin` 文件、校验产物以及生产发布注意事项。

相关文件：

- `aboot/CMakeLists.txt`：CMake + GCC/ARM 工具链构建定义
- `aboot/sbl/startup_s32k144.S`、`aboot/sbl/sbl_main.c`
- `aboot/sbl/s32k144_sbl.ld`
- `aboot/sbl/boot_table.c`
- `aboot/pbl/s32k144_pbl.ld`、`aboot/pbl/startup_s32k144.S`
- `aboot/examples/app/s32k144_app.ld`、`aboot/examples/app/startup_s32k144.S`

---

## 1. 独立裁剪原则与源码清单

SBL 运行于 SRAM_L `0x1FFF8000`（16 KB 窗口），由 PBL 通过 UDS 下载并跳转，必须独立裁剪，不能把 PBL 启动决策/App 表/SBL 加载器带进来；PBL 也不能链接 SBL 的 Flash 引擎和 BootTable。

| 模块 | PBL（`ABOOT_PLATFORM_S32K144`，不定义 `ABOOT_TARGET_SBL`） | RAM SBL（额外定义 `ABOOT_TARGET_SBL`） | App 示例 |
|---|---|---|---|
| `core/boot_main.c` | 包含（完整启动决策 + 刷写入口） | 包含（仅 `boot_flash_mode_init/loop`，`#if ABOOT_IS_PBL` 裁剪掉 `boot_decide/boot_main`） | — |
| `core/app_table.c` | 包含 | **排除** | — |
| `core/boot_jump.c` | 包含 | **排除** | — |
| `core/sbl_loader.c` | 包含 | **排除** | — |
| `core/aboot_app.c` | 排除 | **排除** | 包含 |
| `core/boot_manager.c` | 包含 | 包含 | 包含 |
| `core/boot_persist.c` | 包含 | 包含（可选持久化保存/访问） | — |
| `core/crc32.c` | 包含 | 包含 | — |
| `core/flash_engine.c` | **排除**（PBL 不得擦写 Flash） | 包含 | — |
| `sbl/boot_table.c` | **排除**（PBL 不解析 BootTable） | 包含（SBL 内嵌刷写段表） | — |
| `sbl/sbl_main.c` | — | 包含 | — |
| `protocol/boot_protocol.c` | 包含 | 包含 | — |
| `protocol/flash_service.c` | 包含（PBL 分支只下载 SBL 到 RAM） | 包含（SBL 分支按 BootTable 写 Flash） | — |
| `protocol/isotp.c`、`protocol/uds_server.c` | 包含 | 包含 | — |
| `pal/common/hal_crc_sw.c` | 包含 | 包含 | — |
| `pal/s32k144/hal_*.c`（10 个文件） | 包含 | 包含 | 仅 `hal_system_s32k144.c`（示例） |

SBL 源码清单（与 `CMakeLists.txt` 中 `ABOOT_ARM_SBL_SRCS` 一致）：

```text
sbl/startup_s32k144.S
sbl/boot_table.c
sbl/sbl_main.c
core/boot_main.c
core/boot_manager.c
core/boot_persist.c
core/crc32.c
core/flash_engine.c
protocol/boot_protocol.c
protocol/flash_service.c
protocol/isotp.c
protocol/uds_server.c
pal/common/hal_crc_sw.c
pal/s32k144/hal_clock_s32k144.c
pal/s32k144/hal_comm_s32k144.c
pal/s32k144/hal_flash_s32k144.c
pal/s32k144/hal_irq_s32k144.c
pal/s32k144/hal_memory_s32k144.c
pal/s32k144/hal_pinmux_s32k144.c
pal/s32k144/hal_system_s32k144.c
pal/s32k144/hal_time_s32k144.c
pal/s32k144/hal_wdog_s32k144.c
```

PBL 源码清单（与 `CMakeLists.txt` 中 `ABOOT_ARM_PBL_SRCS` 一致）：

```text
pbl/startup_s32k144.S
core/app_table.c
core/boot_jump.c
core/boot_main.c
core/boot_manager.c
core/boot_persist.c
core/crc32.c
core/sbl_loader.c
protocol/boot_protocol.c
protocol/flash_service.c
protocol/isotp.c
protocol/uds_server.c
pal/common/hal_crc_sw.c
pal/s32k144/hal_*.c（10 个文件）
```

App 示例源码清单（`ABOOT_ARM_APP_SRCS`）：

```text
examples/app/startup_s32k144.S
examples/app/app_example.c
core/aboot_app.c
core/boot_manager.c
pal/s32k144/hal_system_s32k144.c
```

> 说明：主机模拟测试中的 `aboot_host_sbl` 同样使用裁剪后的 SBL 源码集合（不含 `app_table.c`、`boot_jump.c`、`sbl_loader.c`、`aboot_app.c`），以确保 SBL 不依赖 PBL 专属符号；`test_uds_sbl` 链接该库。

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

`arm-sbl` 是独立的 custom target，只编译上述 SBL 源文件，不需要先构建 PBL 或 App；修改 `sbl/boot_table.c`、`sbl/` 或共享的 `core/protocol/pal` 源文件后执行同一条命令即可重新生成 SBL。

生成产物（默认位于 `aboot/build/arm/`）：

| 文件 | 说明 |
|---|---|
| `aboot-sbl.elf` | 带调试信息/符号的 ELF，链接地址 `0x1FFF8000` |
| `aboot-sbl.bin` | **生产下载使用**：`objcopy -O binary` 生成的平坦二进制，加载地址固定 `0x1FFF8000` |
| `aboot-sbl.map` | 链接 map，用于检查段地址、`.bss` 末尾和链接窗口占用 |

可选生成 HEX（供调试器/编程器使用）：

```bash
arm-none-eabi-objcopy -O ihex build/arm/aboot-sbl.elf build/arm/aboot-sbl.hex
```

### 2.3 CMake 实际执行的编译参数

SBL 编译定义与参数（来自 `CMakeLists.txt`）：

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
  sbl/startup_s32k144.S <ABOOT_ARM_SBL_SRCS>
  -lgcc -o <build>/arm/aboot-sbl.elf

arm-none-eabi-objcopy -O binary <build>/arm/aboot-sbl.elf <build>/arm/aboot-sbl.bin
```

### 2.4 不依赖 CMake 的等价手工编译命令（CI/产线脚本参考）

若产线脚本需要直接调用工具链，可使用与 CMake 相同的源文件清单与参数：

```bash
cd aboot
mkdir -p build/arm
TOOL=/opt/gcc-arm/bin
CFLAGS="-mcpu=cortex-m4 -mthumb -mfloat-abi=soft -std=c99 -Os \
  -Wall -Wextra -Werror -ffreestanding -fno-builtin \
  -fdata-sections -ffunction-sections \
  -DABOOT_PLATFORM_S32K144 -DABOOT_TARGET_SBL -Iinclude -I."

$TOOL/arm-none-eabi-gcc $CFLAGS \
  -T sbl/s32k144_sbl.ld -nostdlib -Wl,--gc-sections \
  -Wl,-Map=build/arm/aboot-sbl.map \
  sbl/startup_s32k144.S \
  sbl/boot_table.c sbl/sbl_main.c \
  core/boot_main.c core/boot_manager.c core/boot_persist.c \
  core/crc32.c core/flash_engine.c \
  protocol/boot_protocol.c protocol/flash_service.c \
  protocol/isotp.c protocol/uds_server.c \
  pal/common/hal_crc_sw.c \
  pal/s32k144/hal_clock_s32k144.c \
  pal/s32k144/hal_comm_s32k144.c \
  pal/s32k144/hal_flash_s32k144.c \
  pal/s32k144/hal_irq_s32k144.c \
  pal/s32k144/hal_memory_s32k144.c \
  pal/s32k144/hal_pinmux_s32k144.c \
  pal/s32k144/hal_system_s32k144.c \
  pal/s32k144/hal_time_s32k144.c \
  pal/s32k144/hal_wdog_s32k144.c \
  -lgcc -o build/arm/aboot-sbl.elf

$TOOL/arm-none-eabi-objcopy -O binary \
  build/arm/aboot-sbl.elf build/arm/aboot-sbl.bin
```

> 建议优先使用 CMake 的 `arm-sbl` 目标，避免源文件清单与 `CMakeLists.txt` 漂移；手工命令主要用于产线流水线核对。

---

## 3. SBL 生产 BIN 文件规格

### 3.1 镜像格式

- **格式**：原始平坦二进制（raw binary），无文件头、无额外封装头。
- **链接/加载地址**：固定 `ABOOT_SBL_BASE = 0x1FFF8000`（SRAM_L 前 16 KB）。下载 `0x34` 请求中的地址必须为 `0x1FFF8000`，长度为 `.bin` 文件字节数。
- **最大长度**：`<= ABOOT_SBL_SIZE = 0x4000`（16384 字节）。PBL 的 `sbl_loader_begin()` 与 `0x34` 校验会拒绝超过 16 KB 的长度。
- **段内容**：
  - 包含 `.isr_vector`（偏移 0）、`.text`、`.rodata`、`.data`（`.data` 的 LMA==VMA，位于平坦镜像中）；
  - **不包含** `.bss`（`NOLOAD`）与 `.boot_mgr`（`NOLOAD`）；`.bss` 由 SBL 启动代码在 SRAM_L 窗口中清零，`.boot_mgr` 位于 `0x20000000` 独立保留区；
  - **不包含** 链接符号表、调试信息、未来 RAM 空洞或 Flash 填充。
- **首 8 字节必须为合法向量表**：
  - 偏移 0：初始 MSP（当前为 `0x20008000`，小端 `00 80 00 20`）；
  - 偏移 4：Reset_Handler 地址（Thumb 地址 bit0=1，位于 `0x1FFF8000..0x1FFFBFFF`，例如 `xx xx 80 1F`）。
- **BootTable 内嵌在 `.rodata` 中**（`sbl/boot_table.c`），即使不单独导出，也随 SBL `.bin` 一起下载；PBL 不读取它。

### 3.2 构建后检查（生产门禁）

```bash
# 1) ELF 段布局与大小
arm-none-eabi-size build/arm/aboot-sbl.elf
arm-none-eabi-objdump -h build/arm/aboot-sbl.elf | sed -n '1,40p'
arm-none-eabi-objdump -s -j .isr_vector build/arm/aboot-sbl.elf

# 2) BIN 文件大小
wc -c build/arm/aboot-sbl.bin
# 必须 <= 16384 (0x4000)

# 3) 检查输出首 8 字节（向量表）
od -An -tx1 -N8 build/arm/aboot-sbl.bin
# 期望 MSP 小端 00 80 00 20；第二字 PC 在 0x1FFF8000..0x1FFFBFFF 且最低位为 1

# 4) 检查 ELF 各段地址与 .bss 末尾（确保 SBL 全部占用 <= 0x1FFFC000）
# 期望：.isr_vector 起始 0x1FFF8000；map 中 _ebss <= 0x1FFFC000
arm-none-eabi-nm -n build/arm/aboot-sbl.elf | grep -E '_sbss|_ebss|_sdata|_edata|_estack|Reset_Handler'

# 5) 计算生产下载用 CRC32（IEEE 802.3，与 PBL/SBL 协议一致）
python3 - <<'PY'
import zlib
data = open('build/arm/aboot-sbl.bin', 'rb').read()
print('size =', len(data), 'crc32 = 0x%08X' % (zlib.crc32(data) & 0xFFFFFFFF))
PY
```

检查通过标准：

1. `.isr_vector` 位于 `0x1FFF8000`，ELF 的入口/复位向量指向 SBL 窗口内 Thumb 地址；
2. `.bin` 大小 `8 <= size <= 0x4000`；
3. map/符号显示 `_ebss <= 0x1FFFC000`（`.text + .rodata + .data + .bss` 全部位于 16 KB 窗口；`.bss` 虽然不在 `.bin` 中，但运行时需要空间，必须计入容量）；
4. 首 8 字节 MSP/PC 合法，且与 `sbl_loader_validate()` 的校验规则一致；
5. 若启用 `ABOOT_REQUIRE_DOWNLOAD_CRC=1`，同时确认 PBL 与 SBL 编译定义一致。

当前实现的参考规模（`-Os`，随功能增加会变化）：SBL 可加载部分约 9.8 KB、`.bss` 约 4.2 KB，总计约 14 KB，距离 16 KB 约 2 KB 余量；若增加功能导致接近上限，可考虑精简 `ABOOT_TP_BUFFER_SIZE`、关闭不使用模块或优化字符串/协议代码，并使用 `arm-none-eabi-size`/map 确认。

### 3.3 产线/UDS 下载流程

1. 产线工具读取 `aboot-sbl.bin`，记录 `size` 与 `CRC32`（对完整文件字节计算，不包含 `.bss` 和 `.boot_mgr`）。
2. PBL 进入刷写模式后：
   - `0x10 0x02` 进入编程会话；
   - `0x27` 种子/密钥解锁（当前为占位算法，生产必须替换）；
   - `0x34 0x00 0x44 0x1FFF8000 <size_be32>`：下载地址固定 `0x1FFF8000`，长度即 `.bin` 字节数；
   - 多次 `0x36` 传输 `.bin` 全部字节（BSC 从 1 递增）；
   - `0x37` 结束传输，可选携带 4 字节大端 CRC32；
   - `0x31 0x01 0xFF 0x01`（可选携带 CRC32）校验并触发延迟跳转到 SBL。
3. SBL 接管后重新初始化 CAN/时钟/Flash，处于编程会话且安全等级 1 已解锁；上位机轮询 `0x3E` 确认 SBL 就绪。
4. 后续 App 下载由 SBL 按 `sbl/boot_table.c` 的 BootTable 校验目标段并擦写；SBL `0x31 FF01` 写入 App 有效魔法，`0x11` 复位后 PBL 正常启动新 App。

> 若希望强制下载 CRC，在编译时向 PBL 与 SBL 都加入 `-DABOOT_REQUIRE_DOWNLOAD_CRC=1`（例如在 `aboot/CMakeLists.txt` 的 `ABOOT_ARM_CFLAGS` 或对应编译定义中追加），上位机必须按协议携带大端 CRC32；默认配置为 0，允许简单上位机省略 CRC。

### 3.4 生产发布清单

- [ ] 已替换占位安全算法（`ABOOT_SECURITY_SEED` / `ABOOT_SECURITY_KEY_MASK`，当前 `0x27` 为联调占位，禁止直接量产）
- [ ] 已确认 `sbl/boot_table.c` 中的刷写段地址/大小与产品 Flash 布局、App 链接脚本一致；BootTable 魔数/版本变更时同步测试
- [ ] SBL ELF/BIN/MAP 已归档，`.bin` 大小 <= `0x4000`，`_ebss <= 0x1FFFC000`
- [ ] 向量表检查通过（MSP=`0x20008000`，PC 在 `0x1FFF8000..0x1FFFBFFE` 且 Thumb 位=1）
- [ ] PBL BIN 大小 <= `0x8000`，App BIN 位于对应槽位且末尾有效标记由 SBL Finalize 写入；App 槽位最后 8 字节保留
- [ ] 主机/测试全部通过：`cmake --build build && (cd build && ctest --output-on-failure)`
- [ ] 若启用持久化：确认 `0x7F000` 不在任何 BootTable/App 槽位内，且仅在 RAM SBL 保存
- [ ] 实际 S32K144 板卡验证 Flash 擦写时序、CAN 500 kbps 通信、看门狗与复位后 BootManager Retention 行为

---

## 4. PBL / App BIN 产物说明（配套）

| 目标 | 命令 | 产物（`build/arm/`） | 加载地址 | 大小限制 | 说明 |
|---|---|---|---|---|---|
| PBL | `cmake --build build --target arm-pbl` | `aboot-pbl.elf` / `aboot-pbl.bin` / `.map` | `0x00000000`（P-Flash） | `<= 0x8000`（32 KB） | `.data` LMA 在 Flash，`.boot_mgr` NOLOAD 排除，无 RAM 空洞 |
| SBL | `cmake --build build --target arm-sbl` | `aboot-sbl.elf` / `aboot-sbl.bin` / `.map` | `0x1FFF8000`（SRAM_L） | `<= 0x4000`（16 KB） | 独立裁剪镜像，经 UDS 下载，不直接烧录到 Flash |
| App 示例 | `cmake --build build --target arm-app` | `app-example.elf` / `app-example.bin` / `.map` | `0x00008000`（APP0） | `<= APP0_SIZE - 8`（建议） | `APP` 示例；生产 App 按槽位修改链接脚本并保留末尾 8 字节有效短语区 |

所有 `.bin` 均由 `arm-none-eabi-objcopy -O binary` 生成，采用平坦二进制格式，无额外包装头；下载地址由 UDS `0x34` 请求显式指定。PBL 生产烧录到 Flash 起始 `0x00000000`，App 由 SBL 下载到对应 BootTable 段；SBL 只经 UDS 下载到 RAM 执行，不占用 P-Flash 分区。
