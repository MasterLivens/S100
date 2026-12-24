# `IHO-S100-MANUAL-UPDATES` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-MANUAL-UPDATES`
- **规范依据**：IHO S-98 Ed 2.0.0 **Appendix A – Manual Updates**（§A.1、**Table 8** 8 项 Point、**Table 9** 3 项 Curve、**Table 10** 3 项 Surface 共 14 项最小强制手动更新符号目录与 §A.2 属性合规校验）及 **§12.12.1 Manual updates**（Add/Delete/Modify 动作、光标拾取强制溯源、官方 ENC 不可变保证、等效告警/提示裁决与归档生命周期；补齐本刀后 S-98 全部 8 份附录 Appendix A–H 核心能力全面闭环）
- **基线提交**：`origin/main` = `fb621d56090fd5df117e196fb42d9ff2893b5f5e`（`IHO-S100-PHYSICAL-DISPLAY` 正式 Closed，CI #204 `51513629715` 双绿：Ubuntu 113/113、Windows 108/108）
- **输入 BRIEF**：`/workspace/research/iho-s100-manual-updates/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/manual_update_catalogue.hpp`
  - `src/core/manual_update_catalogue.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_manual_updates.cpp` → CTest **`s100_manual_updates`**（原生）
  - `tests/test_viewer_manual_updates.cpp` → CTest **`viewer_manual_updates`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_manual_updates$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** `security/`、全局 `mm_to_px`、符号/线型/海图绘制、`update_review.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`pick.*`、`sysdb.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 113 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不实现画布鼠标交互绘图工具、不改动 `update_review.*` 既有 API、不写回或篡改任何官方 S-101 ENC 数据集文件。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/manual_update_catalogue.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class ManualUpdateGeometry : std::uint8_t {
  Point = 1,
  Curve = 2,
  Surface = 3
};

enum class ManualUpdateAction : std::uint8_t {
  Add = 1,
  Delete = 2,
  Modify = 3
};

enum class ManualUpdateSymbolId : std::uint8_t {
  // Table 8 — Point (8)
  Depth = 1,
  Underwater = 2,
  Wreck = 3,
  Obstruction = 4,
  Beacon = 5,
  Buoy = 6,
  CautionVicinity = 7,
  CautionObjectMissing = 8,
  // Table 9 — Curve (3)
  DangerCurve = 9,
  CableCurve = 10,
  OtherCurve = 11,
  // Table 10 — Surface (3)
  RestrictedArea = 12,
  CautionArea = 13,
  OtherSurface = 14
};

enum class ManualUpdateAlertLevel : std::uint8_t {
  None = 0,
  Indication = 1,
  Warning = 2,
  Alarm = 3
};

struct ManualUpdateSymbolSpec {
  ManualUpdateSymbolId id{ManualUpdateSymbolId::Depth};
  const char* canonical_key{""};     // e.g. "depth", "caution_vicinity", "restricted_area"
  const char* display_name{""};      // Official Table 8/9/10 name
  ManualUpdateGeometry geometry{ManualUpdateGeometry::Point};
  const char* s101_attribute_guidance{""};
  bool requires_depth_value{false};
  bool requires_information_text{false};
};

struct ManualUpdateEntrySpec {
  std::string id;
  ManualUpdateAction action{ManualUpdateAction::Add};
  ManualUpdateGeometry geometry{ManualUpdateGeometry::Point};
  std::string symbol_key;            // Matched case-insensitively against canonical_key or display_name
  std::string target_feature_id;     // Mandatory for Delete & Modify
  std::string source;                // Mandatory provenance (§12.12.1)
  std::string entered_by;            // Mandatory provenance (§12.12.1)
  std::string entered_utc;           // Mandatory provenance (§12.12.1)
  std::optional<double> depth_value_m;
  std::string water_level_effect;
  std::string information_text;
  std::size_t point_count{0};        // Point >= 1, Curve >= 2, Surface >= 3
  bool archived{false};
};

struct ManualUpdatesScenario {
  double safety_contour_m{10.0};     // Must be > 0
  std::string voyage_id;
  std::vector<ManualUpdateEntrySpec> updates;
};

struct ManualUpdateEntryResult {
  ManualUpdateEntrySpec spec;
  std::optional<ManualUpdateSymbolId> resolved_symbol;
  std::string resolved_symbol_name;
  bool valid{true};
  bool preserves_official_enc{true}; // Always true per §12.12.1
  bool displayed{false};             // false if archived or invalid
  ManualUpdateAlertLevel alert_level{ManualUpdateAlertLevel::None};
  std::string alert_category;
  std::vector<std::string> validation_errors;
};

struct ManualUpdatesReport {
  double safety_contour_m{10.0};
  std::string voyage_id;
  std::size_t catalogue_symbol_count{14};
  bool official_enc_preserved{true};
  std::size_t total_count{0};
  std::size_t active_count{0};
  std::size_t archived_count{0};
  std::size_t valid_count{0};
  std::size_t invalid_count{0};
  std::size_t alarm_count{0};
  std::size_t warning_count{0};
  std::size_t indication_count{0};
  std::vector<ManualUpdateEntryResult> results;
};

// Complete 14-symbol S-98 Appendix A Tables 8–10 registry (8 Point + 3 Curve + 3 Surface).
const std::vector<ManualUpdateSymbolSpec>& manual_update_symbol_registry();

// Lookup symbol by key or display name with strict geometry binding; returns std::nullopt on mismatch.
std::optional<ManualUpdateSymbolSpec> lookup_manual_update_symbol(
    const std::string& key_or_name,
    ManualUpdateGeometry geometry);

// Evaluates S-98 Appendix A & §12.12.1 manual update compliance, alerts & archival lifecycle.
bool evaluate_manual_updates(const ManualUpdatesScenario& scenario,
                             ManualUpdatesReport* out,
                             std::string* error = nullptr);

// Zero-dependency UTF-8 INI loader for [meta] and [update].
bool parse_manual_updates_spec_text(const std::string& text,
                                    ManualUpdatesScenario* out,
                                    std::string* error = nullptr);
bool load_manual_updates_spec_file(const std::filesystem::path& path,
                                   ManualUpdatesScenario* out,
                                   std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-manual-updates & CTest.
std::string format_manual_updates_text(const ManualUpdatesReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 Appendix A 全量 14 项最小标准符号目录（Tables 8–10）
- **Table 8（Point，8 项）**：`Depth`、`Underwater`、`Wreck`、`Obstruction`、`Beacon`、`Buoy`、`Caution (Vicinity)`、`Caution (Object Missing)`；
- **Table 9（Curve，3 项）**：`Danger`、`Cable`、`Other`；
- **Table 10（Surface，3 项）**：`Restricted Area`、`Caution Area`、`Other`；
- `lookup_manual_update_symbol` 必须执行严格几何绑定（例如用 `Point` 查 `Restricted Area` 或用 `Surface` 查 `Wreck` 必须返回 `std::nullopt`）。

### 3.2 严格 INI 解析 vs 单条记录领域校验边界
- **INI 解析阶段（`parse_manual_updates_spec_text` 返回 `false`，Viewer CLI 退码 `2`）**：
  - 缺失文件、未知节名、非法键值语法、`safety_contour_m <= 0`、未知 `action`（非 `add`/`delete`/`modify`）、未知 `geometry`（非 `point`/`curve`/`surface`）、非法数值或布尔值；
- **单条记录领域校验（`evaluate_manual_updates` 标 `valid = false`，`displayed = false`，`alert_level = None`，记入 `invalid_count` 与 `validation_errors`）**：
  - 未知符号或几何原语不匹配；
  - 缺失任一强制溯源字段（`id`、`source`、`entered_by`、`entered_utc`）；
  - `Delete`/`Modify` 缺少非空 `target_feature_id`；
  - `Depth` 缺少有限数值 `depth_value_m`；
  - `Caution (Vicinity)`、`Caution (Object Missing)`、`Caution Area`、`Restricted Area`、`Underwater` 缺少非空 `information_text`；
  - 几何点数不足（`Point < 1`、`Curve < 2`、`Surface < 3`）。
- 每条记录恒定保持 `preserves_official_enc = true`（官方 ENC 不可变）。

### 3.3 等效告警/提示与归档生命周期（§12.12.1 & §A.1）
- **归档态（`archived == true`）**：`displayed = false`、`alert_level = None`，计入 `archived_count`（保留至下一航次开始复核）；
- **有效活动态（`valid && !archived`）**：`displayed = true`，计入 `active_count`：
  - `Delete` 动作 → `Indication`（覆盖删除标注，不改官方 ENC）；
  - `Depth`、`Wreck`、`Obstruction`：`depth_value_m` 存在且 `<= safety_contour_m`，或 `Wreck`/`Obstruction` 无水深值 → **`Alarm`**；若 `depth_value_m > safety_contour_m` → `None`；
  - `Underwater`（Point）、`Danger`（Curve）→ **`Warning`**；
  - `Caution (Vicinity)`、`Caution (Object Missing)`、`Caution Area`（Surface）、`Restricted Area`（Surface）、`Cable`（Curve）→ **`Indication`**；
  - `Beacon`、`Buoy`、`Other`（Curve/Surface）→ **`None`**。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--manual-updates-spec <file>`：加载并评估场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-manual-updates`：输出 `format_manual_updates_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--manual-updates-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Manual Updates` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+M`**（已全量核验 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Manual Updates Summary**：Catalogue（`14 Symbols (8P/3C/3S)`）、Safety Contour（`m`）、Active / Archived、Valid / Invalid、Alerts（`Alarm / Warn / Ind`）及 `Official ENC: Preserved`；
  2. **Updates & Alerts Table**：精简列宽展示 ID、Action、Symbol、Alert Level、Status（`ACTIVE`/`ARCHIVED`/`INVALID`），零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#204 一次双绿经验）
- `Manual Updates` 面板及其**全部子控件**必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_manual_updates`
覆盖：
1. Table 8（8 项）、Table 9（3 项）、Table 10（3 项）全量 14 项注册表与几何原语不匹配拒绝；
2. Add/Delete/Modify 动作、`Delete`/`Modify` 缺 `target_feature_id` 拒绝、`preserves_official_enc == true`；
3. 溯源字段缺失、`Depth` 缺水深、`Caution`/`Restricted Area`/`Underwater` 缺说明、几何点数不足拒绝；
4. 等效告警全矩阵（`Depth`/`Wreck`/`Obstruction` `<= safety_contour` 为 `Alarm`、`>` 为 `None`；`Underwater`/`Danger` 为 `Warning`；`Caution`/`Restricted Area`/`Cable`/`Delete` 为 `Indication`；`Beacon`/`Buoy`/`Other` 为 `None`）；
5. 归档记录 `displayed == false`、`alert_level == None` 且计入 `archived_count`；
6. 畸形 INI 拒绝与 `format_manual_updates_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_manual_updates`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_manual_updates$"`。
- CLI `--dump-manual-updates` 退码 `0`，非法/缺失 `--manual-updates-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_MANUAL_UPDATES_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `mu_default_off.png`：默认折叠基线（零回归）；
  2. `mu_day_panel.png`：Day 调色板展开 `Manual Updates` 面板；
  3. `mu_dusk_panel.png`：Dusk 调色板展开 `Manual Updates` 面板；
  4. `mu_night_panel.png`：Night 调色板展开 `Manual Updates` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
