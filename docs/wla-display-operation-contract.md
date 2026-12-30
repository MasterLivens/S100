# `IHO-S164-WLA-DISPLAY-OPERATION` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-WLA-DISPLAY-OPERATION`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.10 — *Display and Operation of Water Level Adjustment***（`§3.10.1 WaterLevelAdjustment`、`§3.10.2 AdjustmentOfDepthValues`、`§3.10.3 WLAFeatureInformation`、`§3.10.4 WLATimePeriod`、`§3.10.5 IncompatibleDatums`、`§3.10.6 WLAPlanning1`；援引 **IHO S-98 Annex C C-4.2.1 / C-4.2.2 / C-4.2.6 / C-4.2.7 / C-4.3.2**）
- **基线提交**：`origin/main` = `0f5fa040bb24232a120cbbe78de5f79071261c59`（`IHO-S164-SCALE-NAV-PURPOSE` 正式 Closed，CI `52754303687` 双绿：Ubuntu 181/181、Windows 176/176）
- **输入 BRIEF**：`/workspace/research/iho-s164-wla-display-operation/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读 S-164 §3.10 水位校正显示、Pick Report 归属、垂直基准兼容与航线规划校核模块，与已闭环的 `safety_contour_wla.*`（§7.2.1）、`wla_route.*`、`water_level_adjustment.*`、`scale_nav_purpose.*` 及全部模块完全正交；
- **零 Qt、零外部依赖、零网络 I/O**，不改实时 S-102/S-104 渲染或符号/线型绘制。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块：
  - `include/s100/wla_display_operation.hpp`
  - `src/core/wla_display_operation.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_wla_display_operation.cpp` → CTest **`s164_wla_display_operation`**（**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_wla_display_operation.cpp` → CTest **`viewer_wla_display_operation`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_wla_display_operation$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `safety_contour_wla.*`、`wla_route.*`、`water_level_adjustment.*`、`scale_nav_purpose.*`、`safety_depth_shallow_labels.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 181 项 CTest 零回归**（Ubuntu 181 / Windows 176），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/wla_display_operation.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class WdoIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class WdoVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

enum class WdoPickSource : std::uint8_t {
  None = 0,
  S102Only = 1,
  S104AndS102 = 2,
  S101AndS104 = 3,
  VerticalClearance = 4
};

struct WdoEnableCheck {
  std::string check_id;
  bool wla_enabled{true};
  int interop_level{2};
  double safety_contour_m{11.4};
  double wla_boundary_m{100.0};
  bool permanent_indication_shown{true};
  bool wla_boundary_shown{true};
  std::string s102_legend_datum;  // Required non-empty when wla_enabled
  std::string s104_legend_datum;  // Required non-empty when wla_enabled
};

struct WdoAdjustmentItem {
  std::string item_id;
  bool is_vertical_clearance{false}; // false -> depth (raw + wl), true -> clearance (raw - wl)
  double raw_value_m{0.0};
  double water_level_m{0.0};
  WdoPickSource pick_source{WdoPickSource::S104AndS102};
  bool observed_supplied{false};
  double observed_adjusted_m{0.0};
};

struct WdoTimePeriodCheck {
  std::string check_id;
  std::string start_utc;             // ISO-8601 UTC (must be < end_utc)
  std::string end_utc;
  std::vector<double> window_water_levels_m; // Conservative minimum used
  double raw_depth_m{11.0};
  double safety_contour_m{11.4};
  bool permanent_time_period_indication{true};
  bool observed_supplied{false};
  double observed_conservative_wl_m{0.0};
};

struct WdoDatumDataset {
  std::string dataset_id;            // e.g. "104AA005X01NW.H5", "102AA005X01SE.H5"
  std::string reference_vertical_datum;
  std::string dataset_vertical_datum;
  bool observed_supplied{false};
  bool observed_accepted{true};
};

struct WdoRoutePlanCheck {
  std::string plan_id;               // e.g. "WLAPlanning1_LowWater", "WLAPlanning1_HighWater"
  std::string cell_id;               // e.g. "101AA00X01NW.000"
  std::string departure_utc;
  double speed_kn{11.0};
  double safety_contour_m{11.4};
  double min_leg_raw_depth_m{11.0};
  double water_level_at_eta_m{0.0};
  bool observed_supplied{false};
  bool observed_shoal_warning{false};
};

struct WdoScenario {
  std::string scenario_name;
  std::vector<WdoEnableCheck> enable_checks;
  std::vector<WdoAdjustmentItem> adjustments;
  std::vector<WdoTimePeriodCheck> time_periods;
  std::vector<WdoDatumDataset> datum_datasets;
  std::vector<WdoRoutePlanCheck> route_plans;
};

struct WdoAdjustmentResult {
  std::string item_id;
  bool is_vertical_clearance{false};
  double expected_adjusted_m{0.0};
  WdoPickSource pick_source{WdoPickSource::None};
};

struct WdoTimePeriodResult {
  std::string check_id;
  double conservative_wl_m{0.0};
  double adjusted_depth_m{0.0};
  bool shoal_warning{false};
};

struct WdoDatumResult {
  std::string dataset_id;
  bool expected_accepted{false};
};

struct WdoRoutePlanResult {
  std::string plan_id;
  double adjusted_depth_m{0.0};
  bool expected_shoal_warning{false};
};

struct WdoValidationIssue {
  WdoIssueSeverity severity{WdoIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct WlaDisplayOperationReport {
  WdoVerdict verdict{WdoVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int enable_check_count{0};
  int adjustment_count{0};
  int time_period_count{0};
  int accepted_datum_count{0};
  int rejected_datum_count{0};
  int route_plan_count{0};
  int route_shoal_warning_count{0};
  std::vector<WdoAdjustmentResult> adjustment_results;
  std::vector<WdoTimePeriodResult> time_period_results;
  std::vector<WdoDatumResult> datum_results;
  std::vector<WdoRoutePlanResult> route_plan_results;
  std::vector<WdoValidationIssue> issues;
};

const char* wdo_verdict_name(WdoVerdict v);
const char* wdo_pick_source_name(WdoPickSource s);

double compute_wla_adjusted_value(bool is_vertical_clearance,
                                  double raw_value_m,
                                  double water_level_m);
WdoScenario builtin_s164_wla_display_operation_scenario();
WlaDisplayOperationReport evaluate_wla_display_operation(const WdoScenario& scenario);
bool parse_wla_display_operation_ini(std::string_view text, WdoScenario& out, std::string& error);
bool load_wla_display_operation_file(const std::string& path, WdoScenario& out, std::string& error);
std::string format_wla_display_operation_summary(const WlaDisplayOperationReport& report);
```

---

## 3. 判定与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 核心计算与判定
1. **启用与图例（`§3.10.1`）**：`wla_enabled == true` 时，`permanent_indication_shown`、`wla_boundary_shown`、`s102_legend_datum`、`s104_legend_datum` 均须满足。
2. **水深/净空与 Pick Report（`§3.10.2–§3.10.3`）**：水深 `raw + wl`，净空 `raw - wl`，Pick Report `pick_source != None`。
3. **时间窗保守水位（`§3.10.4`）**：取 `min(window_water_levels_m)`，校验 `start_utc < end_utc` 与常驻时间窗提示。
4. **垂直基准兼容（`§3.10.5`）**：`dataset_vertical_datum == reference_vertical_datum` 时 `expected_accepted = true`，否则 `false`。
5. **航线规划校核（`§3.10.6`）**：`adjusted_depth_m = min_leg_raw_depth_m + water_level_at_eta_m`，`< safety_contour_m` 报浅水警告，否则通过。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：所有检查集合均为空，或存在负安全等深线、非正边界/航速、NaN 数值、重复 ID。
2. **`MissingWlaPermanentIndication`** / **`MissingWlaBoundary`** / **`MissingLegendVerticalDatum`**。
3. **`AdjustedDepthMismatch`**（偏差 `> 1e-3`）/ **`MissingPickReportSource`**。
4. **`InvalidTimePeriod`**（`end_utc <= start_utc`、时间窗水位样本为空或缺失常驻时间窗提示）。
5. **`IncompatibleDatumAccepted`** / **`CompatibleDatumRejected`**。
6. **`RouteWlaCheckMismatch`**。

### 3.3 冻结的三类 `Warning` 规则
1. **`WlaActivePermanentNotice`（`Warning`）**：WLA 处于激活态并显示常驻提示。
2. **`IncompatibleDatasetsRejected`（`Warning`）**：至少一个垂直基准不兼容数据集在安装校核中被拒收。
3. **`RouteShoalUnderWla`（`Warning`）**：至少一条 WLA 航线规划在计划出发时间触发浅水警告。

### 3.4 内置参考套件
`builtin_s164_wla_display_operation_scenario()` 覆盖 §3.10.1–§3.10.6：`11.4 m` / Interop Level 2 / `100 m` 边界、水深与净空校正及 4 类 Pick Report 来源、`2021-11-08T12:30:00Z..14:00:00Z` 保守最低水位、拒收 `104AA005X01NW.H5`/`102AA005X01NW.H5`/`111AA005X01NW.H5` 并放行 `102AA005X01SE.H5`，以及 `101AA00X01NW.000`（`11 kn` / `11.4 m`）低潮告警与高潮通过两条规划方案。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[enable]`、`[adjustment]`、`[time_period]`、`[datum]`、`[route_plan]`；
- 未知节名或非法字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--wla-display-operation <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-wla-display-operation`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `WLA Display & Operation (S-164 §3.10)`；快捷键 **`Ctrl+Alt+1`**（已核查 `Ctrl+Alt+0..9` 全部空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_wla_display_operation$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_WLA_DISPLAY_OP_OUT_DIR`** 导出 4 张 `1280×800` PNG：`wdo_default_off.png`、`wdo_day_panel.png`、`wdo_dusk_panel.png`、`wdo_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_wla_display_operation` 覆盖 §3.10.1–§3.10.6 全部规范用例与负例、3 类冻结 `Warning` 与 UTF-8 INI（临时文件用 `std::filesystem::temp_directory_path()`）；
2. `viewer_wla_display_operation` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **183/183 Passed**，既有 181 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
