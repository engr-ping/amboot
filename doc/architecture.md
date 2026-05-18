# UDS Bootloader 架构设计

## 整体架构

```
┌─────────────────────────────────────────────┐
│                  Application                 │
├─────────────────────────────────────────────┤
│              UDS Services Layer              │
│  (SessionControl, SecurityAccess,            │
│   RequestDownload, TransferData,             │
│   RoutineControl, ECUReset, etc.)            │
├─────────────────────────────────────────────┤
│           ISO-TP Transport Layer             │
│    (ISO 15765-2, CAN 2.0 + CAN-FD)          │
├─────────────────────────────────────────────┤
│       CAN/CAN-FD Driver (HAL抽象层)          │
├─────────────────────────────────────────────┤
│     Flash Driver  │  Boot Manager  │  CRC    │
├─────────────────────────────────────────────┤
│          Hardware Abstraction Layer          │
└─────────────────────────────────────────────┘
```

## 目录结构

```
carboot/
├── CMakeLists.txt              # 构建系统（芯片/总线宏定义入口）
├── cmake/
│   ├── arm-none-eabi.cmake     # ARM交叉编译工具链
│   └── tri-core.cmake          # TriCore交叉编译工具链
├── doc/
│   └── architecture.md         # 本文档
├── config/
│   ├── bootloader_config.h     # 可配置参数（地址、超时、ID等）
│   └── flash_layout.h         # Flash分区布局
├── hal/                        # 硬件抽象层接口（与芯片无关）
│   ├── hal_can.h / .c          # CAN/CAN-FD接口（含CAN-FD帧格式定义）
│   ├── hal_flash.h / .c
│   ├── hal_timer.h / .c
│   └── hal_uart.h / .c         # 预留串口
├── core/                       # 核心逻辑
│   ├── boot_manager.h / .c     # 启动管理：App有效性检查、跳转
│   ├── flash_engine.h / .c     # 刷写引擎：擦除/写入/校验
│   └── crc.h / .c              # CRC校验
├── uds/                        # UDS协议栈
│   ├── iso15765.h / .c         # ISO-TP传输层（CAN 2.0 + CAN-FD）
│   ├── uds_services.h / .c     # UDS服务集
│   └── uds_server.h / .c       # UDS服务器主循环
├── app/                        # 应用入口
│   └── main.c
└── ports/                      # 移植目录（按芯片型号组织）
    ├── stm32/                  # STM32移植
    ├── tc3xx/                  # TC3xx移植
    ├── s32g/                   # S32G移植
    └── sim/                    # PC模拟（用于协议栈验证）
```

## CMake 宏定义设计

芯片型号和总线类型通过 CMake 选项在编译期确定，零运行时开销。

### 构建选项

| 选项 | 可选值 | 默认值 | 说明 |
|------|--------|--------|------|
| `CHIP` | `STM32` `TC3XX` `S32G` `SIM` | `SIM` | 目标MCU型号 |
| `BUS`  | `CAN` `CANFD` | `CANFD` | 总线类型 |

### 编译期宏

| 宏 | 说明 |
|----|------|
| `CHIP_STM32` / `CHIP_TC3XX` / `CHIP_S32G` / `CHIP_SIM` | 芯片型号 |
| `BUS_CAN` / `BUS_CANFD` | 总线类型 |
| `CANFD_ENABLED` | 0 或 1，CAN-FD 使能 |

### 构建示例

```bash
# STM32 + CAN-FD
cmake -DCHIP=STM32 -DBUS=CANFD -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake ..

# TC3xx + CAN-FD
cmake -DCHIP=TC3XX -DBUS=CANFD -DCMAKE_TOOLCHAIN_FILE=cmake/tri-core.cmake ..

# 模拟环境 + CAN（用于PC端协议栈验证）
cmake -DCHIP=SIM -DBUS=CAN ..
```

## CAN-FD HAL 接口

```c
typedef enum {
    CAN_FRAME_CLASSIC = 0,   /* CAN 2.0, 最大8字节 */
    CAN_FRAME_FD_NO_BRS,     /* CAN-FD, 无速率切换, 最大64字节 */
    CAN_FRAME_FD_WITH_BRS,   /* CAN-FD, 有速率切换, 最大64字节 */
} can_frame_type_t;

typedef struct {
    uint32_t          id;         /* CAN ID (11-bit或29-bit) */
    uint8_t           extended;   /* 0=标准帧, 1=扩展帧 */
    can_frame_type_t  type;       /* 帧类型 */
    uint8_t           dlc;        /* 数据长度(0~64) */
    uint8_t           data[64];   /* payload */
} can_frame_t;

typedef struct {
    uint32_t nominal_bitrate;     /* 仲裁段波特率 */
    uint32_t data_bitrate;        /* 数据段波特率 (CAN-FD) */
    uint8_t  fd_mode;             /* 0=CAN 2.0 only, 1=CAN-FD */
} can_bitrate_config_t;
```

## ISO-TP 传输层

基于 ISO 15765-2，支持 CAN 2.0 和 CAN-FD。

### 帧类型

| 帧类型 | CAN 2.0 | CAN-FD |
|--------|---------|--------|
| SF (单帧) | 最大 7 字节 | 最大 63 字节 |
| FF (首帧) | 最大 4095 字节 | 最大 4GB |
| CF (连续帧) | 最大 7 字节 | 最大 63 字节 |
| FC (流控帧) | 3 字节 | 3 字节 |

### 寻址模式

- 标准寻址（11-bit ID）：默认
- 扩展寻址（29-bit ID）：可选

## UDS 服务列表

| 服务 ID | 名称 | 说明 |
|---------|------|------|
| 0x10 | DiagnosticSessionControl | 会话控制（默认/编程/扩展） |
| 0x11 | ECUReset | ECU复位 |
| 0x14 | ClearDTC | 清除DTC（预留） |
| 0x22 | ReadDataByIdentifier | 读取数据（版本信息等） |
| 0x27 | SecurityAccess | 安全访问（空桩，预留） |
| 0x31 | RoutineControl | 例程控制（擦除/校验） |
| 0x34 | RequestDownload | 请求下载 |
| 0x36 | TransferData | 数据传输 |
| 0x37 | RequestTransferExit | 传输退出 |
| 0x3E | TesterPresent | 心跳保持 |

## 刷写流程

```
Idle
  → 0x10 DiagnosticSessionControl (Programming Session)
  → 0x27 SecurityAccess (Unlock)              [空桩]
  → 0x34 RequestDownload (addr, size)
  → 0x36 TransferData (block 1..N)
  → 0x37 RequestTransferExit
  → 0x31 RoutineControl (verify CRC)
  → 0x11 ECUReset
  → Jump to App
```

## Flash 分区布局

```
┌──────────────────────┐ 0x0800_0000
│                      │
│    Bootloader        │  32 KB
│                      │
├──────────────────────┤ 0x0800_8000
│                      │
│    Application       │  480 KB
│                      │
├──────────────────────┤ 0x0807_FFFC
│    App Flag (magic)  │  4 B
└──────────────────────┘ 0x0808_0000
```

## 关键配置参数

| 参数 | 值 | 说明 |
|------|-----|------|
| `BL_CAN_PHY_REQUEST_ID` | 0x7DF | 物理请求CAN ID |
| `BL_CAN_RESPONSE_ID` | 0x7CF | 响应CAN ID |
| `BL_FLASH_SIZE` | 32 KB | Bootloader大小 |
| `BL_APP_MAX_SIZE` | 480 KB | App最大大小 |
| `BL_TRANSFER_BLOCK_SIZE` | 4096 | TransferData块大小 |
| `BL_S3SERVER_TIMEOUT_MS` | 5000 | Session超时 |
| `BL_TP_STMIN_MS` | 0 | 最小分离时间 |

## 关键设计决策

| 决策 | 选择 | 理由 |
|------|------|------|
| 语言 | C (C99) | 嵌入式标准，可移植性好 |
| 构建系统 | CMake only | 跨平台，工具链文件支持交叉编译 |
| 芯片/总线切换 | CMake宏定义 | 编译期确定，零运行时开销 |
| HAL策略 | 接口在hal/，实现在ports/ | 方便移植到不同MCU |
| ISO-TP | 自研实现 | 轻量，不依赖AUTOSAR，可控 |
| CAN支持 | CAN 2.0 + CAN-FD | CAN-FD提升刷写速度6~8倍 |
| 寻址 | 标准寻址为主 | 汽车电子主流，简化实现 |
| 缓冲区 | 静态分配 | 避免堆碎片，确定性行为 |
| App检测 | CRC32 + 魔数 | 简单可靠，快速检查 |

## 后续扩展

- DoIP (ISO 13400-2) 以太网诊断
- Secure Boot + 固件签名验证
- 多核SoC支持（TC3xx等）
- DCM/DEM模块（AUTOSAR兼容）
- 串口刷写通道（XModem/自定义协议）
- 多区刷写（A/B分区切换 + 回滚）
- 刷写进度回调（0x31 RoutineControl 进度上报）
