# `IHO-S164-MULTI-PROVIDER-PERMITS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-MULTI-PROVIDER-PERMITS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 2.8 – Multi-Provider Dataset & Permit Management**（`§2.8.1 DataManagement`、`§2.8.2 AdditionalPermits`、`§2.8.3 ProviderChange`，lines 2308–2501）
- **基线提交**：`origin/main` = `51576ebb7870e946f2ef076dfa6bf3ddf75a5e72`（`IHO-S164-DATA-SERVICES-STATUS` 正式 Closed，CI #254 `52940385268` 双绿：Ubuntu 207/207、Windows 202/202）
- **输入 BRIEF**：`/workspace/research/iho-s164-multi-provider-management/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `data_protection_permits.*`、`data_services_status.*`、`security/` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/multi_provider_permits.hpp`
  - `src/core/multi_provider_permits.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_multi_provider_permits.cpp` → CTest **`s164_multi_provider_permits`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_multi_provider_permits.cpp` → CTest **`viewer_multi_provider_permits`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_multi_provider_permits$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`data_protection_permits.*`、`data_services_status.*`、`enc_viewing_groups.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 207 项 CTest 零回归**（Ubuntu 207 / Windows 202），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/multi_provider_permits.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class MppIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class MppVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct MppProviderIsolationCheck {
  std::string check_id;
  std::string provider_id;            // e.g. "DS1", "DS2"
  std::string cell_name;              // e.g. "101GB00283000"
  std::string expected_cert_id;       // Provider's certificate/key ID
  std::string used_cert_id;
  bool permit_store_isolated{true};   // Separate per-provider permit store
  bool shared_across_providers{false};// Same cell present under multiple providers
  bool metadata_preserved{true};      // No cross-provider overwrite/corruption
  bool decryption_succeeded{true};
};

struct MppAdditionalPermitsCheck {
  std::string check_id;
  std::string target_provider_id;     // e.g. "DS1 - GB"
  std::string applied_provider_id;
  std::vector<std::string> existing_cells;
  std::vector<std::string> added_cells;      // e.g. "101GB00255000", "101GB00270000"
  std::vector<std::string> resulting_cells;  // Must equal union(existing_cells, added_cells)
};

struct MppProviderChangeCheck {
  std::string check_id;
  std::string from_provider_id;       // e.g. "DS1"
  std::string to_provider_id;         // e.g. "DS2"
  bool shared_cells_corrupted{false}; // Must be false
  bool target_has_valid_permits{true};
  bool load_allowed{true};            // Must be false when !target_has_valid_permits
  bool no_permit_prompt_shown{false}; // Must be true when !target_has_valid_permits
  std::string prompt_text;            // e.g. "no valid permits available for this data provider"
};

struct MppScenario {
  std::string scenario_name;
  std::vector<MppProviderIsolationCheck> isolation_checks;
  std::vector<MppAdditionalPermitsCheck> additional_permit_checks;
  std::vector<MppProviderChangeCheck> provider_change_checks;
};

struct MppValidationIssue {
  MppIssueSeverity severity{MppIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct MultiProviderPermitsReport {
  MppVerdict verdict{MppVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int isolation_check_count{0};
  int additional_permit_check_count{0};
  int provider_change_check_count{0};
  int shared_cell_isolated_count{0};
  int permit_merge_expanded_count{0};
  int unlicensed_load_blocked_count{0};
  std::vector<MppValidationIssue> issues;
};

const char* mpp_verdict_name(MppVerdict v);
MppScenario builtin_s164_multi_provider_permits_scenario();
MultiProviderPermitsReport evaluate_multi_provider_permits(const MppScenario& scenario);
bool parse_multi_provider_permits_ini(std::string_view text, MppScenario& out, std::string& error);
bool load_multi_provider_permits_file(const std::string& path, MppScenario& out, std::string& error);
std::string format_multi_provider_permits_summary(const MultiProviderPermitsReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `provider_id`/`cell_name`/`target_provider_id`/`from_provider_id`/`to_provider_id`。
2. **`ProviderIsolationViolation`**（§2.8.1）：`!permit_store_isolated`、`expected_cert_id.empty()`、`used_cert_id != expected_cert_id`、`!metadata_preserved`、或 `!decryption_succeeded`。
3. **`AdditionalPermitsMergeViolation`**（§2.8.2）：`applied_provider_id != target_provider_id`、`added_cells.empty()`、或 `resulting_cells`（去重排序后）不等于 `existing_cells ∪ added_cells`（含误清空既有许可证或遗漏新增单元）。
4. **`ProviderSwitchCorruption`**（§2.8.3）：`shared_cells_corrupted == true`。
5. **`UnlicensedProviderLoadViolation`**（§2.8.3）：
   - `!target_has_valid_permits` 时，若 `load_allowed == true`、或 `!no_permit_prompt_shown`、或 `prompt_text`（转小写后）不含 `"no valid permits"`，判 `Invalid`；
   - `target_has_valid_permits` 时，若 `load_allowed == false` 判 `Invalid`。

### 3.2 冻结的三类 `Warning` 规则
1. **`SharedCellIsolatedAcrossProviders`（`Warning`）**：跨服务商共有单元（如 `101GB00283000`）已按服务商独立隔离存储并成功解密（§2.8.1）。
2. **`AdditionalPermitsMergedToProvider`（`Warning`）**：增量许可证（如 `101GB00255000`、`101GB00270000`）已按并集无损合并至对应服务商且保留全部既有许可（§2.8.2）。
3. **`UnlicensedProviderLoadRejected`（`Warning`）**：目标服务商无有效许可证，系统合规拒绝加载并弹出无证提示（§2.8.3）。

### 3.3 内置参考套件
`builtin_s164_multi_provider_permits_scenario()` 覆盖 §2.8.1–§2.8.3 全部 3 个小节：
- `DS1` 与 `DS2` 独立许可证存储与各自证书解密，含跨服务商共有单元 `101GB00283000` 隔离；
- 向 `DS1 - GB` 增量合并 `101GB00255000`、`101GB00270000` 且保留原有 `101GB00283000`；
- `DS1` 切换至有效 `DS2` 无损坏，以及无有效许可目标 `DS2` `S100_ROOT` 拒载并提示 `"no valid permits available for this data provider"`；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_multi_provider_permits` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[isolation]`、`[additional_permits]`、`[provider_change]`；逗号分隔列表字段自动去首尾空白；
- 未知节名或非法布尔/缺项返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--multi-provider-permits <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-multi-provider-permits`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Multi-Provider Permits (S-164 §2.8)`；快捷键 **`Ctrl+Shift+Alt+D`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_multi_provider_permits$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_MULTI_PROVIDER_PERMITS_OUT_DIR`** 导出 4 张 `1280×800` PNG：`mpp_default_off.png`、`mpp_day_panel.png`、`mpp_dusk_panel.png`、`mpp_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_multi_provider_permits` 覆盖 §2.8.1–§2.8.3 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_multi_provider_permits` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **209/209 Passed**，既有 207 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
