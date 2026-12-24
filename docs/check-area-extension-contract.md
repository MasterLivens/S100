# `IHO-S100-CHECK-AREA-EXT` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-CHECK-AREA-EXT`
- **规范依据**：IHO S-98 Ed 2.0.0 §12.10.6（航线规划 IMO MSC.530(106)/Rev.1 §11.3.8 与航线监控 §11.4.9 精度开关）、§12.10.7 & Table 3（S-101 `QualityOfBathymetricData` 显式 `horizontalPositionUncertainty` 与 CATZOC 默认值 `A1=5 / A2=20 / B=50 / C=500 / D=500 / U=500 m`）、§12.10.8（S-102 `QualityOfBathymetryCoverage` `uncertaintyFixed` 替代与缺失回退 S-101）、§12.10.9（S-102 + S-104 水平不确定度叠加）、Fig 9（扩展独有危险识别）与 Fig 10（原始未扩展检查区跨越区域边界精确分段切换）
- **基线提交**：`origin/main` = `a3e7fa774c77810b2a10b6c9f8f526391b1fbe74`（`IHO-S100-WLA-ROUTE` 正式 Closed，CI #200 `51495328122` 双绿：Ubuntu 105/105、Windows 100/100）
- **输入 BRIEF**：`/workspace/research/iho-s100-check-area-extension/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/check_area_extension.hpp`
  - `src/core/check_area_extension.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_check_area_extension.cpp` → CTest **`s100_check_area_extension`**（原生）
  - `tests/test_viewer_check_area_extension.cpp` → CTest **`viewer_check_area_extension`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_check_area_extension$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** `security/`、全局 `mm_to_px`、符号/线型绘制、`alerts.*`、`wla_route.*`、`water_level_adjustment.*`、`enhanced_safety_contour.*`、`pick_governance.*`、`data_limits.*`、`official_priority.*`、`imo_legend.*`、`pick.*`、`sysdb.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 105 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不修改既有 `alerts.cpp` 中的 `evaluate_route_alerts`，不实现画布交互式航线/多边形编辑或实时 AIS/GNSS 接入。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/check_area_extension.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class CheckAreaMode : std::uint8_t {
  RoutePlan = 1,     // IMO §11.3.8
  RouteMonitor = 2   // IMO §11.4.9
};

enum class DepthDataMode : std::uint8_t {
  S101Only = 1,
  S102Substituted = 2,
  S102AndS104Adjusted = 3
};

enum class CatzocCategory : std::uint8_t {
  A1 = 1,  // 5 m
  A2 = 2,  // 20 m
  B = 3,   // 50 m
  C = 4,   // 500 m
  D = 5,   // 500 m
  U = 6    // 500 m
};

enum class ExtensionSource : std::uint8_t {
  Disabled = 0,
  S101Table3 = 1,
  S101ExplicitHpu = 2,
  S102Qbc = 3,
  S101FallbackFromS102 = 4,
  S102QbcPlusS104 = 5,
  S101FallbackPlusS104 = 6
};

enum class HazardCheckStatus : std::uint8_t {
  Clear = 0,
  BaseHit = 1,
  ExtendedOnly = 2   // Caught only because of accuracy extension (S-98 Fig 9)
};

struct CheckAreaRect {
  double min_x_m{0.0};
  double min_y_m{0.0};
  double max_x_m{0.0};
  double max_y_m{0.0};
};

struct CheckAreaWaypoint {
  std::string id;
  double x_m{0.0};
  double y_m{0.0};
};

struct CheckAreaOwnShip {
  double x_m{0.0};
  double y_m{0.0};
  double course_deg{0.0};         // 0 = +Y (North), 90 = +X (East)
  double lookahead_distance_m{0.0}; // If <= 0, uses speed_mps * lookahead_time_s
  double speed_mps{0.0};
  double lookahead_time_s{0.0};
};

struct S101ZocZoneSpec {
  std::string id;
  CheckAreaRect bounds;
  CatzocCategory catzoc{CatzocCategory::U};
  std::optional<double> horizontal_position_uncertainty_m; // Explicit uncertaintyFixed >= 0
};

struct S102QbcZoneSpec {
  std::string id;
  CheckAreaRect bounds;
  std::optional<double> uncertainty_fixed_m; // Absent => fall back to S-101 (§12.10.8)
};

struct S104UncertaintyZoneSpec {
  std::string id;
  CheckAreaRect bounds;
  std::optional<double> uncertainty_fixed_m; // Additive when S102AndS104Adjusted (§12.10.9)
};

struct CheckAreaHazardSpec {
  std::string id;
  std::string name;
  double x_m{0.0};
  double y_m{0.0};
};

struct CheckAreaExtensionConfig {
  CheckAreaMode mode{CheckAreaMode::RoutePlan};
  DepthDataMode depth_data_mode{DepthDataMode::S101Only};
  bool take_accuracy_into_account{true};
  double base_distance_m{100.0};  // User-specified d_base > 0
};

struct CheckAreaExtensionScenario {
  CheckAreaExtensionConfig config;
  std::vector<CheckAreaWaypoint> waypoints; // Required (>=2) when RoutePlan
  CheckAreaOwnShip own_ship;                // Required when RouteMonitor
  std::vector<S101ZocZoneSpec> s101_zones;
  std::vector<S102QbcZoneSpec> s102_zones;
  std::vector<S104UncertaintyZoneSpec> s104_zones;
  std::vector<CheckAreaHazardSpec> hazards;
};

struct CheckAreaSegmentResult {
  std::size_t leg_index{0};
  double s_start_m{0.0};
  double s_end_m{0.0};
  double start_x_m{0.0};
  double start_y_m{0.0};
  double end_x_m{0.0};
  double end_y_m{0.0};
  ExtensionSource source{ExtensionSource::Disabled};
  std::string s101_zone_id;
  std::string s102_zone_id;
  std::string s104_zone_id;
  double s101_ext_m{0.0};
  double s102_ext_m{0.0};
  double s104_add_m{0.0};
  double total_extension_m{0.0};
  double effective_distance_m{0.0}; // base_distance_m + total_extension_m
};

struct CheckAreaHazardResult {
  std::string hazard_id;
  std::string hazard_name;
  double min_distance_m{0.0};
  std::size_t controlling_segment_index{0};
  double segment_effective_distance_m{0.0};
  bool in_base_check_area{false};
  bool in_extended_check_area{false};
  bool extended_only{false};
  HazardCheckStatus status{HazardCheckStatus::Clear};
};

struct CheckAreaExtensionReport {
  CheckAreaExtensionConfig config;
  std::vector<CheckAreaSegmentResult> segments;
  std::vector<CheckAreaHazardResult> hazards;
  std::size_t boundary_transition_count{0};
  double min_effective_distance_m{0.0};
  double max_effective_distance_m{0.0};
  std::size_t base_hit_count{0};
  std::size_t extended_only_hit_count{0};
  std::size_t s101_fallback_segment_count{0};
  std::size_t s104_additive_segment_count{0};
};

// S-98 Table 3 defaults: A1=5, A2=20, B=50, C=500, D=500, U=500.
double catzoc_table3_extension_m(CatzocCategory catzoc);

// Evaluates S-98 §12.10.6–§12.10.9 multi-product check-area extension, Fig 10 segmentation & Fig 9 hazards.
CheckAreaExtensionReport evaluate_check_area_extension(const CheckAreaExtensionScenario& scenario);

// Zero-dependency UTF-8 INI loader for [check_area], [waypoint], [own_ship], [s101_zoc], [s102_qbc], [s104_unc], [hazard].
bool parse_check_area_extension_spec_text(const std::string& text,
                                          CheckAreaExtensionScenario* out,
                                          std::string* error = nullptr);
bool load_check_area_extension_spec_file(const std::filesystem::path& path,
                                         CheckAreaExtensionScenario* out,
                                         std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-check-area-ext & CTest.
std::string format_check_area_extension_text(const CheckAreaExtensionReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 S-101 / S-102 / S-104 扩展值裁决（S-98 §12.10.6–§12.10.9）
1. **精度开关关闭**：`take_accuracy_into_account == false` → 所有分段 `total_extension_m = 0.0`、`effective_distance_m = base_distance_m`、`source = Disabled`。
2. **S-101 基准（§12.10.7 & Table 3）**：相交 S-101 `QualityOfBathymetricData` 区域有显式 `horizontal_position_uncertainty_m >= 0` 时采用显式值（`S101ExplicitHpu`），否则采用 Table 3 默认值（`A1=5`、`A2=20`、`B=50`、`C=500`、`D=500`、`U=500 m`，`S101Table3`）；若无 S-101 区域覆盖默认回落 `U = 500 m`；多区域重叠取保守最大值。
3. **S-102 替代与回退（§12.10.8）**：`DepthDataMode` 为 `S102Substituted` 或 `S102AndS104Adjusted` 时，若相交 S-102 `QualityOfBathymetryCoverage` 存在 `uncertainty_fixed_m >= 0` 则替代 S-101（`S102Qbc`）；若缺失则回退至 §12.10.7 S-101 值（`S101FallbackFromS102`，计入 `s101_fallback_segment_count`）。
4. **S-104 叠加（§12.10.9）**：`DepthDataMode == S102AndS104Adjusted` 且相交 S-104 区域存在 `uncertainty_fixed_m >= 0` 时，在 §12.10.8 结果上**相加** `s104_add_m`（`S102QbcPlusS104` 或 `S101FallbackPlusS104`，计入 `s104_additive_segment_count`）。

### 3.2 多区域边界精确分段（Fig 10）与扩展独有危险识别（Fig 9）
1. **Fig 10 精确分段**：
   - `RoutePlan` 按相邻 `[waypoint]` 构成折线航段；`RouteMonitor` 从 `[own_ship]` 沿 `course_deg` 生成长度 `lookahead_distance_m`（或 `speed_mps * lookahead_time_s`）的前视段；
   - 对每段中心线与所有 S-101 / S-102 / S-104 矩形区域的四条边精确求解参数交点 `t ∈ [0, 1]`，排序去重后按子段中点裁决，并合并相邻且 `(source, total_extension_m, s101_zone_id, s102_zone_id, s104_zone_id)` 相同的子段；
   - 相邻合并段之间凡 `total_extension_m` 或 `source` 发生变化，计入 `boundary_transition_count`。
2. **Fig 9 危险归因**：
   - 计算各 `[hazard]` 到每个合并段的欧氏最短距离 `dist_m`；
   - 存在段满足 `dist_m <= base_distance_m` → `BaseHit`；否则若存在段满足 `dist_m <= seg.effective_distance_m` → `ExtendedOnly`（`extended_only = true`）；否则 `Clear`。

### 3.3 轻量 UTF-8 INI 场景语法（零外部依赖）
- `[check_area]`（必填）：`mode`（`route_plan`/`route_monitor`）、`depth_mode`（`s101_only`/`s102_substituted`/`s102_s104_adjusted`）、`take_accuracy`（`true`/`false`）、`base_distance_m`（`> 0`）；
- `[waypoint]`（`route_plan` 时至少 2 节）：`id`、`x_m`、`y_m`；
- `[own_ship]`（`route_monitor` 时必填）：`x_m`、`y_m`、`course_deg`、`lookahead_distance_m`（或 `speed_mps` + `lookahead_time_s`）；
- `[s101_zoc]`：`id`、`min_x`/`min_y`/`max_x`/`max_y`、`catzoc`（`A1`/`A2`/`B`/`C`/`D`/`U` 或 `1..6`）、可选 `hpu_m`；
- `[s102_qbc]`：`id`、`min_x`/`min_y`/`max_x`/`max_y`、可选 `uncertainty_fixed_m`；
- `[s104_unc]`：`id`、`min_x`/`min_y`/`max_x`/`max_y`、可选 `uncertainty_fixed_m`；
- `[hazard]`：`id`、`name`、`x_m`、`y_m`。
- 缺失文件、非法枚举/负不确定度、`base_distance_m <= 0`、缺少航路点/本船或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--check-area-ext-spec <file>`：加载并评估场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-check-area-ext`：输出 `format_check_area_extension_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--check-area-ext-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Check Area Accuracy` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+E`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Check Area Summary**：模式（`RoutePlan`/`RouteMonitor`）、水深模式（`S-101 Only`/`S-102 Sub`/`S-102+S-104`）、精度开关、基准距离 `d_base`、有效范围 `min..max`、边界切换数、危险计数（`Base` vs `Extended-Only`）；
  2. **Zone Segments & Hazards Table**：精简列宽展示分段跨度/来源（`S101_T3`/`S101_HPU`/`S102_QBC`/`S101_FB`/`+S104`）、扩展明细（`base + ext = eff`）及危险状态（`BASE_HIT`/`EXT_ONLY`/`CLEAR`），零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#200 一次双绿经验）
- `Check Area Accuracy` 面板及其**全部子控件**必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_check_area_extension`
覆盖：
1. 精度开关关闭（`0 m` 扩展）；
2. S-101 Table 3 全部默认值（`A1=5, A2=20, B=50, C/D/U=500 m`，含 S-98 标准算例 `100 m + A2(20 m) = 120 m`）与显式 `horizontalPositionUncertainty` 覆盖；
3. S-102 `QualityOfBathymetryCoverage` 替代与缺失回退 S-101（§12.10.8）；
4. S-104 水平不确定度叠加（覆盖 S-102+S-104 与 S-101 回退+S-104 双分支，§12.10.9）；
5. `RoutePlan` 与 `RouteMonitor` 双模式、多区域边界精确分段切换（Fig 10）与扩展独有危险归因（Fig 9）；
6. INI 合法/非法解析路径与 `format_check_area_extension_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_check_area_extension`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_check_area_extension$"`。
- CLI `--dump-check-area-ext` 退码 `0`，非法/缺失 `--check-area-ext-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_CHECK_AREA_EXT_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `cae_default_off.png`：默认折叠基线（零回归）；
  2. `cae_day_panel.png`：Day 调色板展开 `Check Area Accuracy` 面板；
  3. `cae_dusk_panel.png`：Dusk 调色板展开 `Check Area Accuracy` 面板；
  4. `cae_night_panel.png`：Night 调色板展开 `Check Area Accuracy` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
