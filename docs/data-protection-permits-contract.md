# `IHO-S100-DATA-PROTECTION-PERMITS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-DATA-PROTECTION-PERMITS`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 15 — *Data Protection Scheme*** **§15-6（Data Encryption）与 §15-7（Data Encryption and Licensing）**（单块 AES-128、PKCS#7 填充、§15-6.2.4 改进 CBC 加解密与 §15-6.2.5 官方测试向量；§15-7.3 46 字符 User Permit `HW_ID`/`M_KEY`/`CRC32`/`M_ID` 与 Table 15-4 官方向量；§15-7.4 多数据服务商 `PERMIT.XML` Header/Products/Permit、`EK`→`DK` 解密、多机桥台 `userpermit` 目标校验、到期强制拦截与 `.SIGN` 状态审计）
- **基线提交**：`origin/main` = `f6a3fa8f87078ec8bccd5a0b90313542711e8d3f`（`IHO-S100-CRS` 正式 Closed，CI #213 `51560500736` 双绿：Ubuntu 129/129、Windows 124/124）
- **输入 BRIEF**：`/workspace/research/iho-s100-data-protection-permits/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 与红线目录 `security/` 的绝对隔离
- 既有 `include/s100/security/` 仅覆盖 Part 15 §15-8 数字签名验签，且 **`security/` 目录为绝对红线，严禁做任何修改**；
- 本刀作为完全独立的正交模块落地，自带纯 C++17 标准 AES-128、PKCS#7 与 IEEE 802.3 CRC32 实现，**零 Qt、零 OpenSSL/外部库、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/data_protection_permits.hpp`
  - `src/core/data_protection_permits.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_data_protection_permits.cpp` → CTest **`s100_data_protection_permits`**（原生）
  - `tests/test_viewer_data_protection_permits.cpp` → CTest **`viewer_data_protection_permits`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_data_protection_permits$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、**`security/`**、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `crs.*`、`data_quality.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 129 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/data_protection_permits.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
using Aes128Block = std::array<std::uint8_t, 16>;

enum class PermitIssueSeverity : std::uint8_t {
  Invalid = 1,
  Blocked = 2,
  Warning = 3
};

enum class PermitVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Blocked = 3,
  Invalid = 4
};

enum class PermitEntryStatus : std::uint8_t {
  Valid = 1,
  ExpiringSoon = 2,
  Expired = 3,
  Blocked = 4,
  Invalid = 5
};

struct PermitEntryInput {
  std::string product_id;         // e.g. "S-101"
  std::string filename;           // No path separators allowed
  int edition_number{0};          // Optional (> 0 if has_edition_number)
  bool has_edition_number{false};
  std::string issue_date;         // Optional xs:date (YYYY-MM-DD[Z])
  std::string expiry_date;        // Required xs:date (YYYY-MM-DD[Z])
  std::string encrypted_key_hex;  // Required 32 uppercase hex (EK)
};

struct PermitFileInput {
  std::string file_id;
  std::string issue_date;         // Required xs:date
  std::string dataserver_name;    // Required
  std::string dataserver_id;      // Required
  std::string version;            // Required X.Y.Z
  std::string target_user_permit; // Required 46-char User Permit
  bool sign_file_present{true};
  bool sign_verified{true};
  std::vector<PermitEntryInput> entries;
};

struct CipherSelfCheckInput {
  std::string label;
  std::string key_hex;            // 32 hex
  std::string ciphertext_hex;     // >= 32 bytes (multiple of 16 bytes)
  std::string expected_plaintext_hex;
};

struct DataProtectionPermitsSpec {
  std::string hw_id_hex;          // 32 uppercase hex (128-bit HW_ID)
  std::string m_key_hex;          // 32 uppercase hex (128-bit M_KEY)
  std::string m_id;               // 6 ASCII alphanumeric
  std::string evaluation_date;    // Required xs:date (YYYY-MM-DD)
  int expiring_soon_days{30};     // Frozen default = 30 days (>= 0)
  std::vector<PermitFileInput> permit_files;
  std::vector<CipherSelfCheckInput> cipher_checks;
};

struct PermitAuditIssue {
  std::string scope_id;
  std::string code; // InvalidUserPermitFormat, InvalidUserPermitCrc, UserPermitMismatch,
                    // InvalidPermitHeader, InvalidPermitFilename, InvalidEncryptedKey,
                    // PermitExpired, ExpiringSoon, DuplicatePermitConflict,
                    // UnauthenticatedPermitFile, InvalidPkcs7Padding, CipherSelfCheckFailed
  PermitIssueSeverity severity{PermitIssueSeverity::Invalid};
  std::string detail;
};

struct EvaluatedPermitEntry {
  std::string file_id;
  std::string dataserver_id;
  std::string product_id;
  std::string filename;
  int edition_number{0};
  bool has_edition_number{false};
  std::string expiry_date;
  int days_until_expiry{0};
  std::string decrypted_dk_hex;   // 32 uppercase hex when decrypted
  PermitEntryStatus status{PermitEntryStatus::Valid};
  std::string detail;
};

struct DataProtectionPermitsReport {
  PermitVerdict verdict{PermitVerdict::Valid};
  std::string m_id;
  std::string generated_user_permit;
  bool user_permit_valid{false};
  bool cipher_checks_passed{true};
  std::size_t total_files{0};
  std::size_t total_entries{0};
  std::size_t valid_count{0};
  std::size_t expiring_soon_count{0};
  std::size_t expired_count{0};
  std::size_t blocked_count{0};
  std::size_t invalid_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t blocked_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<PermitAuditIssue> issues;
  std::vector<EvaluatedPermitEntry> entries;
};

// Pure C++17 S-100 Part 15 §15-6 crypto & §15-7.3 User Permit primitives:
Aes128Block aes128_encrypt_block(const Aes128Block& key, const Aes128Block& plaintext);
Aes128Block aes128_decrypt_block(const Aes128Block& key, const Aes128Block& ciphertext);

bool pkcs7_pad_16(const std::vector<std::uint8_t>& plaintext, std::vector<std::uint8_t>* out);
bool pkcs7_unpad_16(const std::vector<std::uint8_t>& padded, std::vector<std::uint8_t>* out);

// §15-6.2.4 Modified CBC: encrypt prepends random_prefix_block, decrypt discards first 16 bytes using any IV (e.g. 00..00)
bool s100_modified_cbc_encrypt(const Aes128Block& key,
                               const Aes128Block& iv,
                               const Aes128Block& random_prefix_block,
                               const std::vector<std::uint8_t>& plaintext,
                               std::vector<std::uint8_t>* out_ciphertext);
bool s100_modified_cbc_decrypt(const Aes128Block& key,
                               const std::vector<std::uint8_t>& ciphertext,
                               std::vector<std::uint8_t>* out_plaintext,
                               std::string* error = nullptr);

std::uint32_t ieee_crc32(std::string_view ascii_bytes);

bool generate_user_permit(const Aes128Block& m_key,
                          const Aes128Block& hw_id,
                          std::string_view m_id,
                          std::string* out_user_permit,
                          std::string* error = nullptr);
bool validate_and_decode_user_permit(std::string_view user_permit,
                                     const Aes128Block& m_key,
                                     Aes128Block* out_hw_id,
                                     std::string* out_m_id = nullptr,
                                     std::string* error = nullptr);

DataProtectionPermitsReport evaluate_data_protection_permits(const DataProtectionPermitsSpec& spec);

bool parse_data_protection_permits_ini(std::string_view text,
                                       DataProtectionPermitsSpec* out,
                                       std::string* error = nullptr);
bool load_data_protection_permits_spec(const std::filesystem::path& path,
                                       DataProtectionPermitsSpec* out,
                                       std::string* error = nullptr);

std::string format_data_protection_permits_text(const DataProtectionPermitsReport& report);
```

---

## 3. 核心业务规则与官方测试向量（MUST）

### 3.1 AES-128、PKCS#7 与 §15-6.2.4 改进 CBC
- 单块 AES-128 必须通过 FIPS 测试向量：`K = 000102030405060708090a0b0c0d0e0f`、`P = 00112233445566778899aabbccddeeff` → `C = 69c4e0d86a7b0430d8cdb78070b4c55a`。
- PKCS#7：明文已是 16 倍数时强制追加 16 个 `0x10`；去填充严格检查末字节 `pad ∈ [1, 16]` 且最后 `pad` 字节全等于 `pad`，否则判 `InvalidPkcs7Padding`。
- 改进 CBC 解密：密文长度 `< 32` 或非 16 倍数拒绝；使用全零 IV 执行标准 AES-128-CBC 解密、严格去 PKCS#7 填充后丢弃首 16 字节块；必须通过 §15-6.2.5 向量：`K = 123456789abcdef0123456789abcdef0`、`C = ba45ee0602a629357ae3902c224dd9d5dd3b073b847f4d432871194397d9a603` → `P = fedcba9876543210`。

### 3.2 User Permit 46 字符编解码（§15-7.3 & Table 15-4）
- 长度严格 `46`：`32` 位大写 hex `AES128(M_KEY, HW_ID)` + `8` 位大写 hex `IEEE_CRC32(32-char ASCII uppercase hex)` + `6` 位 ASCII 字母数字 `M_ID`。
- 必须通过 Table 15-4 官方测试向量：`M_ID=859868`、`M_KEY=4D5A79677065774A7343705272664F72`、`HW_ID=40384B45B54596201114FE9904220101` → `AD1DAD797C966EC9F6A55B66ED98281599B3C7B1859868`。

### 3.3 `PERMIT.XML` 模型、到期阻断、多服务商合并与 `.SIGN` 审计（§15-7.4）
- Header 校验：`issue_date` 为合法 `xs:date`、`dataserver_name`/`dataserver_id` 非空、`version` 符合 `X.Y.Z`、`target_user_permit` 通过 46 字符与 CRC32 校验且必须等于本机 `generated_user_permit`（否则 `UserPermitMismatch`，严重级 `Invalid`）。
- `.SIGN` 审计：`!sign_file_present || !sign_verified` → 记 `UnauthenticatedPermitFile`（严重级 `Blocked`，该文件下许可条目标记 `Blocked`）。
- 单条许可校验：`filename` 非空且不含 `/`、`\` 或 `..`；`encrypted_key_hex` 为 32 位大写 hex，用 `HW_ID` 单块 AES-128 解密得 `DK`；`expiry_date` 为合法 `xs:date`：
  - 若 `evaluation_date > expiry_date`（或提供了 `issue_date` 且 `issue_date > expiry_date`）→ `PermitExpired`（严重级 `Blocked`，条目状态 `Expired`）；
  - 否则若 `0 <= days_until_expiry <= expiring_soon_days`（默认 `30` 天）→ `ExpiringSoon`（严重级 `Warning`，条目状态 `ExpiringSoon`）；
  - 跨数据服务商同 `(product_id, filename, edition_number)` 出现不同 `DK` → 记 `DuplicatePermitConflict`（严重级 `Invalid`）。
- **确定性 `PermitVerdict` 优先级**：`Invalid`（`invalid_issue_count > 0`）> `Blocked`（`blocked_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- `[station]`（必填）：`hw_id`、`m_key`、`m_id`、`evaluation_date`、可选 `expiring_soon_days`（默认 `30`）；
- `[permit_file.<id>]`、`[permit.<id>]`、`[cipher_check.<id>]`；
- 缺失文件、非法日期/整数/hex、悬空引用或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--permit-spec <file>`：加载并评估 Part 15 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-permits`：输出 `format_data_protection_permits_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--permit-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Data Protection & Permits` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+P`**（已核实 `src/viewer/main.cpp` 空闲；`Ctrl+Shift+A..Z` 26 键已满，本刀启用 `Ctrl+Alt+*` 空间）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **User Permit & Cipher Summary**：Overall Verdict、M_ID、User Permit CRC 状态、Valid/ExpiringSoon/Expired/Blocked/Invalid 计数与 AES-CBC 自检状态；
  2. **Dataset Permits Table**：精简列宽展示产品、文件名、版次、到期日与状态，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Data Protection & Permits` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_data_protection_permits`
覆盖：FIPS 单块 AES-128 向量、§15-6.2.5 改进 CBC 向量、PKCS#7 边界与损坏填充拒绝、Table 15-4 User Permit 生成/校验/CRC 篡改、`PERMIT.XML` Header/多服务商合并与冲突/目标 User Permit 不符/过期阻断/30 天将到期告警/`.SIGN` 未认证阻断/`EK`→`DK` 解密、总判优先级、INI 合法/非法路径与 `format_data_protection_permits_text` 断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_data_protection_permits`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_data_protection_permits$"`。
- CLI `--dump-permits` 退码 `0`，非法/缺失 `--permit-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_PERMIT_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `permit_default_off.png`（默认折叠基线）；
  2. `permit_day_panel.png`（Day 调色板展开面板）；
  3. `permit_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `permit_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
