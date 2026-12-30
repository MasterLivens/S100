# `IHO-S164-SAFETY-CONTOUR-DETECTION` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-SAFETY-CONTOUR-DETECTION`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 7.1–7.3 — *Detection and Notification of the Safety Contour***（`§7.1` `SafetyContour`、`§7.2` `SafetyContourLS`、`SafetyContourMon` 与 `§7.3` `SafetyContourMonLS`；援引 **IHO S-98 C-12.9.7**；覆盖航线规划提示与航行监控告警、安全等深线精确/次深解析、`0/6/11/13/43 m` 参考档位及最大比例尺可用 ENC 自动优先）
- **基线提交**：`origin/main` = `1e92322d46b3dacd312efe940a7f38401186b7cc`（`IHO-S164-SPECIAL-CONDITIONS` 正式 Closed，CI `52711938046` 双绿：Ubuntu 167/167、Windows 162/162）
- **输入 BRIEF**：`/workspace/research/iho-s164-safety-contour-detection/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 已闭环的 `IHO-S101-SAFETY-CONTOUR`、`IHO-S100-ENHANCED-SAFETY-CONTOUR` 覆盖海图着色/显示侧，既有 WLA 模块覆盖水位调整，**均不得重开或修改**；
- 本刀作为完全独立的正交模块落地 **IHO S-164 §7.1–§7.3 航线规划与航行监控安全等深线穿越检测与通知判定核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不涉 `§7.2.1 SafetyContourWLA`，不改实时海图着色）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/safety_contour_detection.hpp`
  - `src/core/safety_contour_detection.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_safety_contour_detection.cpp` → CTest **`s164_safety_contour_detection`**（原生；**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_safety_contour_detection.cpp` → CTest **`viewer_safety_contour_detection`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_safety_contour_detection$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `enhanced_safety_contour.*`、`water_level_adjustment.*`、`wla_route.*`、`largest_scale_hazards.*`、`special_conditions.*`、`polar_regions.*`、`alerts.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 167 项 CTest 零回归**（Ubuntu 167 / Windows 162），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/safety_contour_detection.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class ScdIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ScdVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class ScdEvalMode : std::uint8_t {
  RoutePlanning = 1,   // S-164 §7.1 / §7.2 -> emits Indication
  RouteMonitoring = 2  // SafetyContourMon / §7.3 -> emits Alarm
};

enum class ScdNotificationKind : std::uint8_t {
  Indication = 1,
  Alarm = 2
};

struct ScdPoint {
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScdEncCell {
  std::string cell_id;        // Required non-empty, unique (e.g. "101AA00SAFCO.000", "101AA00OVRVU.000")
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  int max_display_scale{0};   // > 0 (smaller denominator = larger scale)
};

struct ScdContourLine {
  std::string contour_id;     // Required non-empty, unique
  std::string cell_id;        // Must resolve to a loaded ScdEncCell
  double depth_m{0.0};        // Contour depth value in metres (>= 0)
  std::vector<ScdPoint> points; // Polyline (>= 2 vertices)
};

struct ScdWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScdOwnShipState {
  double lat_deg{0.0};
  double lon_deg{0.0};
  double heading_deg{0.0};    // [0, 360)
  double sog_kn{0.0};         // >= 0
  double lookahead_min{0.0};  // >= 0
  double lookahead_nm{0.0};   // Effective distance = max(lookahead_nm, sog_kn * lookahead_min / 60.0)
};

struct ScdScenario {
  std::string scenario_name;
  ScdEvalMode mode{ScdEvalMode::RoutePlanning};
  std::string displayed_cell_id;
  int display_scale{350000};
  double safety_contour_m{11.0};        // Mariner-selected safety contour (>= 0; e.g. 0/6/11/13/43)
  double detection_distance_nm{0.1};    // S-164 §7.1 ref 0.1 NM, §7.2 ref 0.5 NM (>= 0)
  bool restrict_to_display_cell{false}; // Audit defect flag -> DisplayScaleFallbackViolation
  std::vector<ScdEncCell> cells;
  std::vector<ScdContourLine> contours;
  std::vector<ScdWaypoint> waypoints;   // Required >= 2 in RoutePlanning
  ScdOwnShipState own_ship;             // Used in RouteMonitoring
};

struct ScdNotification {
  ScdNotificationKind kind{ScdNotificationKind::Indication};
  std::string contour_id;
  std::string source_cell_id;
  int source_cell_scale{0};
  double selected_safety_contour_m{0.0};
  double effective_contour_m{0.0};      // Exact match or next deeper contour in cell
  int leg_index{0};
  double distance_nm{0.0};              // 0.0 when leg intersects contour
  bool crossed{false};                  // true iff distance_nm == 0.0
  bool overrides_display_cell{false};   // source_cell_scale < display_scale
};

struct ScdValidationIssue {
  ScdIssueSeverity severity{ScdIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SafetyContourDetectionReport {
  ScdVerdict verdict{ScdVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  ScdEvalMode mode{ScdEvalMode::RoutePlanning};
  std::string scenario_name;
  double selected_safety_contour_m{0.0};
  int cell_count{0};
  int contour_count{0};
  int evaluated_leg_count{0};
  int notification_count{0};
  int crossing_count{0};
  int largest_scale_override_count{0};
  int superseded_overview_contour_count{0};
  std::vector<ScdNotification> notifications;
  std::vector<ScdValidationIssue> issues;
};

const char* scd_verdict_name(ScdVerdict v);
const char* scd_eval_mode_name(ScdEvalMode m);
const char* scd_notification_kind_name(ScdNotificationKind k);

int resolve_scd_largest_scale_cell(const std::vector<ScdEncCell>& cells,
                                   double lat_deg, double lon_deg);
// Resolves effective contour depth in a cell: exact match, else next deeper contour
// (or deepest available if none deeper); sets exact_match accordingly.
bool resolve_effective_safety_contour_depth(const std::vector<ScdContourLine>& contours,
                                            std::string_view cell_id,
                                            double selected_safety_contour_m,
                                            double& effective_depth_m,
                                            bool& exact_match);

ScdScenario builtin_s164_safety_contour_scenario(ScdEvalMode mode = ScdEvalMode::RoutePlanning);
SafetyContourDetectionReport evaluate_safety_contour_detection(const ScdScenario& scenario);
bool parse_safety_contour_detection_ini(std::string_view text, ScdScenario& out, std::string& error);
bool load_safety_contour_detection_file(const std::string& path, ScdScenario& out, std::string& error);
std::string format_safety_contour_detection_summary(const SafetyContourDetectionReport& report);
```

---

## 3. 安全等深线解析、穿越检测、最大比例尺优先与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 安全等深线解析、穿越与最大比例尺权威规则
1. **图幅内有效安全等深线解析**：对每个权威图幅，若存在 `|depth_m - safety_contour_m| <= 1e-6` 的等深线则选用精确值；否则选用图幅内 `depth_m > safety_contour_m` 的**次深**等深线（若无更深等深线则回退到最深可用等深线），并触发 `SafetyContourValueNotInDataset` `Warning`。
2. **最大比例尺权威解析（`§7.2`, `§7.3`）**：对每条 `ScdContourLine` 取中点（顶点均值）调用 `resolve_scd_largest_scale_cell`；仅当 `contour.cell_id` 等于覆盖该位置的最大比例尺图幅且 `|contour.depth_m - effective_depth_m| <= 1e-6` 时才参与检测；被大比例尺详图覆盖取代的小比例尺总览等深线计入 `superseded_overview_contour_count`，不越权触发通知。
3. **航段 / 前瞻穿越与距离判定**：
   - 航段与等深线折线任一子段相交 → `distance_nm = 0.0`、`crossed = true`；
   - 否则计算最短距离（局部等距平面 NM 换算：`1° lat = 60.0 NM`，`1° lon = 60.0 * cos(mid_lat) NM`）；
   - `distance_nm <= detection_distance_nm` → 规划模式生成 `Indication`，监控模式生成 `Alarm`。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`cells` 为空、`display_scale <= 0`、`safety_contour_m < 0`、`detection_distance_nm < 0` 或非有限；`RoutePlanning` 下 `waypoints.size() < 2`；`RouteMonitoring` 下 `sog_kn < 0` / `lookahead_min < 0` / `lookahead_nm < 0` 或有效前瞻距离 `<= 0`。
2. **`InvalidCellDefinition`**：`cell_id` 为空或重复、`max_display_scale <= 0`、经纬度越界或 `min_lat >= max_lat` / `min_lon >= max_lon`。
3. **`InvalidContourDefinition`**：`contour_id` 为空或重复、`cell_id` 未指向已加载图幅、`depth_m < 0`、`points.size() < 2` 或顶点经纬度越界/NaN。
4. **`InvalidCoordinates`**：航路点或本船坐标越界/NaN。
5. **`DisplayScaleFallbackViolation`**：`restrict_to_display_cell == true` 且存在本应由更大比例尺图幅检出的安全等深线穿越/临近通知。

### 3.3 冻结的三类 `Warning` 规则
1. **`LargestScaleOverridesDisplayCell`（`Warning`）**：检出至少一条来自比当前显示比例尺更大比例尺海图的安全等深线通知。
2. **`NoEncCoverageOnSegment`（`Warning`）**：航路点、航段中点或本船前瞻起点/终点落在所有已加载 ENC 图幅覆盖之外。
3. **`SafetyContourValueNotInDataset`（`Warning`）**：所选 `safety_contour_m` 在权威图幅中无精确等深线，已按 S-52/S-98 规则自动回退至次深（或最深可用）等深线。

### 3.4 内置参考套件 `builtin_s164_safety_contour_scenario`
内置 S-164 §7.2 (`101AA00OVRVU.000` 1:350,000 + `101AA00ARSPC.000` 1:45,000，`WP11`/`WP24`/`WP25`/`WP26`，`11 m`，`0.5 NM`) 与 §7.3 (`101AA00OVRVU.000` + `101AA00SAFCO.000`，本船 `39°40.522'N, 105°05.654'W`，航向 `112°`) 参考场景，并含 `0/6/11/13/43 m` 多档位测试验证。

---

## 4. UTF-8 INI 配置格式（`parse_safety_contour_detection_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]`、`[own_ship]` 与可重复 `[cell]`、`[contour]`（`points = lat1,lon1;lat2,lon2;...`）、`[waypoint]`；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--safety-contour-detect <path>`：加载并评估指定 UTF-8 INI 场景；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-safety-contour-detect`：输出 `format_safety_contour_detection_summary` 至 `stdout` 并退出 `0`（未传文件时默认评估内置 S-164 §7.2 参考场景；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Safety Contour Detection (S-164 §7.1–§7.3)`；
  - 快捷键：**`Ctrl+Alt+T`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_safety_contour_detection` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口通过 **`Invoke-CTest`** 同步放开 `-R "^viewer_safety_contour_detection$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_SAFETY_CONTOUR_DETECT_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `scd_default_off.png`（默认折叠态，顶栏零增宽）
    2. `scd_day_panel.png`（Day 配色展开面板）
    3. `scd_dusk_panel.png`（Dusk 配色展开面板）
    4. `scd_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_safety_contour_detection` 覆盖 §7.1 `0/6/11/13/43 m` 多档位检测、次深等深线自动回退、§7.2 最大比例尺优先与总览取代、`SafetyContourMon` / §7.3 监控模式 `Alarm`、`DisplayScaleFallbackViolation` 负例、3 类冻结 `Warning` 与 INI 解析/导出（临时文件用 `std::filesystem::temp_directory_path()`）；
2. 离屏 `viewer_safety_contour_detection` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **169/169 Passed（0 失败）**，既有 167 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
