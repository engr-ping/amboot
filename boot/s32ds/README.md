# aboot S32DS 工程

本目录提供 aboot PBL 与 SBL 两个镜像的 S32DS（Eclipse managed build）工程（App 工程位于 `amboot/app`），工程源码均以**链接方式**引用 `aboot/` 下的源文件，不复制代码。

| 工程 | 镜像 | 链接脚本 | 额外宏 |
|---|---|---|---|
| `aboot_pbl/` | PBL（常驻 Flash，32 KB） | `../pbl/s32k144_pbl.ld` | — |
| `aboot_sbl/` | SBL（RAM 镜像，16 KB） | `../sbl/s32k144_sbl.ld` | `ABOOT_TARGET_SBL` |

## 1. 环境

| 项目 | 版本 / 路径 |
|---|---|
| 芯片 | S32K144（宏 `ABOOT_PLATFORM_S32K144`，Cortex-M4F，`-mcpu=cortex-m4`） |
| S32 Design Studio | 3.6.6，安装于 `C:\Applications\App111-NXP\S32DS.3.6.6` |
| 工具链 | NXP GCC 11.4（`S32DS\build_tools\gcc_v11.4\gcc-11.4-arm32-eabi`，arm-none-eabi-gcc 11.4.0） |
| RTD / SDK | S32K1_S32M24 Real-Time Drivers 3.0.0（`S32DS\software\PlatformSDK_S32K1_S32M24`） |

每个工程的 `.settings/com.freescale.s32ds.cross.sdk.support.prefs` 已挂载 `PlatformSDK_S32K1_S32M24_S32K144_M4F_3.0.0_PATH`（S32DS 的 SDK 路径变量）。

> **关于 RTD 3.0.0 的使用范围**：aboot 的 S32K144 PAL（`pal/s32k144/`）为寄存器级实现。RTD 默认的启动代码与 `SystemInit`/`Mcu_Init` 会在正常启动路径上配置 WDOG、时钟等外设，违反 aboot 约束 C2（正常路径零外设初始化）。因此本工程**挂载 RTD 3.0.0 SDK 记录，但不编译 RTD 源码**。如需改用 RTD 驱动替换 PAL，需另行评估并修订 C2。

## 2. 导入

1. S32DS 中：`File → Import → General → Existing Projects into Workspace`
2. `Select root directory` 选择 `aboot/s32ds`，勾选需要的工程（`aboot_pbl`、`aboot_sbl`），点击 `Finish`。

## 3. 配置

- `C/C++ Build → Settings → MCU GCC Compiler`：`Defined symbols`、`Include paths`、`Other flags`（默认 `-std=c99 -ffreestanding -fno-builtin -Wall -Wextra -Werror`，与 `aboot/CMakeLists.txt` 的 ARM 目标一致）。
- `C/C++ Build → Settings → MCU GCC Linker → Script files`：链接脚本路径（相对工程目录，已配置）。
- 构建配置仅有 `Debug_FLASH`。

## 4. 编译

在 S32DS 中选中工程，`Project → Build Project`（或 `Ctrl+B`）。产物位于工程下 `Debug_FLASH/`：

- `<工程名>.elf`、`<工程名>.map`，并输出 `arm-none-eabi-size` 信息。
- S32DS 默认不输出 `.bin`。烧写用二进制镜像时执行：

  ```bash
  arm-none-eabi-objcopy -O binary Debug_FLASH/aboot_pbl.elf Debug_FLASH/aboot_pbl.bin
  ```

命令行（无界面）构建示例，`s32dsc.exe` 位于 `S32DS.3.6.6\eclipse`，导入路径必须写成 `file:/` URI：

```text
s32dsc.exe -nosplash -data <工作区> -application org.eclipse.cdt.managedbuilder.core.headlessbuild ^
    -import "file:/<仓库>/aboot/s32ds/aboot_pbl" -cleanBuild "aboot_pbl/Debug_FLASH"
```

## 5. 验证记录（S32DS 3.6.6 headless 构建）

| 工程 | 结果 | `text` | `data` | `bss` | 约束检查 |
|---|---|---|---|---|---|
| `aboot_pbl` | 0 errors, 0 warnings | 8140 | 4 | 4284 | Flash ≤ 32 KB ✔ |
| `aboot_sbl` | 0 errors, 0 warnings | 7840 | 4 | 4256 | text+data+bss ≈ 12.1 KB ≤ 16 KB ✔ |

体积与 `aboot/CMakeLists.txt` 的 `arm-pbl` / `arm-sbl` 目标完全一致。

**未验证项**：尚未上板验证 Flash 擦写时序、CAN 收发与链接脚本在真实硬件上的布局（与 `aboot/README.md` 第 4.2 节说明一致）。

## 6. 已知说明

- `Debug_FLASH/`、`Release_FLASH/` 为构建输出，已加入仓库根目录 `.gitignore`。
- 导入时 IDE 会在工程的 `.settings/` 下生成 `language.settings.xml`，属于正常产物。
- S32DS 安装自带的 manifest 在导入时会打印 `Duplicate identifier` 之类的警告，与本工程无关，可忽略。
