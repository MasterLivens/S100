# `IHO-S164-DATA-SERVICES-STATUS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-DATA-SERVICES-STATUS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 2.9 & 2.10**（`§2.9.1 CancelledDatasets`、`§2.9.2 CancelReplace`、`§2.9.3 Reissues`、`§2.9.4 ECDISManagement`、`§2.9.5 SupplementaryFiles`、`§2.10.1 UpdateStatusReportENC`、`§2.10.2 UpdateStatusReportENP`、`§2.10.3 MissingRevisionInformation`、`§2.10.4 MultipleRevisionInformation`，lines 2502–2953；援引 **IHO S-98 Appendix C-3**、S-63 / S-100 Part 9）
- **基线提交**：`origin/main` = `1d44898370f4d1a1addca119f2cdc8385131a063`（`IHO-S164-ENC-VIEWING-GROUPS` 正式 Closed，CI #253 `52935275905` 双绿：Ubuntu 205/205、Windows 200/200；S-164 第 3/4/5/6/7/9 章全部 100% 闭环）
- **输入 BRIEF**：`/workspace/research/iho-s164-data-services-status-report/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `update_status_report.*`、`update_review.*`、`dataset_updating.*`、`enc_viewing_groups.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/data_services_status.hpp`
  - `src/core/data_services_status.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_data_services_status.cpp` → CTest **`s164_data_services_status`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_data_services_status.cpp` → CTest **`viewer_data_services_status`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_data_services_status$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`update_status_report.*`、`update_review.*`、`dataset_updating.*`、`enc_viewing_groups.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 205 项 CTest 零回归**（Ubuntu 205 / Windows 200），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/data_services_status.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class DssIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class DssVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class DssCancelMode : std::uint8_t { CancelOnly = 1, FilelessCancelReplace = 2, UpdateCancelReplace = 3 };
enum class DssProductType : std::uint8_t { EncS101 = 1, Enp = 2 };
enum class DssRevisionStatus : std::uint8_t { UpToDate = 1, OutOfDate = 2, Unknown = 3 };

struct DssCancellationCheck {
  std::string check_id;
  std::string cell_name;                      // e.g. "101GB00280200", "101GB00380620"
  DssCancelMode mode{DssCancelMode::CancelOnly};
  bool cancellation_reported{true};
  bool displayed_in_ecdis{false};
  bool s63_warning_shown{false};              // Required if CancelOnly && displayed_in_ecdis
  std::vector<std::string> expected_replacements;
  std::vector<std::string> reported_replacements;
};

struct DssReissueSupportCheck {
  std::string check_id;
  std::string cell_name;                      // e.g. "101GB0050162D", "101GB00303040"
  bool has_prior_history{false};
  bool reissue_installed{true};
  bool subsequent_update_applied{true};       // Seamless follow-up update continuity
  bool has_supplementary_update{false};
  bool supplementary_replaced{true};          // Direct replacement of support/note file
  bool references_intact{true};               // Existing feature references preserved
};

struct DssStatusReportCheck {
  std::string check_id;
  std::string cell_name;
  DssProductType product_type{DssProductType::EncS101};
  DssProductType filter_product{DssProductType::EncS101};
  bool route_filter_active{false};
  bool intersects_route{true};
  bool included_in_report{true};
  bool revision_info_present{true};
  bool multiple_revision_sources{false};
  DssRevisionStatus expected_status{DssRevisionStatus::UpToDate};
  DssRevisionStatus observed_status{DssRevisionStatus::UpToDate};
};

struct DssScenario {
  std::string scenario_name;
  std::vector<DssCancellationCheck> cancellation_checks;
  std::vector<DssReissueSupportCheck> reissue_support_checks;
  std::vector<DssStatusReportCheck> status_report_checks;
};

struct DssValidationIssue {
  DssIssueSeverity severity{DssIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DataServicesStatusReport {
  DssVerdict verdict{DssVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int cancellation_check_count{0};
  int reissue_support_check_count{0};
  int status_report_check_count{0};
  int cancelled_with_warning_count{0};
  int unknown_revision_count{0};
  int multiple_revision_count{0};
  std::vector<DssValidationIssue> issues;
};

const char* dss_verdict_name(DssVerdict v);
const char* dss_cancel_mode_name(DssCancelMode m);
const char* dss_product_name(DssProductType p);
const char* dss_revision_status_name(DssRevisionStatus s);
DssScenario builtin_s164_data_services_status_scenario();
DataServicesStatusReport evaluate_data_services_status(const DssScenario& scenario);
bool parse_data_services_status_ini(std::string_view text, DssScenario& out, std::string& error);
bool load_data_services_status_file(const std::string& path, DssScenario& out, std::string& error);
std::string format_data_services_status_summary(const DataServicesStatusReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `cell_name`。
2. **`CancelledCellComplianceViolation`**（§2.9.1）：`!cancellation_reported`，或 `mode == CancelOnly && displayed_in_ecdis && !s63_warning_shown`。
3. **`CancelReplaceReportIncomplete`**（§2.9.2）：`mode != CancelOnly`（`FilelessCancelReplace` 或 `UpdateCancelReplace`）时，`expected_replacements` 为空或 `reported_replacements` 与 `expected_replacements` 集合（去重排序后）不一致。
4. **`ReissueOrSupplementaryFailure`**（§2.9.3–§2.9.5）：`!reissue_installed`、或 `!subsequent_update_applied`、或 `has_supplementary_update && (!supplementary_replaced || !references_intact)`。
5. **`StatusReportFilterOrRevisionViolation`**（§2.10.1–§2.10.4）：
   - `expected_included = (product_type == filter_product) && (!route_filter_active || intersects_route)`，若 `included_in_report != expected_included` 判 `Invalid`；
   - `!revision_info_present` 时，`observed_status` 必须为 `Unknown`（否则判 `Invalid`）；
   - `revision_info_present` 且 `included_in_report` 时，若 `observed_status != expected_status`（含多修订信息串扰误判）判 `Invalid`。

### 3.2 冻结的三类 `Warning` 规则
1. **`CancelledCellDisplayedWithWarning`（`Warning`）**：已撤销单元在 ECDIS 中保留显示但合规展示了 S-63 警告语（§2.9.1）。
2. **`MissingRevisionMarkedUnknown`（`Warning`）**：缺失修订基线时，系统按 S-98 Appendix C-3 合规标为 `"Unknown"`（§2.10.3）。
3. **`MultipleRevisionIndependentBaseline`（`Warning`）**：多修订信息并存时，ENC/ENP 已按各自修订基线独立判定无串扰（§2.10.4）。

### 3.3 内置参考套件
`builtin_s164_data_services_status_scenario()` 覆盖 §2.9.1–§2.9.5 与 §2.10.1–§2.10.4 全部 9 个小节：
- `101GB00280200`（撤销保留显示带 S-63 警告）、`101GB00380620` → `101GB00383710`/`101GB00383720`（Fileless Cancel）、`101GB00380720` → `101GB00389320`（Cancellation Update）；
- `101GB0050162D`（无历史重发）与 `101GB00303040`（有历史重发 + 后续更新 + 支持文件直接替换）；
- ENC/ENP 产品+航线过滤、缺失修订标 `Unknown`、多修订信息独立判定；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_data_services_status` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[cancellation]`、`[reissue_support]`、`[status_report]`；逗号分隔列表字段（如 `expected_replacements` / `reported_replacements`）自动去首尾空白；
- 未知节名或非法枚举/布尔返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--data-services-status <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-data-services-status`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Data Services & Status (S-164 §2.9–§2.10)`；快捷键 **`Ctrl+Shift+Alt+C`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_data_services_status$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_DATA_SERVICES_STATUS_OUT_DIR`** 导出 4 张 `1280×800` PNG：`dss_default_off.png`、`dss_day_panel.png`、`dss_dusk_panel.png`、`dss_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_data_services_status` 覆盖 §2.9.1–§2.9.5 与 §2.10.1–§2.10.4 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_data_services_status` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **207/207 Passed**，既有 205 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
