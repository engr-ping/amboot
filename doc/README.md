# aboot 文档中心

本目录是 `aboot`（auto MCU boot）项目的统一文档目录。`aboot` 是面向 Cortex-M / RISC-V MCU 的平台化 Bootloader，采用 **PBL（Flash）+ RAM SBL（Secondary Bootloader）** 两阶段架构，支持 UDS/ISO-TP 刷写、多 App 分区与 BootTable 刷写段管理。

> 旧 `boot/` 原型已由 `aboot/` 替换并删除；`UDS_S32K144_Bootloader-master/` 仅作为只读参考保留。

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

代码根目录为 `aboot/`，构建统一使用 **CMake + GCC**（S32K144 交叉目标使用 `arm-none-eabi-gcc`）：

```bash
cd aboot
cmake -S . -B build
cmake --build build
cd build && ctest --output-on-failure
```

S32K144 交叉镜像（可选，需要 `arm-none-eabi-gcc` 与 `arm-none-eabi-objcopy`）：

```bash
cd aboot
cmake -S . -B build -DABOOT_BUILD_ARM=ON
cmake --build build --target arm-pbl
cmake --build build --target arm-sbl
cmake --build build --target arm-app
```

生成文件位于 `aboot/build/arm/`：

- `aboot-pbl.elf` / `aboot-pbl.bin`（链接 Flash `0x00000000`，<= 32 KB）
- `aboot-sbl.elf` / `aboot-sbl.bin`（链接 SRAM_L `0x1FFF8000`，<= 16 KB，单独裁剪编译）
- `app-example.elf` / `app-example.bin`（示例 App，链接 APP0 `0x00008000`）

## 源码目录概览

```text
aboot/
├── include/aboot/         # 公共配置、核心接口与 BootTable 定义
├── core/                  # L3 平台无关核心：启动决策、BootManager、App 表、Flash 引擎、SBL 加载
├── protocol/              # L4 协议层：ISO-TP、UDS 服务、刷写服务
├── hal/                   # L1 HAL 接口头
├── pal/
│   ├── common/            # 通用软件 CRC32 HAL
│   ├── sim/               # 主机模拟 PAL（Flash/RAM/CAN/时间/初始化计数）
│   └── s32k144/           # S32K144 PAL：FTFC、FlexCAN、时钟、引脚、SysTick、WDOG、Retention
├── pbl/                   # PBL 启动文件与链接脚本
├── sbl/                   # SBL 独立入口、BootTable（boot_table.c）、启动文件与链接脚本
├── examples/app/          # 示例 App 集成代码与链接脚本
├── tests/                 # 主机模拟 CTest 测试
└── CMakeLists.txt         # CMake + GCC 构建脚本
```

## 关键约束（C1–C8 摘要）

| 编号 | 约束 |
|---|---|
| C1 | PBL 常驻 Flash，SBL 运行于 RAM；Flash 擦写只由 RAM SBL 执行 |
| C2 | 正常启动路径零外设初始化（不配置 PCC/SCG/PORT/CAN/WDOG/NVIC），仅操作内核寄存器与允许的 Retention 位 |
| C3 | 外设初始化集中在 `boot_flash_mode_init()` |
| C4 | 控制标志使用成对值 + 位取反字段 |
| C5 | 启动失败计数只用单个 `attempt_count` 字段 |
| C6 | 连续 3 次启动失败后标记耗尽并切换候选，无候选则停留刷写模式 |
| C7 | 多 App 分区，按优先级选择并支持耗尽回退 |
| C8 | 分层可移植：核心不直接访问寄存器，平台差异封装在 HAL/PAL |

详细约束与设计说明见 [architecture.md](architecture.md) 和项目根目录 `.agent/agent.md`。
