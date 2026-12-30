# uds27_security — UDS 0x27 SecurityAccess 上位机 DLL

用于诊断上位机（CANoe / CANalyzer / CANape / 自研上位机等）解析 UDS `0x27` 服务的 Seed/Key，并导出汽车行业标准的 Seed & Key DLL 接口。

当前 PBL 使用 `27 07` → `67 07 <16 字节>` → `27 08 <16 字节>` → `67 08`。重新编译 DLL，使用 `GenerateKeyEx` 或 `GenerateKeyExOpt`，输入为去掉 `67 07` 的种子，输出缓冲至少 16 字节。与 PBL 共享 [uds27_programming.h](uds27_programming.h)，按字节循环异或 `A5 A5 5A 5A`，**仅供联调，禁止量产**。

以下 4 字节帧工具仅供旧协议使用，不适用于当前 PBL：

| 项目 | 内容 |
|---|---|
| 请求 Seed | `27 01` |
| Seed 正响应 | `67 01 <4 字节 Seed，大端>` |
| Key 算法 | `key = seed ^ 0xA5A55A5A` |
| 发送 Key | `27 02 <4 字节 Key，大端>` |
| Key 正响应 | `67 02` |
| 负响应 | `7F 27 <NRC>` |

旧协议示例：种子 `0x12345678` 对应 Key `0xB7910C22`。

## 文件

- `uds27_security.h`：C/C++ 公共接口与导出声明
- `uds27_security.c`：实现（算法、帧解析/构造、标准接口）
- `tests/test_uds27_security.c`：主机测试
- `uds27_security.dll`：已编译的 **32 位** Windows DLL（i686 MinGW-w64 UCRT，cdecl）
- `libuds27_security.dll.a`：32 位 MinGW 导入库
- `x64/`：此前的 64 位 DLL 与导入库（备份，仅 64 位上位机使用）

## 行业标准接口

已导出 Vector AN-IDG-1-017 定义的 Seed & Key DLL 标准接口，可直接配置到 CANoe / CANalyzer / CANape / vFlash / Indigo 等工具中作为 Security DLL：

```cpp
// C++ 声明（见 uds27_security.h）
VKeyGenResultEx GenerateKeyEx(
    const unsigned char* ipSeedArray,
    unsigned int iSeedArraySize,
    const unsigned int iSecurityLevel,
    const char* ipVariant,
    unsigned char* iopKeyArray,
    unsigned int iMaxKeyArraySize,
    unsigned int& oActualKeyArraySize);

VKeyGenResultExOpt GenerateKeyExOpt(
    const unsigned char* ipSeedArray,
    unsigned int iSeedArraySize,
    const unsigned int iSecurityLevel,
    const char* ipVariant,
    const char* ipOptions,
    unsigned char* iopKeyArray,
    unsigned int iMaxKeyArraySize,
    unsigned int& oActualKeyArraySize);
```

- 返回码：`0 = KGRE_Ok`，`1 = BufferToSmall`，`2 = SecurityLevelInvalid`，`3 = VariantInvalid`，`4 = UnspecifiedError`（`GenerateKeyExOpt` 对应 `KGREO_*`，数值相同）。
- `iSecurityLevel`：支持安全等级 1~4，可传逻辑等级 `1~4`，也可传 UDS `0x27` 子功能值 `0x01~0x08`（Vector 工具通常传 RequestSeed 的奇数值）。超出 `0/9~255` 返回 `SecurityLevelInvalid`。
  - Level 1：`27 01` / `27 02`
  - Level 2：`27 03` / `27 04`
  - Level 3：`27 05` / `27 06`
  - Level 4：`27 07` / `27 08`
- `ipSeedArray`：传入 ECU 返回的 4 字节原始 Seed（与总线上顺序一致，即大端）；输出 4 字节 Key（大端），`oActualKeyArraySize = 4`。4 个安全等级当前使用与 boot 相同的算法 `key = seed ^ 0xA5A55A5A`。
- `ipVariant`、`ipOptions` 保留参数，当前算法忽略，可为空。
- C 语言中 `oActualKeyArraySize` 为 `unsigned int*`（与 C++ 引用 ABI 等价）。

## 扩展 C 接口

除标准接口外，DLL 还提供解析/构造 UDS 报文与十六进制文本的便捷函数（输入均为 UDS 载荷，不含 ISO-TP PCI 字节）：

```c
uint32_t uds27_calculate_key(uint32_t seed);

int32_t uds27_build_seed_request(uint8_t *request, uint32_t cap, uint32_t *len_out);
int32_t uds27_parse_seed_response(const uint8_t *resp, uint32_t len, uint32_t *seed_out);

int32_t uds27_build_key_request(uint32_t key, uint8_t *request, uint32_t cap, uint32_t *len_out);
int32_t uds27_build_key_request_from_seed(uint32_t seed, uint8_t *request, uint32_t cap, uint32_t *len_out);
int32_t uds27_parse_key_response(const uint8_t *resp, uint32_t len);
int32_t uds27_parse_negative_response(const uint8_t *resp, uint32_t len, uint8_t *nrc_out);
int32_t uds27_verify_key(uint32_t seed, uint32_t key);

/* 安全等级 1~4 报文构造/解析（子功能按 0x01/0x03/0x05/0x07 与 0x02/0x04/0x06/0x08 映射） */
int32_t uds27_build_seed_request_for_level(uint32_t level, uint8_t *req, uint32_t cap, uint32_t *len_out);
int32_t uds27_parse_seed_response_for_level(uint32_t level, const uint8_t *resp, uint32_t len, uint32_t *seed_out);
int32_t uds27_build_key_request_for_level(uint32_t level, uint32_t key, uint8_t *req, uint32_t cap, uint32_t *len_out);
int32_t uds27_build_key_request_from_seed_for_level(uint32_t level, uint32_t seed, uint8_t *req, uint32_t cap, uint32_t *len_out);
int32_t uds27_parse_key_response_for_level(uint32_t level, const uint8_t *resp, uint32_t len);

/* 十六进制文本（支持空格/逗号/0x 前缀，也支持连续十六进制） */
int32_t uds27_parse_seed_response_hex(const char *resp_hex, uint32_t *seed_out);
int32_t uds27_format_key_request_hex(uint32_t key, char *req_hex, uint32_t cap);
int32_t uds27_build_key_request_hex_from_seed_hex(
    const char *seed_resp_hex, char *key_req_hex, uint32_t cap,
    uint32_t *seed_out, uint32_t *key_out);
int32_t uds27_parse_key_response_hex(const char *resp_hex);

/* 带安全等级的十六进制文本接口 */
int32_t uds27_parse_seed_response_hex_for_level(uint32_t level, const char *resp_hex, uint32_t *seed_out);
int32_t uds27_format_key_request_hex_for_level(uint32_t level, uint32_t key, char *req_hex, uint32_t cap);
int32_t uds27_build_key_request_hex_from_seed_hex_for_level(
    uint32_t level, const char *seed_resp_hex, char *key_req_hex, uint32_t cap,
    uint32_t *seed_out, uint32_t *key_out);
int32_t uds27_parse_key_response_hex_for_level(uint32_t level, const char *resp_hex);
```

返回码：`0 = UDS27_OK`，`-1` 参数错误，`-2` 缓冲区不足，`-3` 响应格式错误，`-4` 负响应，`-5` 十六进制格式错误，`-6` Key 错误，`-7` 安全等级非法（不在 1~4）。

### 示例

```c
uint8_t resp[] = { 0x67, 0x01, 0x12, 0x34, 0x56, 0x78 };
uint8_t req[6];
uint32_t seed, len;

uds27_parse_seed_response(resp, sizeof(resp), &seed);
uds27_build_key_request_from_seed(seed, req, sizeof(req), &len);
/* req = 27 02 B7 91 0C 22 */
```

十六进制文本一行完成：

```c
char req_hex[UDS27_KEY_REQUEST_HEX_SIZE];
uint32_t seed, key;
uds27_build_key_request_hex_from_seed_hex("67 01 12 34 56 78",
                                          req_hex, sizeof(req_hex),
                                          &seed, &key);
/* req_hex = "27 02 B7 91 0C 22", seed = 0x12345678, key = 0xB7910C22 */
```

Python ctypes 调用标准接口：

```python
import ctypes

dll = ctypes.WinDLL(r"uds27_security.dll")
dll.GenerateKeyEx.argtypes = [
    ctypes.POINTER(ctypes.c_ubyte), ctypes.c_uint, ctypes.c_uint,
    ctypes.c_char_p, ctypes.POINTER(ctypes.c_ubyte), ctypes.c_uint,
    ctypes.POINTER(ctypes.c_uint),
]
dll.GenerateKeyEx.restype = ctypes.c_int

seed = (ctypes.c_ubyte * 4)(0x12, 0x34, 0x56, 0x78)
key = (ctypes.c_ubyte * 4)()
key_len = ctypes.c_uint(0)
rc = dll.GenerateKeyEx(seed, 4, 1, b"", key, 4, ctypes.byref(key_len))
# rc == 0, key_len.value == 4, bytes(key) == b"\xB7\x91\x0C\x22"
```

## 构建与测试

```bash
cd boot
cmake -S security -B security/build
cmake --build security/build
ctest --test-dir security/build --output-on-failure
```

直接使用 MinGW-w64 编译（**32 位**，需要 i686 工具链，例如 winlibs 的 `i686-w64-mingw32-gcc`）：

```bash
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -DUDS27_SECURITY_EXPORTS     -Isecurity security/uds27_security.c     -o security/uds27_security.dll     -Wl,--out-implib,security/libuds27_security.dll.a
```

32 位测试程序（与 DLL 放在同一目录运行）：

```bash
i686-w64-mingw32-gcc -O2 -Wall -Wextra -Werror -Isecurity     security/tests/test_uds27_security.c -o test_uds27_security32.exe     security/libuds27_security.dll.a
```

64 位版本可用 `x86_64-w64-mingw32-gcc` 按同样命令编译（输出到 `x64/`）。

> 位数必须与上位机一致：32 位 DLL 只能被 32 位进程加载。使用 Python ctypes 时需要 32 位 Python 解释器（`struct.calcsize("P") == 4`），否则 `WinDLL` 加载失败。


> 注意：该算法为与 boot 占位实现一致的 XOR 算法，仅用于项目联调；量产前应与 boot 同步替换为项目正式 Seed/Key 算法。当前 boot 的 `0x27` 服务仅实现 Level 1（`0x01`/`0x02`）；若 boot 后续增加 Level 2~4，DLL 接口已按相同算法预留支持。
