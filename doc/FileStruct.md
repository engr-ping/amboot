



# 一、编码规范

## 1. 总原则

- **MCAL 厂商代码不重命名、不手改**，保持 AUTOSAR 风格 `PascalCase`。
- **项目自有代码统一 `snake_case`**，用前缀表达层级和模块归属。
- **命名前缀即边界**：看前缀判断代码属于哪层、该被谁调用。
- **不使用类型匈牙利命名法**，如 `dwTime`、`ucBuffer`。
- **一致性优先于个人风格**，由 `clang-format` 和 CI 固化。
- 采用Barr-C 与 MISRA C微基石的编码规范，便于与行业，GitHub 开源代码对接

## 2. 命名规则

| 对象 | 规则 | 示例 |
| :--- | :--- | :--- |
| MCAL 厂商 API/类型 | 保持原样，`PascalCase`，类型无 `_t` | `Can_Write()`、`Adc_ChannelType` |
| 项目函数 | `snake_case` + 层级/模块前缀 | `bsp_clock_init()`、`drv_sensor_read()`、`app_pid_update()` |
| 项目类型 | `snake_case` + `_t` | `sensor_data_t`、`drv_spi_config_t` |
| 宏/常量/枚举值 | `UPPER_SNAKE_CASE` + 模块前缀 | `DRV_SPI_MAX_FREQ_HZ`、`APP_STATE_IDLE` |
| static 变量 | `s_` + `snake_case` | `s_tx_buffer` |
| 全局变量 | 模块前缀 + `snake_case`，慎用 | `pm_reg_ctx` |
| 结构体成员 | `snake_case` | `sample_rate_hz` |
| OSAL 接口 | `osal_` + `snake_case` | `osal_mutex_lock()`、`osal_delay_ms()` |
| 项目 OSIF 胶水 | `osif_` + `snake_case` | `osif_enter_critical()` |
| 厂商 OsIf | 保持 `OsIf_` 原样 | `OsIf_GetCounter()` |
| 文件名 | 小写 `snake_case`，带层级前缀，`.c/.h` 同名 | `drv_temp_sensor.c/.h`、`bsp_clock.c/.h` |
| 头文件保护 | 全大写路径/文件名 | `DRV_TEMP_SENSOR_H` |

## 3. Include 与依赖边界

依赖方向固定：

```text
app → svc → drv → bsp → osif → hal/mcal → 硬件
```

| 层 | 允许 include | 禁止 include |
| :--- | :--- | :--- |
| `app/` | `svc_`、`osal_` | `drv_`、`bsp_`、`osif_`、`hal/mcal` |
| `svc/` | `drv_`、`osal_` | MCAL、`bsp_` 内部头 |
| `drv/` | `bsp_`、`osal_` | MCAL 直接头、`app_` |
| `bsp/` | `osif_`、MCAL 公开接口 | `app_`、`svc_`、`drv_` |
| `os/osal/` | OS port 实现 | MCAL、`bsp_` |
| `os/osif/` | 厂商 OsIf/MCAL | `osal_`、`app_` |
| `hal/mcal/` | 厂商自身依赖 | 项目业务代码、手写胶水 |

补充：

- `app/` **绝对不直接 `#include "Can.h"` 等 MCAL 头文件**。
- `osif/` 不暴露给 `app/`，只给 `bsp/` 和 MCAL 胶水使用。
- 使用 include 路径前缀，不用 `../../` 相对路径穿透层级。
- 公开头放 `include/`，内部头放 `src/` 或私有目录。

## 4. 格式与工具

- 项目自有代码统一 `clang-format`。
- `product/src/hal/mcal/**` 设置 `DisableFormat: true`。
- CI 增加 include 边界检查：`app/` 不得包含 `hal/`、`mcal`、`osif_`。
- 生成代码只读，不手改；修改配置或工具工程后重新生成。

---

# 二、文件夹规范

## 1. 完整目录树

```text
product/
├── src/                          # 项目代码根
│   ├── app/                      # 应用层
│   │   ├── include/
│   │   └── src/
│   ├── svc/                      # 服务层
│   │   ├── include/
│   │   └── src/
│   ├── drv/                      # 设备驱动层
│   │   ├── include/
│   │   └── src/
│   ├── bsp/                      # 板级支持，保持薄，与配置工具生成内容
│   │   ├── include/
│   │   └── src/
│   ├── os/                       # OS 隔离相关
│   │   ├── osal/                 # 应用/中间件侧 OS 抽象
│   │   │   ├── include/
│   │   │   └── port/
│   │   └── osif/                 # 驱动侧 OS 适配/胶水，主要使用的很多驱动是mcal，必须要有osif层级
│   │       ├── include/
│   │       └── port/
│   └── hal/                      # 硬件抽象容器，保持薄
│       └── mcal/                 # 厂商 MCAL/RTD，只读，保持 PascalCase
│
│
├── tests/                        # 测试，不参与产品目标构建
│   ├── unit/
│   │   ├── app/
│   │   ├── svc/
│   │   └── drv/
│   ├── integration/
│   └── hil/
│
├── docs/                         # 架构、命名规范、集成说明，需求等，所有的文档入口
│   ├── architecture.md
│   └── naming.md
│
├── tools/                      # CI、格式化、边界检查
│   ├── ci/
│   │   └── check_include_boundary.py
│   └── format/
│       └── .clang-format
│
├── CMakeLists.txt                # 根构建入口
├── README.md
├── .gitignore
└── build/                        # 构建输出，不入库
└── .agent/                       # ai 的readme，用于给ai的需求

```

## 2. 每层职责

| 目录 | 放什么 | 不放什么 |
| :--- | :--- | :--- |
| `src/app/` | 纯业务逻辑、状态机、产品功能 | MCAL 头文件、寄存器操作、RTOS 原生 API |
| `src/svc/` | 日志、诊断、状态管理、系统服务 | 具体器件协议、板级引脚定义 |
| `src/drv/` | 传感器、Flash、外置芯片协议、数据解析 | MCU 外设寄存器、板级引脚宏 |
| `src/bsp/` | 引脚复用、时钟、电源、板载 LED/按键、初始化顺序 | 复杂器件协议、通用 MCAL 重实现 |
| `src/os/osal/` | 任务、互斥量、队列、延迟等 OS 原语抽象 | MCAL 依赖、板级资源 |
| `src/os/osif/` | 驱动侧 OS 适配胶水、厂商 OsIf 集成/配置 | 应用层 OS 抽象、复杂业务 |
| `src/hal/mcal/` | 厂商 MCAL/RTD 源码、厂商 OsIf | 项目业务代码、手写胶水、重命名 |
| `tests/` | 单测、集成、HIL | 产品目标链接 |
| `docs/` | 架构与规范、需求等内容 | — |
| `tools/` | CI、格式化、边界检查 | — |
| `build/` | 构建输出 | 不入库，不上传git |
| `.agent/` | 不同的成员可以会使用不同的agent工具，使用.agent目录更好的平衡所有工具的需求，不要去额外建立.cluade,.pi,.copilot等专有agent的文件夹 | - |

## 3. CMake target 隔离

建议每层一个 target：

```text
app
svc
drv
bsp
osal
osif
hal
```

关键约束：

- `app` 只 link `svc`、`osal`。
- `app` **不 link `hal`，也不 link `osif`**。
- `bsp`、`osif` 可以 link `hal`。
- 每个 target 只 `PUBLIC` 暴露自己的 `include/`，实现依赖用 `PRIVATE`。
- `tests/` 不参与产品目标链接。

## 4. 落地检查清单

1. `product/src/hal/mcal/**` 格式化例外，只读，不重命名。
2. CI 检查 `app/` 不 include `hal/`、`mcal`、`osif_`。
3. `os/osal` 与 `os/osif` 前缀严格区分，不混用。
4. `bsp/` 保持薄，复杂器件协议放 `drv/`。
5. `app` target 不 link `hal` 和 `osif`。
6. `osif/` 不暴露给 `app/`，只给 `bsp/` 和 MCAL 胶水。

---

**一句话总结：**  
`product/` 作为工程根，`src/` 下按 `app / svc / drv / bsp / os / hal` 分层；项目代码统一 `snake_case` + 层级前缀，MCAL 保持 `PascalCase` 原样；`os/osal` 给应用侧，`os/osif` 给驱动侧，`hal/mcal` 只放厂商 MCAL；配置与生成物放 `product/config/`，边界靠前缀、include 规则和 CMake target 守住。

