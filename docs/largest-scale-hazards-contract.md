# `IHO-S164-LARGEST-SCALE-HAZARDS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-LARGEST-SCALE-HAZARDS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 5.2（`NavigationalHazardsLS`）& Section 5.4（`NavigationalHazardsMonLS`）— *Navigational Hazards: Use of Largest Scale Available***（援引 **IHO S-98 C-12.9.7** 与 **IHO S-52 §10.5.9**；覆盖航线规划与航行监控双模式下逐点自动解析最大比例尺可用海图进行航行危险物检测，不受当前小比例尺总览显示视口遮蔽）
- **基线提交**：`origin/main` = `c685f1a9b37b7ecc79e94e14ace54ed7833d092a`（`IHO-S164-INVALID-FEATURES` 正式 Closed，CI `52693126633` 双平台真绿：Ubuntu 161/161、Windows 156/156 含 `Invoke-CTest`）
- **输入 BRIEF**：`/workspace/research/iho-s164-largest-scale-hazards/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `alerts.*`/`dataset_selection.*`/`scale_filter.*`/`wla_route.*` 覆盖实时告警、图幅选择、比例尺过滤与水位调整；
- 本刀作为完全独立的正交模块落地 **IHO S-164 §5.2 & §5.4 多比例尺最大可用海图航行危险物评估核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不改实时 S-101 航线绘制，不替换既有 `alerts.*` 运行时）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/largest_scale_hazards.hpp`
  - `src/core/largest_scale_hazards.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_largest_scale_hazards.cpp` → CTest **`s164_largest_scale_hazards`**（原生；**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_largest_scale_hazards.cpp` → CTest **`viewer_largest_scale_hazards`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_largest_scale_hazards$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `alerts.*`、`dataset_selection.*`、`scale_filter.*`、`wla_route.*`、`invalid_features.*`、`geodetic_accuracy.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 161 项 CTest 零回归**（Ubuntu 161 / Windows 156），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/largest_scale_hazards.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class LsIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class LsVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class LsEvalMode : std::uint8_t {
  RoutePlanning = 1,   // S-164 §5.2 NavigationalHazardsLS
  RouteMonitoring = 2  // S-164 §5.4 NavigationalHazardsMonLS
};

struct LsEncCell {
  std::string cell_id;        // Required non-empty, unique (e.g. "101AA00OVRVU.000")
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  int max_display_scale{0};   // Scale denominator > 0 (smaller = larger scale)
};

struct LsHazardFeature {
  std::string hazard_id;      // Required non-empty, unique
  std::string cell_id;        // Must resolve to a loaded LsEncCell
  std::string feature_class;  // e.g. "UnderwaterRock", "Wreck", "Obstruction", "Sounding"
  double lat_deg{0.0};        // [-90, 90]
  double lon_deg{0.0};        // [-180, 180]
  bool has_depth{true};
  double depth_m{0.0};        // When !has_depth, conservatively treated as shallower than safety contour
};

struct LsWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct LsOwnShipState {
  double lat_deg{0.0};
  double lon_deg{0.0};
  double cog_deg{0.0};        // Course over ground [0, 360)
  double sog_kn{0.0};         // Speed over ground >= 0
  double lookahead_min{0.0};  // >= 0
  double lookahead_nm{0.0};   // >= 0; effective distance = max(lookahead_nm, sog_kn * lookahead_min / 60.0)
};

struct LsScenario {
  std::string scenario_name;
  LsEvalMode mode{LsEvalMode::RoutePlanning};
  std::string displayed_cell_id;       // Currently displayed overview cell (e.g. 1:350,000)
  int display_scale{350000};           // Current viewport scale denominator (> 0)
  double corridor_nm{0.5};             // Half-width in NM (>= 0; S-164 ref 0.5 NM)
  double safety_contour_m{30.0};       // Safety contour in metres (>= 0; S-164 ref 30 m)
  double safety_depth_m{30.0};         // Safety depth in metres (>= 0; S-164 ref 30 m)
  bool restrict_to_display_cell{false}; // Audit defect flag: true triggers DisplayScaleFallbackViolation
  std::vector<LsEncCell> cells;
  std::vector<LsHazardFeature> hazards;
  std::vector<LsWaypoint> waypoints;   // Required >= 2 in RoutePlanning
  LsOwnShipState own_ship;             // Used in RouteMonitoring
};

struct LsHazardAlert {
  std::string hazard_id;
  std::string source_cell_id;
  int source_cell_scale{0};
  std::string feature_class;
  int leg_index{0};                    // 0-based leg index (0 for Monitoring look-ahead)
  double distance_to_leg_nm{0.0};
  bool has_depth{true};
  double depth_m{0.0};
  bool overrides_display_cell{false};  // source_cell_scale < display_scale
};

struct LsValidationIssue {
  LsIssueSeverity severity{LsIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct LargestScaleHazardsReport {
  LsVerdict verdict{LsVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  LsEvalMode mode{LsEvalMode::RoutePlanning};
  std::string scenario_name;
  int cell_count{0};
  int hazard_count{0};
  int evaluated_leg_count{0};
  int alert_count{0};
  int largest_scale_override_count{0};
  int superseded_overview_hazard_count{0};
  std::vector<LsHazardAlert> alerts;
  std::vector<LsValidationIssue> issues;
};

const char* ls_verdict_name(LsVerdict v);
const char* ls_eval_mode_name(LsEvalMode m);

// Resolves the cell with the smallest max_display_scale covering (lat_deg, lon_deg);
// returns -1 if no cell covers the point.
int resolve_largest_scale_cell(const std::vector<LsEncCell>& cells,
                               double lat_deg, double lon_deg);

LsScenario builtin_s164_largest_scale_scenario(LsEvalMode mode = LsEvalMode::RoutePlanning);
LargestScaleHazardsReport evaluate_largest_scale_hazards(const LsScenario& scenario);
bool parse_largest_scale_hazards_ini(std::string_view text, LsScenario& out, std::string& error);
bool load_largest_scale_hazards_file(const std::string& path, LsScenario& out, std::string& error);
std::string format_largest_scale_hazards_summary(const LargestScaleHazardsReport& report);
```

---

## 3. 确定性多比例尺选择与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 逐点最大比例尺解析与危险物判定
1. **最大比例尺选择**：对任意点 `(lat, lon)`，在所有满足 `min_lat <= lat <= max_lat && min_lon <= lon <= max_lon` 的 `LsEncCell` 中，选取 `max_display_scale` **分母最小**（即比例尺最大）的图幅；若并列则按 `cell_id` 字典序确定性选取。
2. **权威图幅取代小比例尺总览**：仅当危险物所属 `hazard.cell_id` 等于该危险物坐标处 `resolve_largest_scale_cell(...)` 解析出的最大比例尺图幅时，该危险物才生效参与走廊告警；若某总览图中的危险物已被更大比例尺图幅覆盖取代，计入 `superseded_overview_hazard_count` 且**不**越权触发告警。
3. **航段 / 前瞻走廊距离与安全等深线判定**：
   - **航线规划（`RoutePlanning`）**：遍历相邻航路点 `waypoints[i] -> waypoints[i+1]`；
   - **航行监控（`RouteMonitoring`）**：沿 `own_ship.cog_deg` 投射长度为 `max(lookahead_nm, sog_kn * lookahead_min / 60.0)` 的单段前瞻走廊；
   - 点到航段最短距离 `<= corridor_nm` 且（`!has_depth || depth_m < safety_contour_m`）→ 生成 `LsHazardAlert`，并标记 `overrides_display_cell = (source_cell_scale < scenario.display_scale)`。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`cells` 为空、`display_scale <= 0`、`corridor_nm < 0`、`safety_contour_m < 0`、`safety_depth_m < 0`，或任一数值为 NaN/Inf；`RoutePlanning` 下 `waypoints.size() < 2`；`RouteMonitoring` 下 `sog_kn < 0` / `lookahead_min < 0` / `lookahead_nm < 0` 或有效前瞻距离 `<= 0`。
2. **`InvalidCellDefinition`**：`cell_id` 为空或重复、`max_display_scale <= 0`、经纬度越界或 `min_lat >= max_lat` / `min_lon >= max_lon`。
3. **`InvalidHazardDefinition`**：`hazard_id` 为空或重复、`cell_id` 未指向已加载图幅、或经纬度越界/NaN。
4. **`InvalidCoordinates`**：航路点或本船坐标越界/NaN。
5. **`DisplayScaleFallbackViolation`**：`restrict_to_display_cell == true` 且场景中存在本应由更大比例尺图幅检出的走廊危险物（审计规则：验证系统不得被当前小比例尺显示视口遮蔽）。

### 3.3 冻结的三类 `Warning` 规则
1. **`LargestScaleOverridesDisplayCell`（`Warning`）**：检出至少一条来自比当前显示比例尺更大比例尺海图的危险物告警（预期运行提示）。
2. **`NoEncCoverageOnSegment`（`Warning`）**：任一航路点、航段中点或本船前瞻起点/终点落在所有已加载 ENC 图幅覆盖之外。
3. **`UnknownDepthHazard`（`Warning`）**：走廊内存在 `!has_depth` 的未知水深危险物并按保守原则告警。

### 3.4 内置参考套件 `builtin_s164_largest_scale_scenario`
内置 S-164 §5.2 (`101AA00OVRVU.000` 1:350,000 + `101AA00NAVHZ.000` 1:45,000，`WP1`..`WP8`，`0.5 NM` 走廊，`30 m` 安全等深线) 与 §5.4 (`RouteMonitoring` 本船前瞻走廊) 参考场景，默认视口停留在 `1:350,000` 总览图，自动从 `1:45,000` 详图检出危险物并忽略被取代的总览图旧点，总判为 `Warning`（`invalid_count == 0`）。

---

## 4. UTF-8 INI 配置格式（`parse_largest_scale_hazards_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]`、`[own_ship]` 与可重复 `[cell]`、`[hazard]`、`[waypoint]`；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--largest-scale-hazards <path>`：加载并评估指定 UTF-8 INI 场景；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-largest-scale-hazards`：输出 `format_largest_scale_hazards_summary` 至 `stdout` 并退出 `0`（未传 `--largest-scale-hazards` 时默认评估内置 S-164 §5.2 参考场景；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Largest-Scale Hazards (S-164 §5.2/§5.4)`；
  - 快捷键：**`Ctrl+Alt+L`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_largest_scale_hazards` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口通过 **`Invoke-CTest`** 同步放开 `-R "^viewer_largest_scale_hazards$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_LARGEST_SCALE_HAZARDS_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `ls_default_off.png`（默认折叠态，顶栏零增宽）
    2. `ls_day_panel.png`（Day 配色展开面板）
    3. `ls_dusk_panel.png`（Dusk 配色展开面板）
    4. `ls_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_largest_scale_hazards` 覆盖逐点最大比例尺图幅解析、小比例尺总览被大比例尺详图取代、Route Planning（§5.2）与 Route Monitoring（§5.4）双模式、`DisplayScaleFallbackViolation` 负例、3 类冻结 `Warning`、INI 解析/导出（临时文件用 `std::filesystem::temp_directory_path()`）；
2. 离屏 `viewer_largest_scale_hazards` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **163/163 Passed（0 失败）**，既有 161 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
