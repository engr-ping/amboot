# S32K144 Bootloader + App 烧录调试 — 完整任务说明

> 此文记录旧工程的排查过程。当前 FCF 字节、APP0 地址和硬件复位验证以 [S32K144 内存方案](../doc/s32k144-memory.md#31-pbl-链接脚本bootpbls32k144_pblld) 为准，不使用下文的 `0x40B` 作为 FOPT 地址。

## 一、总体目标

将 `nonar/build/output.bin`（包含 bootloader + app 的合并二进制，51312字节）烧录到 **FRDM-S32K144** 板卡上，并让芯片从 bootloader 开始执行。

### 期望行为
1. 芯片上电/复位后，从 `0x00000000` 开始执行 bootloader
2. bootloader 检查 app 是否有效（magic + CRC32）
3. 如果 app 有效，bootloader 跳转到 app（`0x00008000`）
4. app 正常运行（有 LED 指示灯可观察）

### 约束条件
- bootloader 阶段只使用内部时钟（默认 SOSC 4MHz）
- app 阶段使用外部时钟（SPLL）
- bootloader 在 `../carboot/` 目录，app 在 `./nonar/` 目录
- 大部分代码已完善，不需要修改业务逻辑

---

## 二、工程结构

### 2.1 双工程架构

```
carboot/                          # Bootloader 工程
├── ports/S32K144/
│   ├── startup_S32K144.s         # 启动代码，Reset_Handler 在 0x0000
│   ├── linker_S32K144.ld         # Bootloader 链接脚本（flash 0x0000-0x8000）
│   ├── flash_config_S32K144.s    # Flash 配置字段（FSEC=0xFE, FOPT=0x0F）
│   ├── hal_flash.c               # FTFC flash 驱动
│   ├── hal_can.c                 # FlexCAN0 驱动
│   └── hal_timer.c               # LPTMR0 定时器驱动
├── core/
│   ├── boot_manager.c            # 启动管理：app 有效性检查、跳转
│   ├── boot_manager.h
│   ├── flash_engine.c            # 刷写引擎
│   ├── flash_engine.h
│   ├── crc.c / crc.h             # CRC32
│   └── ...
├── uds/                          # UDS 诊断服务
├── config/
│   ├── bootloader_config.h       # 关键配置（见下）
│   └── flash_layout.h
├── app/main.c                    # Bootloader 入口
└── build/uds_bootloader          # Bootloader ELF

nonar/                            # App 工程（主工程）
├── CMakeLists.txt                # 通过 bin2c 嵌入 bootloader_image
├── platform/
│   ├── S32K144_App.ld            # App 链接脚本（含 .bootloader 段）
│   ├── startup_S32K144.s         # App 启动代码（向量表在 0x8000）
│   └── ...
├── boot/
│   ├── bootloader_image.c        # 自动生成的 bootloader 二进制数组
│   └── bootloader_image.h
├── app/App_Main.c                # App 主入口
├── uds/                          # UDS 服务
├── com/ Com.c Com.h
├── canif/
├── vhal/
├── osal/
├── scripts/
│   ├── bin2c.py                  # 二进制转 C 数组
│   ├── flash_s32k144.py          # OpenOCD 烧录（已失败）
│   ├── flash_jlink.py            # J-Link 分段烧录（已失败）
│   └── flash_direct.py           # J-Link 直接烧录（已失败）
├── config/
└── build/
    ├── output.bin                # 合并后的二进制（bootloader + app）
    └── output.elf                # 合并后的 ELF
```

### 2.2 Flash 布局（关键）

```
0x00000000 - 0x000003FF: Bootloader 向量表 + 代码（在 flash_config 之前）
0x00000400 - 0x0000040F: S32K144 Flash 配置字段（FSEC, FOPT, FPROT 等）
0x00000410 - 0x00007FFF: Bootloader 剩余代码（~31KB）
0x00008000 - 0x0007FFFF: App（480KB）
  0x00008000: App 向量表
  ...
  0x0007FFFC: BL_APP_FLAG_ADDR（magic 0xDEADBEEF）
  0x0007FFF8: CRC32

Flash 配置字段（16字节）:
  0x400-0x407: Backdoor Key（全 0xFF）
  0x408-0x409: FPROT（全 0xFF，无保护）
  0x40A:       FSEC = 0xFE（SEC=10 未保护，KEYEN=11）
  0x40B:       FOPT = 0x0F（BOOTSRC=00 从 flash 启动）
  0x40C:       FEPROT = 0xFF
  0x40D:       FDPROT = 0xFF
```

### 2.3 关键配置参数（bootloader_config.h）

```c
#define BL_FLASH_BASE            0x00000000u
#define BL_FLASH_SIZE            0x00008000u   // 32KB bootloader
#define BL_APP_BASE              0x00008000u   // App 起始
#define BL_APP_MAX_SIZE          0x00078000u   // 480KB app
#define BL_APP_MAGIC             0xDEADBEEFu
#define BL_APP_FLAG_ADDR         (BL_APP_BASE + BL_APP_MAX_SIZE - 4u)  // 0x7FFFC
```

### 2.4 bin2c 嵌入流程

1. `carboot/build/uds_bootloader.bin` → `scripts/bin2c.py` → `nonar/boot/bootloader_image.c`
2. `bootloader_image.c` 中的数组带 `__attribute__((aligned(4), section(".bootloader"), used))`
3. `S32K144_App.ld` 链接脚本将 `.bootloader` 段放在 flash 起始（0x0）

---

## 三、硬件环境

- **板卡**: FRDM-S32K144（NXP 官方开发板）
- **芯片**: S32K144 Cortex-M4F，512KB flash，64KB RAM
- **探针**: SEGGER J-Link OpenSDA 2（SWD），S/N: 621000000
- **LED**: 板载 LED 指示灯（可观察是否正常运行）
- **调试接口**: SWD（非 JTAG）

---

## 四、已发现的烧录问题（核心难点）

### 4.1 J-Link connect 自动 mass erase

**这是所有问题的根源。**

J-Link 每次 `connect` 到 S32K144 时，会检测芯片的 FSEC 保护状态。如果检测到保护字节（FSEC ≠ 0xFE），J-Link 会：
1. 输出 "Protection bytes... readout protection is set... Device will be unsecured now"
2. 自动执行 mass erase（整个 flash 变成 0xFF）

**现象**：
- `loadfile` 后立刻用 `mem8` 读取 → 数据正确
- 但任何后续的 `connect`（包括另一个 JLinkExe 调用、GDB 连接等）→ flash 变成全 0xFF
- 用 `savebin` 读取也是全 0xFF（可能是 cache 问题，但结果一样）

**结论**：
- 烧录和验证必须在**同一个 J-Link 连接会话**中完成
- 烧录和调试也必须在**同一个连接会话**中完成
- 不能断开重连

### 4.2 J-Link loadfile 的行为

`loadfile` 命令会：
1. 执行 "implicit reset & halt"
2. 通过内部 flash driver 编程 flash
3. reset 后 PC = 0x1C0001CC（ROM bootloader，因为 FOPT 可能未生效）

### 4.3 直接 FTFC 寄存器写入的问题

通过 J-Link `w1` 命令直接写 FCCOB 寄存器来编程 flash：
- `unlock Kinetis` mass erase 后，**前 2KB（0x0-0x7FF）写入失败**
- 0x800 以上区域写入成功
- 原因未确定（可能与 flash 控制器状态有关）

### 4.4 FCCOB 数据映射（已确认）

S32K144 FTFC 的 PROGRAM PHRASE 命令写 8 字节时，FCCOB 寄存器的数据映射是：

```
flash[0] = FCCOB7, flash[1] = FCCOB6, flash[2] = FCCOB5, flash[3] = FCCOB4
flash[4] = FCCOBB, flash[5] = FCCOBA, flash[6] = FCCOB9, flash[7] = FCCOB8
```

即每个 4 字节组内顺序是反的。

### 4.5 PCC_FTFC 时钟

FTFC 控制器需要 PCC 时钟使能才能操作：
- PCC_FTFC 地址：`0x40065008`
- 写入 `0xC0000000` 使能时钟
- 必须在写 FCCOB 之前使能

### 4.6 Flash 配置字段写入

`loadfile` 烧录后，flash 配置字段读出来：
```
0x400: FF FF FF FF FF FF FF FF FF FF FE 0F FE FF 00 00
```
- FSEC = 0xFE ✓（unsecured）
- FOPT = 0x0F ✓（flash boot）
- 但 0x40E = 0xFE（预期 0x00），0x40F = 0xFF（预期 0x00）
- 这两个字节是 bin 文件末尾的填充字节，不影响功能

---

## 五、已验证的方法

### 5.1 J-Link Commander 烧录（唯一有效方法）

```bash
cat > /tmp/flash.jlink << 'EOF'
device S32K144
si SWD
speed 4000
connect
halt
unlock Kinetis
sleep 1000
loadfile /path/to/output.bin
sleep 500
mem8 0x00000000 16
mem8 0x00000400 16
mem8 0x00008000 16
q
EOF
JLinkExe -CommandFile /tmp/flash.jlink
```

**关键点**：
1. `unlock Kinetis` 必须在 `loadfile` 之前
2. 验证用 `mem8`（不用 `savebin`）
3. 烧录后**不要断开连接**

### 5.2 烧录后运行

已知问题：
- `loadfile` 后 PC = 0x1C0001CC（ROM bootloader）
- `r` (reset) 命令会让芯片进入 ROM bootloader
- 需要手动设置 PC 到 bootloader 入口（0x0000273D）

尝试过但失败的方法：
```
wreg MSP 0x20000000  ← 成功
wreg PC 0x0000273D   ← 失败，J-Link 的 wreg 语法是 "wreg <RegName>, <Data>"（需要逗号）
```

正确语法应该是：
```
wreg PC, 0x0000273D
```

---

## 六、待解决问题

### 6.1 烧录后如何正确运行（最紧急）

烧录成功后，需要让 PC 从 bootloader 入口（0x0000273D）开始执行，而不是进入 ROM bootloader（0x1C0001CC）。

尝试方向：
1. 用正确的 `wreg PC, 0x0000273D` 语法设置 PC
2. 用 `g` 命令运行
3. 检查 PC 是否进入 bootloader 代码区域

### 6.2 FOPT=0x0F 是否真正生效

`loadfile` 后读出 FOPT=0x0F，但芯片 reset 后 PC 仍然是 0x1C0001CC（ROM bootloader）。可能原因：
1. FOPT 写入不完整（相邻字节影响）
2. 需要重新上电才能生效
3. J-Link 的 implicit reset 没有使用 FOPT 配置

### 6.3 Bootloader 跳转到 App

App 目前没有写入 magic（0xDEADBEEF）和 CRC32 到 `BL_APP_FLAG_ADDR`（0x7FFFC），所以 bootloader 会认为 app 无效，停留在 bootloader 的 UDS 轮询循环中。

需要：
1. 在 app 编译时自动写入 magic 和 CRC32 到正确位置
2. 或者先用调试器手动写入

### 6.4 LED 指示

App 需要初始化 LED GPIO（PTD15 或 PTD16，取决于板卡）来指示运行状态。

---

## 七、J-Link 工具信息

- J-Link Commander: `/usr/bin/JLinkExe`（V9.44）
- J-Link GDB Server: `JLinkGDBServerCLExe`（V9.44）
- 固件: J-Link OpenSDA 2（2017年固件）
- GDB: `/usr/bin/gdb-multiarch`（无 arm-none-eabi-gdb）

---

## 八、sudo 密码

`clipping`（用于需要 root 权限的操作）

---

## 九、总结

核心问题链：
1. **烧录** → `unlock Kinetis` + `loadfile` 可以在一个会话中完成 ✓
2. **验证** → 用 `mem8` 而不是 `savebin` ✓
3. **运行** → 烧录后设置 PC 并运行，但 `wreg` 语法需要修正
4. **启动** → FOPT=0x0F 需要让芯片从 flash 启动而不是 ROM bootloader
5. **跳转** → bootloader 检查 app magic + CRC32，需要 app 端写入这些值
6. **LED** → app 需要 GPIO 初始化来点亮 LED

最快的解决路径：
1. 用 `unlock Kinetis` + `loadfile` 烧录
2. 用 `wreg PC, 0x0000273D` 设置 PC
3. 用 `g` 运行
4. 观察 PC 是否进入 bootloader 代码
