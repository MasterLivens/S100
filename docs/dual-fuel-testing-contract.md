# `IHO-S164-DUAL-FUEL-TESTING` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-DUAL-FUEL-TESTING`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Chapter 9 — *Dual Fuel Testing***（`§9.3.1` `DualFuelSimple`、`§9.3.2` `DualFuelSimpleUpdate`、`§9.3.3` `DualFuelPreference` 与 `§9.6–§9.8` 跨 S-101 / S-57 格式单航线无缝核查；援引 **IHO S-98 Annex C C.18.1**）
- **基线提交**：`origin/main` = `c1bc87a0db4aa67dc51b2174e765245d9d659ad2`（`IHO-S164-SAFETY-CONTOUR-DETECTION` 正式 Closed，CI #234 `52715721578` 双绿：Ubuntu 169/169、Windows 164/164）
- **输入 BRIEF**：`/workspace/research/iho-s164-dual-fuel-testing/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 已闭环的 `IHO-S100-DUAL-FUEL`（`dual_fuel.*`，S-98 §18 显示窗口与叠层门控）及 `IHO-S100-DATASET-UPDATING`（`dataset_updating.*`）**均不得重开或修改**；
- 本刀作为完全独立的正交模块落地 **IHO S-164 §9.3 & §9.6–§9.8 双燃料混合交换集入库/顺序更新、S-101 默认优先与跨格式单航线接缝核查核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不写 ISO 8211 S-57 二进制解析器，不改实时 S-101 画布渲染）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/dual_fuel_testing.hpp`
  - `src/core/dual_fuel_testing.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_dual_fuel_testing.cpp` → CTest **`s164_dual_fuel_testing`**（原生；**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_dual_fuel_testing.cpp` → CTest **`viewer_dual_fuel_testing`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_dual_fuel_testing$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `dual_fuel.*`、`dataset_updating.*`、`safety_contour_detection.*`、`special_conditions.*`、`largest_scale_hazards.*`、`polar_regions.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 169 项 CTest 零回归**（Ubuntu 169 / Windows 164），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/dual_fuel_testing.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class DftIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class DftVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class DftEncFormat : std::uint8_t {
  S101 = 1,
  S57 = 2
};

enum class DftCellStatus : std::uint8_t {
  Active = 1,
  SupersededByS101 = 2
};

enum class DftAlertCategory : std::uint8_t {
  NavigationalHazard = 1,   // S-164 §9.6
  SpecialConditionArea = 2, // S-164 §9.7
  SafetyContourCrossing = 3 // S-164 §9.8
};

struct DftBaseCell {
  std::string cell_id;        // Required non-empty, unique (e.g. "101AA00X0000.000", "GB5X01NW.000")
  DftEncFormat format{DftEncFormat::S101};
  std::string coverage_slot;  // Logical geographic cell slot for §9.3.3 preference matching
  int edtn{1};                // Edition >= 1
  int updn{0};                // Update Number >= 0
  std::string uadt;           // Update Application Date (YYYYMMDD)
  std::string isdt;           // Issue Date (YYYYMMDD)
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  int max_display_scale{0};   // > 0
};

struct DftUpdateRecord {
  std::string cell_id;        // Must match an installed DftBaseCell
  DftEncFormat format{DftEncFormat::S101};
  int edtn{1};                // Must equal installed cell's edtn
  int updn{1};                // Must equal installed cell's current updn + 1
  std::string uadt;           // Valid YYYYMMDD
  std::string isdt;           // Valid YYYYMMDD
};

struct DftRouteFeature {
  std::string feature_id;     // Required non-empty, unique
  std::string cell_id;        // Must match a DftBaseCell
  DftAlertCategory category{DftAlertCategory::NavigationalHazard};
  std::string label;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct DftWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct DftScenario {
  std::string scenario_name;
  bool prefer_s101{true};                 // §9.3.3 default true; false on shared slot -> S101PreferenceViolation
  bool route_check_enabled{true};         // §9.6-§9.8 cross-format single-route seam check
  bool ignore_s57_in_route_check{false};  // Audit defect flag -> CrossFormatAlertDropViolation
  double route_check_distance_nm{0.5};    // >= 0
  std::vector<DftBaseCell> cells;
  std::vector<DftUpdateRecord> updates;
  std::vector<DftRouteFeature> features;
  std::vector<DftWaypoint> waypoints;
};

struct DftInstalledCellState {
  std::string cell_id;
  DftEncFormat format{DftEncFormat::S101};
  std::string coverage_slot;
  DftCellStatus status{DftCellStatus::Active};
  int edtn{1};
  int initial_updn{0};
  int current_updn{0};
  int updates_applied{0};
  std::string uadt;
  std::string isdt;
  int max_display_scale{0};
};

struct DftRouteAlert {
  std::string feature_id;
  std::string source_cell_id;
  DftEncFormat source_format{DftEncFormat::S101};
  DftAlertCategory category{DftAlertCategory::NavigationalHazard};
  std::string label;
  int leg_index{0};
  double distance_nm{0.0};
};

struct DftValidationIssue {
  DftIssueSeverity severity{DftIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DualFuelTestingReport {
  DftVerdict verdict{DftVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int total_cell_count{0};
  int active_s101_count{0};
  int active_s57_count{0};
  int superseded_s57_count{0};
  int updates_applied_count{0};
  int route_leg_count{0};
  int s101_alert_count{0};
  int s57_alert_count{0};
  int suppressed_s57_alert_count{0};
  int seam_transition_count{0};
  std::vector<DftInstalledCellState> installed_cells;
  std::vector<DftRouteAlert> alerts;
  std::vector<DftValidationIssue> issues;
};

const char* dft_verdict_name(DftVerdict v);
const char* dft_enc_format_name(DftEncFormat f);
const char* dft_cell_status_name(DftCellStatus s);
const char* dft_alert_category_name(DftAlertCategory c);

bool is_valid_dft_yyyymmdd(std::string_view date_str);
DftScenario builtin_s164_dual_fuel_scenario();
DualFuelTestingReport evaluate_dual_fuel_testing(const DftScenario& scenario);
bool parse_dual_fuel_testing_ini(std::string_view text, DftScenario& out, std::string& error);
bool load_dual_fuel_testing_file(const std::string& path, DftScenario& out, std::string& error);
std::string format_dual_fuel_testing_summary(const DualFuelTestingReport& report);
```

---

## 3. 混合入库/顺序更新、S-101 优先与跨格式单航线规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 核心判定逻辑
1. **混合交换集入库（`§9.3.1 DualFuelSimple`）**：记录全部 S-101 与 S-57 基图及其 `EDTN`/`UPDN`/`UADT`/`ISDT` 与 `coverage_slot`。
2. **S-101 默认优先（`§9.3.3 DualFuelPreference`）**：若同一 `coverage_slot` 同时存在 S-101 与 S-57 图幅：
   - 当 `prefer_s101 == true` 时，S-101 标记为 `Active`，同槽位 S-57 标记为 `SupersededByS101`，并输出 `S57SupersededByS101` `Warning`；
   - 当 `prefer_s101 == false` 时，触发 `S101PreferenceViolation` `Invalid`。
3. **混合更新顺序应用（`§9.3.2 DualFuelSimpleUpdate`）**：按顺序应用 `updates`：
   - 目标 `cell_id` 不存在或格式不匹配 → `OrphanUpdateViolation` `Invalid`；
   - `update.edtn != current.edtn` 或 `update.updn != current.updn + 1` → `UpdateSequenceViolation` `Invalid`；
   - 合法更新递增 `current_updn` 并刷新 `uadt`/`isdt`；若本次存在更新集（`!updates.empty()`）而某活跃基图未收到任何更新，输出 `UnupdatedCellInMixedSet` `Warning`。
4. **跨格式单航线接缝核查（`§9.6–§9.8`）**：
   - 计算每个 `DftRouteFeature` 到各航段的最短距离（局部等距平面 NM 换算：`1° lat = 60.0 NM`，`1° lon = 60.0 * cos(mid_lat) NM`）；
   - 属于 `Active` 图幅且 `distance_nm <= route_check_distance_nm` 的要素触发 `DftRouteAlert`（标明 `source_format` 与 `source_cell_id`）；
   - 属于 `SupersededByS101` 图幅的要素**严禁重复报警**，计入 `suppressed_s57_alert_count`；
   - 航线沿航路点/航段中点从 `Active S101` 图幅过渡至 `Active S57` 图幅（或反之）时累加 `seam_transition_count` 并输出 `CrossFormatSeamTransition` `Warning`；
   - 若 `ignore_s57_in_route_check == true` 且活跃 S-57 图幅本应产生至少一条告警，触发 `CrossFormatAlertDropViolation` `Invalid`。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`cells` 为空、`route_check_distance_nm < 0` 或非有限，或 `route_check_enabled && waypoints.size() < 2`。
2. **`InvalidCellDefinition`**：`cell_id` 为空或重复、`coverage_slot` 为空、`edtn < 1`、`updn < 0`、`uadt`/`isdt` 非有效 `YYYYMMDD`、`max_display_scale <= 0` 或边界框/经纬度非法。
3. **`OrphanUpdateViolation`**：更新记录引用的 `cell_id` 未在基图集安装或 `format` 不一致。
4. **`UpdateSequenceViolation`**：更新记录 `edtn != current.edtn`、`updn != current.updn + 1` 或日期非法。
5. **`S101PreferenceViolation`**：共享 `coverage_slot` 同时存在 S-101 与 S-57 但 `prefer_s101 == false`。
6. **`InvalidRouteFeature`**：要素 `feature_id` 为空或重复、`cell_id` 未知，或要素/航路点坐标越界/NaN。
7. **`CrossFormatAlertDropViolation`**：`ignore_s57_in_route_check == true` 导致活跃 S-57 航段告警被静默丢弃。

### 3.3 冻结的三类 `Warning` 规则
1. **`S57SupersededByS101`（`Warning`）**：共享覆盖槽位中冗余 S-57 图幅已按 §9.3.3 被 S-101 取代。
2. **`CrossFormatSeamTransition`（`Warning`）**：单条规划航线跨越活跃 S-101 与 S-57 图幅接缝（提示驾驶台跨格式检查已连续生效）。
3. **`UnupdatedCellInMixedSet`（`Warning`）**：在混合更新交换集中存在未收到更新的活跃基图。

### 3.4 内置参考套件 `builtin_s164_dual_fuel_scenario`
内置 S-164 §9.3 + §9.6–§9.8 综合参考套件：基图含 `101AA00X0000.000`（S-101，slot `SLOT_OVERLAP`，EDTN 1 UPDN 0 ISDT 20190409）、`GB5X0000.000`（S-57，同 slot `SLOT_OVERLAP` 被取代）、`101AA00X01NE.000`（S-101，slot `SLOT_NE`，EDTN 1 UPDN 0 ISDT 20210406）、`GB5X01NW.000`（S-57，slot `SLOT_NW`，EDTN 1 UPDN 0 ISDT 20210406）；混合更新含 `101AA00X01NE.000`（UPDN 0→1）与 `GB5X01NW.000`（UPDN 0→1）；单航线跨越 `101AA00X01NE.000`（S-101）至 `GB5X01NW.000`（S-57），两侧均产生告警且已取代 S-57 零重复告警。

---

## 4. UTF-8 INI 配置格式（`parse_dual_fuel_testing_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[cell]`、`[update]`、`[feature]`、`[waypoint]`；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--dual-fuel-testing <path>`：加载并评估指定 UTF-8 INI 场景；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-dual-fuel-testing`：输出 `format_dual_fuel_testing_summary` 至 `stdout` 并退出 `0`（未传文件时默认评估内置 S-164 §9 参考套件；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Dual-Fuel Testing (S-164 §9.3 / §9.6–§9.8)`；
  - 快捷键：**`Ctrl+Alt+U`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_dual_fuel_testing` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口通过 **`Invoke-CTest`** 同步放开 `-R "^viewer_dual_fuel_testing$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_DUAL_FUEL_TESTING_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `df_default_off.png`（默认折叠态，顶栏零增宽）
    2. `df_day_panel.png`（Day 配色展开面板）
    3. `df_dusk_panel.png`（Dusk 配色展开面板）
    4. `df_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_dual_fuel_testing` 覆盖 §9.3.1 混合交换集加载、§9.3.2 混合顺序更新与 `UpdateSequenceViolation`/`OrphanUpdateViolation` 拦截、§9.3.3 S-101 优先与 `S101PreferenceViolation`、§9.6–§9.8 跨格式单航线双侧告警与 `CrossFormatAlertDropViolation`、3 类冻结 `Warning` 与 UTF-8 INI 解析/导出（临时文件用 `std::filesystem::temp_directory_path()`）；
2. 离屏 `viewer_dual_fuel_testing` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **171/171 Passed（0 失败）**，既有 169 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
