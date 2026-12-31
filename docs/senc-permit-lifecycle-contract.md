# `IHO-S164-SENC-PERMIT-LIFECYCLE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-SENC-PERMIT-LIFECYCLE`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 2.5–2.7**（`§2.5 SENCDelivery` IEC 61174 / 6.8.16 & IHO Res 4/2002 / M-3、`§2.5.2 a–f` & `§2.5.6 a–d` 许可证格式/CRC/30 天临期预警/过期拒载/单元密钥与数据完整性、`§2.5.4 b–e` SA 证书更新与有效期/格式校验，lines 1247–2307）
- **基线提交**：`origin/main` = `4177d3bf6047d596448a4f31b646ca98c9601ee2`（`IHO-S164-MANUAL-UPDATES` 正式 Closed，CI #256 `52952483509` 双绿：Ubuntu 211/211、Windows 206/206）
- **输入 BRIEF**：`/workspace/research/iho-s164-senc-permit-lifecycle/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `data_protection_permits.*`、`multi_provider_permits.*`、`manual_updates_audit.*`、`security/` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/senc_permit_lifecycle.hpp`
  - `src/core/senc_permit_lifecycle.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_senc_permit_lifecycle.cpp` → CTest **`s164_senc_permit_lifecycle`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_senc_permit_lifecycle.cpp` → CTest **`viewer_senc_permit_lifecycle`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_senc_permit_lifecycle$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`data_protection_permits.*`、`multi_provider_permits.*`、`manual_updates_audit.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 211 项 CTest 零回归**（Ubuntu 211 / Windows 206），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/senc_permit_lifecycle.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class SplIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class SplVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct SplSencDeliveryCheck {
  std::string check_id;
  std::string stage_name;             // e.g. "SENC_BaseLoad", "SENC_Update1", "SENC_Disabled"
  bool senc_delivery_enabled{true};
  bool result_matches_enc_update{true};
  bool update_mechanism_at_least_enc{true};
};

struct SplPermitLifecycleCheck {
  std::string check_id;
  std::string cell_name;              // e.g. "101GB00280100"
  bool permit_string_available{true};
  bool format_valid{true};
  bool crc_valid{true};
  bool cell_key_matches{true};
  bool enc_integrity_valid{true};
  int days_until_expiry{90};          // < 0 expired; 0..30 expiring soon; > 30 valid
  bool is_new_install{true};
  bool load_allowed{true};
  bool error_code_reported{false};
  bool expiry_warning_shown{false};   // Required when 0 <= days_until_expiry <= 30 or expired
};

struct SplSaCertificateCheck {
  std::string check_id;
  std::string cert_label;             // e.g. "IHO_SA_2026", "SA_Malformed", "SA_Expired"
  bool preinstalled_cert_present{true};
  bool format_valid{true};
  bool expired{false};
  bool is_certificate_update{false};
  bool verification_allowed{true};    // Must be false if missing/malformed/expired
  bool clear_error_reported{false};   // Must be true if missing/malformed/expired
  bool updated_cert_active{false};    // Must be true when valid && is_certificate_update
};

struct SplScenario {
  std::string scenario_name;
  std::vector<SplSencDeliveryCheck> senc_checks;
  std::vector<SplPermitLifecycleCheck> permit_checks;
  std::vector<SplSaCertificateCheck> sa_cert_checks;
};

struct SplValidationIssue {
  SplIssueSeverity severity{SplIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SencPermitLifecycleReport {
  SplVerdict verdict{SplVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int senc_check_count{0};
  int permit_check_count{0};
  int sa_cert_check_count{0};
  int permit_expiring_soon_count{0};
  int rejected_defect_count{0};
  int sa_cert_updated_count{0};
  std::vector<SplValidationIssue> issues;
};

const char* spl_verdict_name(SplVerdict v);
SplScenario builtin_s164_senc_permit_lifecycle_scenario();
SencPermitLifecycleReport evaluate_senc_permit_lifecycle(const SplScenario& scenario);
bool parse_senc_permit_lifecycle_ini(std::string_view text, SplScenario& out, std::string& error);
bool load_senc_permit_lifecycle_file(const std::string& path, SplScenario& out, std::string& error);
std::string format_senc_permit_lifecycle_summary(const SencPermitLifecycleReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `stage_name`/`cell_name`/`cert_label`。
2. **`SencDeliveryEquivalenceViolation`**（§2.5）：`senc_delivery_enabled == true` 且（`!result_matches_enc_update` 或 `!update_mechanism_at_least_enc`）。
3. **`PermitDefectNotBlocked`**（§2.5.2 a–c, f & §2.5.6）：当 `!permit_string_available || !format_valid || !crc_valid || !cell_key_matches || !enc_integrity_valid` 时，若 `load_allowed == true` 或 `!error_code_reported` 判 `Invalid`；当上述全部正常且 `days_until_expiry >= 0` 时，若 `load_allowed == false` 判 `Invalid`。
4. **`PermitExpiryPolicyViolation`**（§2.5.2 d–e）：
   - `days_until_expiry < 0`（已过期）且无其他格式/完整性缺陷：必须 `expiry_warning_shown == true`（且若 `is_new_install == true` 必须 `load_allowed == false && error_code_reported == true`）；违反判 `Invalid`。
   - `0 <= days_until_expiry <= 30`（30 天临期）且无其他缺陷：必须 `expiry_warning_shown == true`；漏报判 `Invalid`。
5. **`SaCertificateComplianceViolation`**（§2.5.4 b–e）：
   - `!preinstalled_cert_present || !format_valid || expired` 时，必须 `verification_allowed == false && clear_error_reported == true`；否则判 `Invalid`。
   - 合法证书（`preinstalled_cert_present && format_valid && !expired`）时，必须 `verification_allowed == true`，且若 `is_certificate_update == true` 必须 `updated_cert_active == true`；否则判 `Invalid`。

### 3.2 冻结的三类 `Warning` 规则
1. **`PermitExpiringWithin30Days`（`Warning`）**：合法许可证剩余有效期在 30 天以内并已合规展示临期预警（§2.5.2 d）。
2. **`DefectiveOrExpiredArtifactBlocked`（`Warning`）**：非法/CRC 错误/密钥不匹配/过期许可证或异常 SA 证书已被系统合规拦截并上报错误（§2.5.2–§2.5.6）。
3. **`SaCertificateUpdatedOrSencSkipped`（`Warning`）**：SA 证书合规更新生效，或系统声明未启用 SENC 交付（`!senc_delivery_enabled`）记录跳过提示（§2.5 / §2.5.4）。

### 3.3 内置参考套件
`builtin_s164_senc_permit_lifecycle_scenario()` 覆盖 §2.5–§2.7 全部要点：
- SENC 交付等效更新通过 + 未启用 SENC 跳过场景；
- 正常许可证、15 天临期预警许可证、已过期新装拒载、CRC/密钥失败拒载；
- 合法 SA 证书更新生效 + 过期/格式非法 SA 证书拦截；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_senc_permit_lifecycle` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[senc]`、`[permit]`、`[sa_cert]`；
- 未知节名或非法布尔/整数返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--senc-permit-lifecycle <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-senc-permit-lifecycle`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `SENC & Permit Lifecycle (S-164 §2.5–§2.7)`；快捷键 **`Ctrl+Shift+Alt+F`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_senc_permit_lifecycle$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_SENC_PERMIT_LIFECYCLE_OUT_DIR`** 导出 4 张 `1280×800` PNG：`spl_default_off.png`、`spl_day_panel.png`、`spl_dusk_panel.png`、`spl_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_senc_permit_lifecycle` 覆盖 §2.5–§2.7 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_senc_permit_lifecycle` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **213/213 Passed**，既有 211 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
