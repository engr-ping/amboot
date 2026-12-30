# S32K144 烧录调试总结

> 历史记录（旧工程）。下文的 FCF 偏移和启动方式不适用于当前镜像。当前 `0x40C` 是 FSEC (`0xFE`)，`0x40D` 是 FOPT (`0x7F`)；复位验证见 [S32K144 内存方案](../doc/s32k144-memory.md#34-s32k144-中断向量与-vtor-行为)。

## 目标
将 `nonar/build/output.bin` (51312字节，包含bootloader+app) 烧录到S32K144芯片，并让bootloader跳转到app正常运行。

## 硬件环境
- 板卡: FRDM-S32K144 (Cortex-M4F)
- 探针: SEGGER J-Link OpenSDA 2 (SWD)
- S/N: 621000000
- Flash: 512KB @ 0x00000000, 4KB sector
- RAM: 64KB @ 0x1FFF0000

## 二进制文件结构
```
output.bin (51312字节 = 0xC870):
  0x00000000 - 0x000003FF: Bootloader 向量表 (1KB)
  0x00000400 - 0x0000040F: Flash配置字段 (FSEC=0xFE, FOPT=0x0F)
  0x00000410 - 0x00007FFF: Bootloader 代码 (~31KB)
  0x00008000 - 0x0000C86F: App 代码 (~19KB)
```

## 已验证的工作方法

### J-Link Commander 烧录（唯一有效方法）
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

**关键：`unlock Kinetis` 必须在 `loadfile` 之前执行！**

## 核心问题：J-Link connect 自动 mass erase

**每次 J-Link `connect` 都会检测芯片保护状态并自动 mass erase！**

现象：
- `loadfile` 后 `mem8` 读出数据正确
- 但任何新的 `connect` 后 flash 变成全 0xFF
- 用 `savebin` 读取也是全 0xFF

这意味着：
1. 烧录和验证必须在**同一个连接会话**中完成
2. 烧录和调试也必须在**同一个连接会话**中完成
3. 不能断开重连

## 失败的方法

### 1. J-Link loadfile（无unlock）
- `loadfile` 报告成功但 flash 实际为 0xFF
- 原因：芯片有保护字节，J-Link 检测到后自动擦除

### 2. 直接 FTFC 寄存器写入
- 通过 `w1` 命令写 FCCOB 寄存器
- `unlock Kinetis` 后，**前2KB (0x0-0x7FF) 写入失败**
- 0x800+ 区域写入成功
- 原因：**未知，可能与 flash 控制器在 mass erase 后的状态有关**

### 3. OpenOCD
- kinetis flash driver probe 失败（不支持 S32K144 SDID）
- 直接 FTFC 寄存器操作太慢

### 4. 大脚本文件
- 超过 ~3000 行的 J-Link 脚本执行会超时/失败
- 需要分成多个小脚本，但每个脚本都重新 connect → mass erase

## FCCOB 寄存器地址（S32K144 RM Table 15-3）
```
FSTAT  = 0x40020000
FCCOB0 = 0x40020007  (CMD)
FCCOB1 = 0x40020006  (ADDR[23:16])
FCCOB2 = 0x40020005  (ADDR[15:8])
FCCOB3 = 0x40020004  (ADDR[7:0])
FCCOB4 = 0x4002000B  (DATA[3])  ← 注意：数据顺序是反的
FCCOB5 = 0x4002000A  (DATA[2])
FCCOB6 = 0x40020009  (DATA[1])
FCCOB7 = 0x40020008  (DATA[0])
FCCOB8 = 0x4002000F  (DATA[7])
FCCOB9 = 0x4002000E  (DATA[6])
FCCOBA = 0x4002000D  (DATA[5])
FCCOBB = 0x4002000C  (DATA[4])
```

数据映射（每4字节组内反序）：
```
flash[0] = FCCOB7, flash[1] = FCCOB6, flash[2] = FCCOB5, flash[3] = FCCOB4
flash[4] = FCCOBB, flash[5] = FCCOBA, flash[6] = FCCOB9, flash[7] = FCCOB8
```

## Flash 配置字段
```
偏移   寄存器   值      说明
0x40A  FSEC     0xFE    SEC=10 (unsecured), KEYEN=11
0x40B  FOPT     0x0F    BOOTSRC=00 (boot from flash), NMI disabled
0x40C  FEPROT   0xFF    No EEPROM protection
0x40D  FDPROT   0xFF    No data flash protection
```

**注意：实际烧录后 FOPT 读出来可能是 0xFE 而不是 0x0F。原因未确定。**

## 链接脚本要点
- `S32K144_App.ld`: flash 从 0x0 开始，512KB
- `.bootloader` 段在 0x0
- `.flash_config` 段在 0x400
- `.isr_vector` (app) 在 0x8000
- `bootloader_image.c` 中的数组需要 `__attribute__((aligned(4), section(".bootloader"), used))`

## 待解决问题
1. **烧录后如何让芯片运行？** — loadfile 后 `r` (reset) 会让 PC 进入 ROM bootloader (0x1C00xxxx)
2. **FOPT=0x0F 是否正确写入？** — 读出来是 0xFE
3. **bootloader 跳转到 app 的逻辑是否正确？**
4. **app 的 LED GPIO 是否初始化？**

## 关键线索
- `loadfile` 时 J-Link 会做 "implicit reset & halt"
- reset 后 PC = 0x1C0001CC (ROM bootloader)
- 需要让 PC 从 0x00000000 (bootloader Reset_Handler) 开始执行
- 但 `r` (reset) 命令会让芯片进入 ROM bootloader 模式

## 可能的解决方案
1. 用 J-Link 的 `wreg pc` 直接设置 PC 到 bootloader 入口
2. 在 `loadfile` 后立即用 `g` (go) 而不是 `r` (reset)
3. 用 GDB server 而不是 J-Lank Commander（但 GDB server 也会 connect）
4. 修改 bootloader 代码，在 ROM bootloader 模式下也能运行
