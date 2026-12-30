#  文档中心

本目录是 ``（auto MCU boot）项目的统一文档目录。`amboot (auto mcu bootloader)` 是面向 Cortex-M / RISC-V MCU 的平台化 Bootloader，采用 **PBL（Flash）+ RAM SBL（Secondary Bootloader）** 两阶段架构，支持 UDS/ISO-TP 刷写、多 App 分区与 BootTable 刷写段管理。

> 旧 `boot/` 原型已由 `amboot/` 替换并删除；`UDS_S32K144_Bootloader-master/` 仅作为只读参考保留。

## 文档索引

| 文档 | 内容 |
|---|---|
| [architecture.md](architecture.md) | 软件总体架构：L0–L5 分层、启动流程、BootManager、App 表、BootTable、Flash 引擎、SBL 加载、UDS/ISO-TP、持久化与风险矩阵 |
| [api.md](api.md) | 核心 API、HAL 接口、协议 API、App 集成 API、配置宏与返回值约定 |
| [porting-guide.md](porting-guide.md) | 新 MCU/平台移植方法：配置头文件、HAL/PAL 实现、链接脚本、CMake、验证清单 |
| [s32k144-memory.md](s32k144-memory.md) | S32K144 内存方案：Flash/RAM 布局、PBL/SBL/App 链接契约、BootManager、BootTable、Retention 与对齐约束 |
| [sbl-build.md](sbl-build.md) | SBL 独立裁剪编译方法、CMake 目标、SBL 生产 `.bin` 生成与校验方案 |
| [solution-evaluation.md](solution-evaluation.md) | 关键方案选型评估、权衡、风险与旧 `boot/` 问题说明 |

## 快速构建与测试

代码根目录为 `amboot/`，构建统一使用 **CMake + GCC**（S32K144 交叉目标使用 `arm-none-eabi-gcc`）：

```bash
cd boot
cmake -S . -B build
cmake --build build
cd build && ctest --output-on-failure
```

S32K144 交叉镜像（可选，需要 `arm-none-eabi-gcc` 与 `arm-none-eabi-objcopy`）：

```bash
cd boot
cmake -S . -B build -DAMBOOT_BUILD_ARM=ON
cmake --build build --target arm-pbl
cmake --build build --target arm-sbl
```

生成文件位于 `boot/build/arm/`：

- `amboot-pbl.elf` / `amboot-pbl.bin`（链接 Flash `0x00000000`，<= 48 KiB）
- `amboot-sbl.elf` / `amboot-sbl.bin`（链接 SRAM_L `0x1FFF8000`，<= 16 KB，单独裁剪编译）

### APP 一次构建，按刷写方式输出

从仓库根目录执行（需 CMake 3.28+、ARM GCC 工具链及 Python 3）：

```bash
cmake -S app -B app/build --toolchain cmake/arm-none-eabi-s32k144.cmake
cmake --build app/build --target flash-images
```

默认构建也生成以下文件。APP 工程自动构建 PBL，将其转换为 `generated/pbl_image.c` 中的只读数组并链接到 `0x00000000`，不需要手动复制 PBL。

| 用途 | 文件（相对 `app/build/`） | 内容与用法 |
|---|---|---|
| JTAG / SWD 首次烧录 | `JTAG/PBL_APP.hex` 或 `JTAG/PBL_APP.bin` | PBL + APP0 + 有效标记。HEX 自带地址；BIN 从 `0x00000000` 写入，空隙填 `FF`。烧录后复位，从 PBL 启动。 |
| PBL 诊断升级 | `PBL/APP.bin` 或 `PBL/APP.s19` | 仅 APP0，起点 `0x0000C000`。建议直接下载 BIN；使用 S19 时先解析数据记录，不发送文本。有效标记由 `FF01` 提交。 |

不要把合并镜像作为 UDS 的 APP 数据发送。`output.elf` 含 PBL 数组与 APP 调试符号，ELF 入口仍为 APP；不再生成旧的顶层 `output.bin`、`output.hex`。RAM SBL 仍由 Boot 工程单独构建，见 [刷写步骤与验证](pbl-flash-requirements.md#4-本项目已确认的联调协议)。

### APP 上板检查

1. 从 PBL 启动 APP 后，调试器应能看到 FreeRTOS 的 `Diag`、`LED`、空闲和定时器任务。RGB 三色灯每 2 s 轮换一次（红 PTB4 → 绿 PTB5 → 蓝 PTE8，低电平点亮），完整周期 6 s。诊断任务运行满 1 s 后，BootManager 的 `attempt_count` 应清零。
2. 在 `0x682` 发送 `10 02`，确认 `0x602` 返回 `50 02`。在 5 s 内发送 `11 02`，等待复位后的 PBL 回应 `51 02`。
3. 再发送 `10 02`，收到 `50 02` 后读取 `22 F1 07`，预期 `62 F1 07` 加 30 字节指纹。仅收到第一次 `50 02` 不能证明已进入 PBL。

## 源码目录概览

```text
amboot/
├── common/                  # PBL、SBL 与 App 共用
│   ├── include/amboot/      # compiler.h、boot_manager.h（含 BootManager 契约常量）、amboot_app.h
│   └── core/                # boot_manager.c（PBL 与 App 共用）、amboot_app.c（仅 App 调用）
├── boot/                    # Bootloader：PBL + SBL（见 boot/README.md）
├── app/                     # 独立 App 工程（链接 common/）
├── doc/                     # 架构与接口文档
└── security/                # 0x27 安全算法辅助
```

## 关键约束（C1–C8 摘要）

| 编号 | 约束 |
|---|---|
| C1 | PBL 常驻 Flash，SBL 运行于 RAM；Flash 擦写只由 RAM SBL 执行 |
| C2 | 正常启动路径零外设初始化（不配置 PCC/SCG/PORT/CAN/NVIC；入口仅关闭复位默认使能的 WDOG），仅操作内核寄存器与允许的 Retention 位 |
| C3 | 外设初始化集中在 `boot_flash_mode_init()` |
| C4 | 控制标志使用成对值 + 位取反字段 |
| C5 | 启动失败计数只用单个 `attempt_count` 字段 |
| C6 | 连续 3 次启动失败后标记耗尽并切换候选，无候选则停留刷写模式 |
| C7 | 多 App 分区，按优先级选择并支持耗尽回退 |
| C8 | 分层可移植：核心不直接访问寄存器，平台差异封装在 HAL/PAL |

详细约束与设计说明见 [architecture.md](architecture.md) 和项目根目录 `.agent/agent.md`。


MCU CAN0,PCB CAN1