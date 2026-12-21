# aboot PBL - RTD 配置工程（S32 Config Tools）

本目录是 PBL 的 RTD 版 S32DS 工程外壳，配置文件为 `aboot_pbl_rtd.mex`。
驱动代码由 S32 Config Tools 在 S32DS 中通过 **Update Code** 生成，不是手写的。

- 芯片：S32K144（LQFP100），RTD / SDK：PlatformSDK_S32K1_S32M24 3.0.0
- `.mex` 来源：以 RTD 的 `CAN_Example_S32K144.mex` 为基础，合并了 `Fls_Example.mex` 中的 `Fls` 与 `Mcl` 实例。

## 1. 导入工程

1. S32DS：`File → Import → General → Existing Projects into Workspace`
2. `Select root directory` 选择 `aboot/s32ds/aboot_pbl_rtd`，完成导入。

## 2. 打开并检查配置

双击 `aboot_pbl_rtd.mex`，打开 S32 Config Tools。当前实例：

| 实例 | 用途 |
|---|---|
| `Mcu` | 时钟 / 模式 |
| `Platform` | 启动与中断向量 |
| `Can_43_FLEXCAN` | PBL 诊断通道（UDS over ISO-TP） |
| `CanIf` / `EcuC` / `EcuM` | CAN 接口与 ECU 管理 |
| `Fls` / `Mcl` | Flash 驱动（SBL 刷写时使用） |

请按下面的参数核对（与 aboot 现有寄存器版本保持一致）：

**Clocks**
- FlexCAN0 时钟源：SIRC，8 MHz（当前 aboot 的 `hal_clock_s32k144.c` 同样使用 SIRC）
- 内核与总线时钟：8 MHz，不分频

**Can_43_FLEXCAN（控制器 0）**
- 波特率：500 kbps，经典 CAN，8 MHz 时钟，16 tq（PROPSEG 5、PSEG1 5、PSEG2 5、RJW 4）
- 收发 ID：请求 `0x682`，响应 `0x602`（与 `aboot/include/aboot/aboot_config.h` 的 `ABOOT_CAN_REQUEST_ID` / `ABOOT_CAN_RESPONSE_ID` 一致，经典标准帧）
- 发送 / 接收邮箱：TX 邮箱 MB2；RX 标准邮箱 MB0、扩展邮箱 MB1（与现有 PAL 一致）

**Pins（当前未启用，需要打开）**
- `PTE4`：FlexCAN0 RX，ALT5
- `PTE5`：FlexCAN0 TX，ALT5
- `PTD0`：LED，GPIO 输出（高电平点亮）

## 3. 生成代码

在 S32 Config Tools 中点击 **Update Code**（或 `Project → Update Code`）。生成的文件会出现在工程的 `board/`（或 `generate/`）目录下。

完成后请告诉我，我再把 aboot 的 PAL 改为调用生成的 RTD 驱动（Mcu / Port / Can_43_FLEXCAN / Fls）。

## 4. 注意

- 此时工程还没有 aboot 源文件，编译还不能通过，这是正常的。PAL 的 RTD 版本要等生成结果出来后再编写。
- 生成的 `Mcu` 初始化只应在刷写模式入口调用（约束 C3）。正常启动路径仍然不初始化外设，这一点与 `aboot/README.md` 中的约束 C2 有冲突，需要在编写 PAL 前确认。
