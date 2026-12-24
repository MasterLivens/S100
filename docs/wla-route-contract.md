# `IHO-S100-WLA-ROUTE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-WLA-ROUTE`
- **规范依据**：IHO S-98 Ed 2.0.0 Appendix D-2（WLA Option 3：航线联动水位调整，含 Planned/Monitored 单视口互斥、Monitored 计划时刻表偏离 Caution、`[ti-tu/2, ti+tu/2]` 走廊与 `ti`/`ti+1` 重叠取最浅安全值、`DEPWL` 边界与永久提示 `WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY`）与 Appendix D-3（S-101 水深替代 `valueOfSounding`/`depthRangeMinimumValue`、高度/净空按 `max(s104_wl)` 安全调整 `height`/`verticalClearanceValue`、高程基准校验 `"Incompatible vertical datums"`、Pick 溯源标注与图例高程基准合并）
- **基线提交**：`origin/main` = `c28243e08f350f854e8650d0dd39f4ce9afacd4f`（`IHO-S100-PICK-GOVERNANCE` 正式 Closed，CI #199 `51487391420` 双绿：Ubuntu 103/103、Windows 98/98）
- **输入 BRIEF**：`/workspace/research/iho-s100-wla-route/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/wla_route.hpp`
  - `src/core/wla_route.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_wla_route.cpp` → CTest **`s100_wla_route`**（原生）
  - `tests/test_viewer_wla_route.cpp` → CTest **`viewer_wla_route`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_wla_route$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** `security/`、全局 `mm_to_px`、符号/线型绘制、`water_level_adjustment.*`、`enhanced_safety_contour.*`、`pick_governance.*`、`data_limits.*`、`official_priority.*`、`imo_legend.*`、`alerts_route_check.*`、`pick.*`、`sysdb.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 103 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不实现画布交互式航路点编辑、实时 AIS 本船接入，不改动既有 `--sysdb` WLA Option 1/2 路径。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/wla_route.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class WlaRouteMode : std::uint8_t {
  Planned = 1,
  Monitored = 2
};

enum class MonitoredScheduleMode : std::uint8_t {
  PlannedSchedule = 1,
  OwnShipAdjusted = 2
};

enum class S101FeaturePrimitive : std::uint8_t {
  Point = 1,
  Curve = 2,
  Surface = 3
};

enum class S101AdjustedAttrKind : std::uint8_t {
  ValueOfSounding = 1,
  DepthRangeMinimumValue = 2,
  Height = 3,
  VerticalClearanceValue = 4
};

struct WlaRect {
  double min_x{0.0};
  double min_y{0.0};
  double max_x{0.0};
  double max_y{0.0};
};

struct RouteWaypointSpec {
  std::string id;
  double x{0.0};
  double y{0.0};
  double eta_minutes{0.0};               // Offset from scenario base UTC timestamp
};

struct WlaS102CellSpec {
  std::string id;
  WlaRect bounds;
  double depth_m{0.0};                   // Positive downwards
  std::string vertical_datum;
};

struct WlaS104RecordSpec {
  std::string id;
  WlaRect bounds;
  double time_minutes{0.0};              // Offset from scenario base UTC timestamp
  double water_level_m{0.0};             // Height above S-104 vertical datum
  std::string vertical_datum;
};

struct WlaS101FeatureSpec {
  std::string id;
  std::string name;
  S101FeaturePrimitive primitive{S101FeaturePrimitive::Point};
  WlaRect bounds;
  S101AdjustedAttrKind attr_kind{S101AdjustedAttrKind::ValueOfSounding};
  double original_value_m{0.0};
  std::string vertical_datum;
  bool partially_outside_s102{false};
  bool partially_outside_s104{false};
};

struct WlaRouteConfig {
  WlaRouteMode route_mode{WlaRouteMode::Planned};
  bool simultaneous_planned_and_monitored{false}; // Must be rejected if true
  MonitoredScheduleMode monitored_schedule{MonitoredScheduleMode::PlannedSchedule};
  double own_ship_schedule_delta_minutes{0.0};
  double off_schedule_tolerance_minutes{5.0};
  double check_area_half_width{0.0};     // a > 0
  double time_marker_interval_minutes{0.0}; // tu > 0
  std::string base_utc_iso;              // "YYYY-MM-DDTHH:MMZ"
  std::string s101_vertical_datum;
  std::string s102_vertical_datum;
  std::string s104_vertical_datum;
};

struct WlaRouteScenario {
  WlaRouteConfig config;
  std::vector<RouteWaypointSpec> waypoints;
  std::vector<WlaS102CellSpec> s102_cells;
  std::vector<WlaS104RecordSpec> s104_records;
  std::vector<WlaS101FeatureSpec> s101_features;
};

struct WlaAdjustedCellResult {
  std::string cell_id;
  double original_s102_depth_m{0.0};
  double applied_s104_min_wl_m{0.0};
  double adjusted_depth_m{0.0};
  std::size_t corridor_hit_count{0};
  bool overlap_shoaler_applied{false};
};

struct WlaS101FeatureAdjustment {
  std::string feature_id;
  std::string feature_name;
  S101FeaturePrimitive primitive{S101FeaturePrimitive::Point};
  S101AdjustedAttrKind attr_kind{S101AdjustedAttrKind::ValueOfSounding};
  double original_value_m{0.0};
  double adjusted_value_m{0.0};
  bool adjusted{false};
  bool used_s102_only{false};
  bool used_wla{false};
  bool datum_incompatible{false};
  std::string vertical_datum;
  std::string pick_provenance;           // e.g. "Value Of Sounding 12.3 m [S-102]" or "[WLA from ...]"
};

struct WlaRouteReport {
  bool valid{true};
  bool mutual_exclusion_violated{false};
  std::string validation_error;
  WlaRouteConfig config;
  std::string depwl_color_token{"DEPWL"};
  std::string permanent_wla_indication;  // "WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY"
  bool off_schedule_caution{false};
  std::string off_schedule_caution_text;
  bool incompatible_vertical_datums_notified{false};
  std::string incompatible_vertical_datums_text; // "Incompatible vertical datums"
  bool legend_datums_collapsed{false};
  std::string legend_vertical_datum_summary;
  std::size_t time_marker_count{0};
  std::size_t overlap_resolved_count{0};
  std::vector<WlaAdjustedCellResult> depwl_cells;
  std::vector<WlaS101FeatureAdjustment> s101_adjustments;
};

// Formats "HH:MM DD Mon YYYY" from base ISO "YYYY-MM-DDTHH:MMZ" + delta minutes.
std::optional<std::string> format_wla_timestamp(const std::string& base_utc_iso,
                                                double delta_minutes);

// Evaluates S-98 Appendix D-2 (WLA Option 3) and Appendix D-3 (S-101 adjustments).
WlaRouteReport evaluate_wla_route(const WlaRouteScenario& scenario);

// Zero-dependency UTF-8 INI loader for [route], [waypoint], [s102_cell], [s104_record], [s101_feature].
bool parse_wla_route_spec_text(const std::string& text,
                               WlaRouteScenario* out,
                               std::string* error = nullptr);
bool load_wla_route_spec_file(const std::filesystem::path& path,
                              WlaRouteScenario* out,
                              std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-wla-route & CTest.
std::string format_wla_route_text(const WlaRouteReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 WLA Option 3 航线联动与走廊重叠（S-98 Appendix D-2）
1. **单视口互斥**：若 `simultaneous_planned_and_monitored == true`，拒绝 WLA 处理（`valid = false`，`mutual_exclusion_violated = true`）。
2. **Monitored 航线时刻表与偏离 Caution**：
   - `route_mode == Monitored && monitored_schedule == PlannedSchedule` 且 `|own_ship_schedule_delta_minutes| > off_schedule_tolerance_minutes` 时，触发 `off_schedule_caution = true`（提示实际水位可能与 ECDIS 所应用水位存在差异）；
   - `route_mode == Monitored && monitored_schedule == OwnShipAdjusted` 时，将全部时间标尺整体平移 `own_ship_schedule_delta_minutes`，不触发偏离 Caution。
3. **时间标尺走廊与重叠最浅安全规则**：
   - 沿航段以步长 `tu` 生成时间标尺 `t0..tn`（覆盖首尾航路点 ETA），每个标尺 `ti` 对应 `[ti - tu/2, ti + tu/2]` 走廊段及半宽 `a`；
   - 对每个落入走廊 `ti` 距离 `<= a` 内的 S-102 格网单元，在 `[ti - tu/2, ti + tu/2]` 内选取与其相交的 S-104 记录中的**最浅（最小）**水位 `min(s104_wl)`，计算 `adjusted_depth = s102_depth + min(s104_wl)`；
   - 若同一 S-102 单元同时被相邻走廊 `ti` 与 `ti+1` 覆盖，**必须**取两者调整结果的**更浅（较小）值**，置 `overlap_shoaler_applied = true` 并计入 `overlap_resolved_count`；
   - 输出 `depwl_color_token = "DEPWL"` 与永久提示 `WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY`（月份采用首字母大写 3 字母缩写 `Jan`..`Dec`）。

### 3.2 S-101 要素水深替代与净空/高度安全调整（S-98 Appendix D-3）
1. **水深替代（`ValueOfSounding` / `DepthRangeMinimumValue`）**：
   - 支持 `Point`/`Curve`/`Surface`：仅 S-102 覆盖时取相交 S-102 最浅值（`partially_outside_s102` 时取 `min(original, shoalest_s102)`），Pick 溯源为 `<AttrName> <val> m [S-102]`；
   - S-102 + S-104 WLA 覆盖时取相交 WLA 调整后最浅水深（部分越界时取 `min(original, wla_adjusted)`），Pick 溯源为 `<AttrName> <val> m [WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY]`。
2. **高度与净空调整（`Height` / `VerticalClearanceValue`）**：
   - **高程基准校验**：要素 `vertical_datum` 与 S-104 `vertical_datum` 大小写不敏感严格匹配方可调整；不一致或缺失时跳过调整（`datum_incompatible = true`），并触发永久提示 `"Incompatible vertical datums"`；
   - **最大水位安全规则**：匹配时取相交选中 S-104 记录中的**最大（最高）**水位 `max(s104_wl)`，计算 `adjusted = original - max(s104_wl)`（最低、最安全净空）；部分越界时取 `min(original, adjusted)`；
   - Pick 溯源格式：`<AttrName> <val> m <VerticalDatum> [WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY]`。
3. **图例高程基准合并**：收集 S-101 / S-102 / S-104 活动高程基准；全部相同时合并为单一显示（`legend_datums_collapsed = true`），否则逐一列举。

### 3.3 轻量 UTF-8 INI 场景语法（零外部依赖）
- `[route]`（必填）：`mode`（`planned`/`monitored`）、`base_utc`（`YYYY-MM-DDTHH:MMZ`）、`half_width`（`> 0`）、`time_step_min`（`> 0`）、可选 `simultaneous_planned_and_monitored`、`monitored_schedule`（`planned`/`own_ship`）、`own_ship_delta_min`、`off_schedule_tolerance_min`、`s101_datum`/`s102_datum`/`s104_datum`；
- `[waypoint]`（至少 2 节）：`id`、`x`、`y`、`eta_min`；
- `[s102_cell]`（可多节）：`id`、`min_x`/`min_y`/`max_x`/`max_y`、`depth_m`、可选 `datum`；
- `[s104_record]`（可多节）：`id`、`min_x`/`min_y`/`max_x`/`max_y`、`time_min`、`water_level_m`、可选 `datum`；
- `[s101_feature]`（可多节）：`id`、`name`、`primitive`（`point`/`curve`/`surface`）、`min_x`/`min_y`/`max_x`/`max_y`、`attr`（`sounding`/`depth_min`/`height`/`clearance`）、`value_m`、可选 `datum`、`partial_s102`、`partial_s104`。
- 缺失文件、非法时间/数值、少于 2 个航路点或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--wla-route-spec <file>`：加载并评估场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-wla-route`：输出 `format_wla_route_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--wla-route-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `WLA Route & S-101` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+W`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Route WLA Summary**：航线模式、永久 WLA 提示（`WLA from ... to ...`）、`DEPWL` 单元数与重叠安全裁决数、偏离计划 Caution（若触发）、高程基准失配/合并图例摘要；
  2. **S-101 Adjusted Features Table**：精简列宽展示要素名、属性（`Sounding`/`DepthMin`/`Height`/`Clearance`）、原值 → 调整值、基准/状态与 Pick 溯源标签，零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#199 一次双绿经验）
- `WLA Route & S-101` 面板及其**全部子控件**必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_wla_route`
覆盖：
1. Option 3 Planned/Monitored 单视口互斥拒绝；
2. Monitored 计划时刻表偏离 Caution 触发 vs `OwnShipAdjusted` 平移无 Caution；
3. `[ti-tu/2, ti+tu/2]` 走廊与 `ti`/`ti+1` 重叠取最浅值安全规则及 `DEPWL` + 永久 WLA 时间窗提示；
4. S-101 水深替代（`Point`/`Curve`/`Surface`，S-102 单独 vs S-102+S-104 vs 部分越界 `min` 保护）与 `[S-102]`/`[WLA ...]` Pick 溯源；
5. S-101 高度与净空按 `max(s104_wl)` 安全调整、部分越界保护、高程基准不匹配 `"Incompatible vertical datums"` 永久提示与 Pick 溯源；
6. 图例高程基准相同合并 vs 不同枚举；
7. INI 合法/非法路径与 `format_wla_route_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_wla_route`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_wla_route$"`。
- CLI `--dump-wla-route` 退码 `0`，非法/缺失 `--wla-route-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_WLA_ROUTE_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `wlar_default_off.png`：默认折叠基线（零回归）；
  2. `wlar_day_panel.png`：Day 调色板展开 `WLA Route & S-101` 面板；
  3. `wlar_dusk_panel.png`：Dusk 调色板展开 `WLA Route & S-101` 面板；
  4. `wlar_night_panel.png`：Night 调色板展开 `WLA Route & S-101` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
