# `IHO-S164-SPECIAL-CONDITIONS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-SPECIAL-CONDITIONS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 6.1–6.4 — *Detection of Areas for which Special Conditions Exist***（`§6.1` `SpecialConditions`、`§6.2` `SpecialConditionsLS`、`§6.3` `SpecialConditionsMon`、`§6.4` `SpecialConditionsMonLS`；援引 **IHO S-98 C-12.9.7 & C-12.9.8**；覆盖 12 类 IMO/S-164 特殊条件区域、按类别逐项开关筛选、航段/本船前瞻走廊到多边形边界距离与相交判定、`0.1 NM` 阈值以及最大比例尺可用 ENC 自动优先）
- **基线提交**：`origin/main` = `3ee618a9bfb403199031a3657384ca4501866d63`（`IHO-S164-POLAR-REGIONS` 正式 Closed，CI #232 `52707092394` 双绿：Ubuntu 165/165、Windows 160/160）
- **输入 BRIEF**：`/workspace/research/iho-s164-special-conditions/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `largest_scale_hazards.*`/`alerts.*`/`polar_regions.*`/`invalid_features.*`/`wla_route.*` 覆盖航行危险物、告警、极地显示、非法要素与水位调整；
- 本刀作为完全独立的正交模块落地 **IHO S-164 §6.1–§6.4 12 类特殊条件区域检测与最大比例尺优先评估核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不在实时 S-101 海图画布上绘制特殊区域高亮叠加层）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/special_conditions.hpp`
  - `src/core/special_conditions.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_special_conditions.cpp` → CTest **`s164_special_conditions`**（原生；**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_special_conditions.cpp` → CTest **`viewer_special_conditions`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_special_conditions$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `largest_scale_hazards.*`、`alerts.*`、`polar_regions.*`、`invalid_features.*`、`geodetic_accuracy.*`、`wla_route.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 165 项 CTest 零回归**（Ubuntu 165 / Windows 160），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/special_conditions.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class ScIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ScVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class ScEvalMode : std::uint8_t {
  RoutePlanning = 1,   // S-164 §6.1 / §6.2
  RouteMonitoring = 2  // S-164 §6.3 / §6.4
};

// S-164 §6.1 All 12 IMO / S-164 special-condition area categories
enum class ScAreaCategory : std::uint8_t {
  TrafficSeparationZone = 0,
  InshoreTrafficZone = 1,
  RestrictedArea = 2,
  CautionArea = 3,
  OffshoreProductionArea = 4,
  AreaToBeAvoided = 5,
  MilitaryPracticeArea = 6,
  SeaplaneLandingArea = 7,
  SubmarineTransitLane = 8,
  AnchorageArea = 9,
  MarineFarmAquaculture = 10,
  PSSA = 11
};

inline constexpr std::uint32_t kScAllCategoriesMask = (1u << 12) - 1u;

inline constexpr std::uint32_t sc_category_bit(ScAreaCategory c) {
  return 1u << static_cast<std::uint8_t>(c);
}

struct ScPoint {
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScEncCell {
  std::string cell_id;        // Required non-empty, unique (e.g. "101AA00OVRVU.000", "101AA00ARSPC.000")
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  int max_display_scale{0};   // > 0 (smaller denominator = larger scale)
};

struct ScSpecialArea {
  std::string area_id;        // Required non-empty, unique
  std::string cell_id;        // Must resolve to a loaded ScEncCell
  ScAreaCategory category{ScAreaCategory::RestrictedArea};
  std::string name;
  std::vector<ScPoint> vertices; // Polygon ring (>= 3 vertices)
};

struct ScWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScOwnShipState {
  double lat_deg{0.0};
  double lon_deg{0.0};
  double cog_deg{0.0};
  double sog_kn{0.0};
  double lookahead_min{0.0};
  double lookahead_nm{0.0};   // Effective distance = max(lookahead_nm, sog_kn * lookahead_min / 60.0)
};

struct ScScenario {
  std::string scenario_name;
  ScEvalMode mode{ScEvalMode::RoutePlanning};
  std::string displayed_cell_id;
  int display_scale{350000};
  double threshold_nm{0.1};            // S-164 reference 0.1 NM (>= 0)
  std::uint32_t enabled_categories_mask{kScAllCategoriesMask}; // Per-category Mariner toggle
  bool restrict_to_display_cell{false}; // Audit defect flag -> DisplayScaleFallbackViolation
  std::vector<ScEncCell> cells;
  std::vector<ScSpecialArea> areas;
  std::vector<ScWaypoint> waypoints;   // Required >= 2 in RoutePlanning
  ScOwnShipState own_ship;             // Used in RouteMonitoring
};

struct ScIndication {
  std::string area_id;
  ScAreaCategory category{ScAreaCategory::RestrictedArea};
  std::string area_name;
  std::string source_cell_id;
  int source_cell_scale{0};
  int leg_index{0};
  double distance_nm{0.0};             // 0.0 when intersecting or inside polygon
  bool overrides_display_cell{false};  // source_cell_scale < display_scale
};

struct ScValidationIssue {
  ScIssueSeverity severity{ScIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SpecialConditionsReport {
  ScVerdict verdict{ScVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  ScEvalMode mode{ScEvalMode::RoutePlanning};
  std::string scenario_name;
  int cell_count{0};
  int area_count{0};
  int evaluated_leg_count{0};
  int indication_count{0};
  int suppressed_by_filter_count{0};
  int largest_scale_override_count{0};
  int superseded_overview_area_count{0};
  std::vector<ScIndication> indications;
  std::vector<ScValidationIssue> issues;
};

const char* sc_verdict_name(ScVerdict v);
const char* sc_eval_mode_name(ScEvalMode m);
const char* sc_area_category_name(ScAreaCategory c);
bool parse_sc_area_category(std::string_view name, ScAreaCategory& out);

// Resolves cell with smallest max_display_scale covering (lat_deg, lon_deg); -1 if none.
int resolve_sc_largest_scale_cell(const std::vector<ScEncCell>& cells,
                                  double lat_deg, double lon_deg);

ScScenario builtin_s164_special_conditions_scenario(ScEvalMode mode = ScEvalMode::RoutePlanning);
SpecialConditionsReport evaluate_special_conditions(const ScScenario& scenario);
bool parse_special_conditions_ini(std::string_view text, ScScenario& out, std::string& error);
bool load_special_conditions_file(const std::string& path, ScScenario& out, std::string& error);
std::string format_special_conditions_summary(const SpecialConditionsReport& report);
```

---

## 3. 几何距离、分类筛选、最大比例尺优先与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 距离、相交、按类筛选与最大比例尺权威规则
1. **航段到多边形距离（NM）**：
   - 若航段任一端点位于多边形内部（射线法），或航段与多边形任一边相交 → `distance_nm = 0.0`；
   - 否则计算航段与多边形各边之间的最短距离（局部等距平面 NM 换算：`1° lat = 60.0 NM`，`1° lon = 60.0 * cos(mid_lat) NM`）。
2. **最大比例尺权威解析（`§6.2` / `§6.4`）**：
   - 对每个 `ScSpecialArea` 取其顶点质心 `(centroid_lat, centroid_lon)` 调用 `resolve_sc_largest_scale_cell`；
   - 仅当 `area.cell_id` 等于覆盖该质心的最大比例尺图幅时，该区域才生效；若小比例尺总览图中的区域被更大比例尺详图取代，计入 `superseded_overview_area_count` 且不越权告警。
3. **按类别逐项开关（`§6.1`）**：
   - 当生效区域满足 `distance_nm <= threshold_nm` 时：
     - 若 `(enabled_categories_mask & sc_category_bit(area.category)) != 0` → 生成 `ScIndication`；
     - 否则不生成 `ScIndication`，计入 `suppressed_by_filter_count` 并产生 `SpecialConditionCategoryDisabled` `Warning`。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`cells` 为空、`display_scale <= 0`、`threshold_nm < 0` 或非有限；`RoutePlanning` 下 `waypoints.size() < 2`；`RouteMonitoring` 下 `sog_kn < 0` / `lookahead_min < 0` / `lookahead_nm < 0` 或有效前瞻距离 `<= 0`。
2. **`InvalidCellDefinition`**：`cell_id` 为空或重复、`max_display_scale <= 0`、经纬度越界或 `min_lat >= max_lat` / `min_lon >= max_lon`。
3. **`InvalidAreaDefinition`**：`area_id` 为空或重复、`cell_id` 未指向已加载图幅、`vertices.size() < 3`、或顶点经纬度越界/NaN。
4. **`InvalidCoordinates`**：航路点或本船坐标越界/NaN。
5. **`DisplayScaleFallbackViolation`**：`restrict_to_display_cell == true` 且存在本应由更大比例尺图幅检出的已启用特殊条件区域。

### 3.3 冻结的三类 `Warning` 规则
1. **`LargestScaleOverridesDisplayCell`（`Warning`）**：检出至少一条来自比当前显示比例尺更大比例尺海图的特殊区域提示。
2. **`SpecialConditionCategoryDisabled`（`Warning`）**：存在距离 `<= threshold_nm` 的特殊区域因 Mariner 关闭其类别开关而被显式抑制。
3. **`NoEncCoverageOnSegment`（`Warning`）**：航路点、航段中点或本船前瞻起点/终点落在所有已加载 ENC 图幅覆盖之外。

### 3.4 内置参考套件 `builtin_s164_special_conditions_scenario`
内置 S-164 §6 参考场景（`101AA00OVRVU.000` 1:350,000 + `101AA00ARSPC.000` 1:45,000，完整涵盖全部 12 类 `ScAreaCategory`，默认视口 `1:350,000`，`threshold_nm = 0.1`），支持 `RoutePlanning` 与 `RouteMonitoring` 双模式，默认全部类别开启时自动从 `1:45,000` 详图检出提示并忽略被取代的总览区域，总判为 `Warning`（`invalid_count == 0`）。

---

## 4. UTF-8 INI 配置格式（`parse_special_conditions_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]`（含可选 `enabled_categories = All` 或逗号分隔类别名）、`[own_ship]` 与可重复 `[cell]`、`[area]`（支持 `bbox = min_lat,min_lon,max_lat,max_lon` 快捷四顶点矩形或 `vertices = lat1,lon1;lat2,lon2;lat3,lon3...`）、`[waypoint]`；
- 未知节名、非法键值或无效类别/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--special-conditions <path>`：加载并评估指定 UTF-8 INI 场景；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-special-conditions`：输出 `format_special_conditions_summary` 至 `stdout` 并退出 `0`（未传文件时默认评估内置 S-164 §6 参考场景；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Special Conditions (S-164 §6.1–§6.4)`；
  - 快捷键：**`Ctrl+Alt+Z`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_special_conditions` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口通过 **`Invoke-CTest`** 同步放开 `-R "^viewer_special_conditions$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_SPECIAL_CONDITIONS_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `sc_default_off.png`（默认折叠态，顶栏零增宽）
    2. `sc_day_panel.png`（Day 配色展开面板）
    3. `sc_dusk_panel.png`（Dusk 配色展开面板）
    4. `sc_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_special_conditions` 覆盖全部 12 类特殊条件区域、逐类开关抑制、多边形内部/边界相交与 `0.1 NM` 阈值、Route Planning（§6.1/§6.2）与 Route Monitoring（§6.3/§6.4）双模式、最大比例尺 ENC 覆盖与总览取代、`DisplayScaleFallbackViolation` 负例、3 类冻结 `Warning` 与 INI 解析/导出（临时文件用 `std::filesystem::temp_directory_path()`）；
2. 离屏 `viewer_special_conditions` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **167/167 Passed（0 失败）**，既有 165 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
