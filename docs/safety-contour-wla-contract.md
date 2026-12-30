# `IHO-S164-SAFETY-CONTOUR-WLA` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-SAFETY-CONTOUR-WLA`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 7.2.1 — *Detection and Notification of Safety Contour – Water Level Adjustment***（`SafetyContourWLA`；援引 **IHO S-100 Part 9** 与 **IHO S-98 C-12.9.7**；覆盖 S-101 / S-102 / S-104 三种多产品覆盖区的水位调整安全等深线判定、WLA 区域边界标识与常驻模式提示校验）
- **基线提交**：`origin/main` = `00541aaa04e95ff532417d530d61e0d614816052`（`IHO-S164-DUAL-FUEL-TESTING` 正式 Closed，CI #235 `52721094642` 双绿：Ubuntu 171/171、Windows 166/166）
- **输入 BRIEF**：`/workspace/research/iho-s164-safety-contour-wla/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 已闭环的 `IHO-S100-WLA-ROUTE`（`wla_route.*`）、`IHO-S100-WATER-LEVEL-ADJUSTMENT`（`water_level_adjustment.*`）、`IHO-S100-ENHANCED-SAFETY-CONTOUR`（`enhanced_safety_contour.*`）及 `IHO-S164-SAFETY-CONTOUR-DETECTION`（`safety_contour_detection.*`）**均不得重开或修改**；
- 本刀作为完全独立的正交模块收口 **S-164 第 7 章最后一块 `§7.2.1 SafetyContourWLA`**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不改实时 S-102/S-104 画布渲染）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/safety_contour_wla.hpp`
  - `src/core/safety_contour_wla.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_safety_contour_wla.cpp` → CTest **`s164_safety_contour_wla`**（原生；**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_safety_contour_wla.cpp` → CTest **`viewer_safety_contour_wla`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_safety_contour_wla$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `wla_route.*`、`water_level_adjustment.*`、`enhanced_safety_contour.*`、`safety_contour_detection.*`、`dual_fuel_testing.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 171 项 CTest 零回归**（Ubuntu 171 / Windows 166），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/safety_contour_wla.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class ScwIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ScwVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class ScwCoverageRegime : std::uint8_t {
  S101Only = 1,
  S101PlusS102Only = 2,
  S101PlusS102PlusS104 = 3
};

struct ScwCoverageZone {
  std::string zone_id;          // Required non-empty, unique
  ScwCoverageRegime regime{ScwCoverageRegime::S101Only};
  double min_lat_deg{0.0};
  double max_lat_deg{0.0};
  double min_lon_deg{0.0};
  double max_lon_deg{0.0};
  std::vector<double> s101_discrete_contours_m; // Used by S101Only (e.g. {5, 10, 15, 20})
  double s104_water_level_m{0.0};               // Used by S101PlusS102PlusS104 (can be negative)
  std::string s104_valid_from;                  // YYYY-MM-DD (required for S101PlusS102PlusS104)
  std::string s104_valid_to;                    // YYYY-MM-DD (required for S101PlusS102PlusS104)
};

struct ScwDepthSample {
  std::string sample_id;        // Required non-empty, unique
  std::string zone_id;          // Must reference an existing ScwCoverageZone
  double lat_deg{0.0};
  double lon_deg{0.0};
  double charted_depth_m{0.0};  // Charted bathymetric depth in metres
};

struct ScwWaypoint {
  std::string name;
  double lat_deg{0.0};
  double lon_deg{0.0};
};

struct ScwScenario {
  std::string scenario_name;
  double user_safety_contour_m{11.4};         // S-164 §7.2.1 reference: 11.4 m
  double detection_distance_nm{0.1};          // S-164 §7.2.1 reference: 0.1 NM
  bool wla_enabled{true};
  bool wla_area_delimited{true};              // Required true when WLA is active
  bool permanent_wla_indication_shown{true};  // Required true when WLA is active
  bool force_expired_s104{false};             // Audit defect flag -> S104TimestampExpiredViolation
  std::string system_date{"2022-11-14"};      // YYYY-MM-DD
  std::vector<ScwCoverageZone> zones;
  std::vector<ScwDepthSample> samples;
  std::vector<ScwWaypoint> waypoints;         // Required >= 2
};

struct ScwZoneEvaluation {
  std::string zone_id;
  ScwCoverageRegime declared_regime{ScwCoverageRegime::S101Only};
  ScwCoverageRegime effective_regime{ScwCoverageRegime::S101Only};
  bool wla_applied{false};
  bool s104_window_valid{false};
  double effective_threshold_m{0.0}; // Effective safety contour threshold in metres
  double applied_water_level_m{0.0};
};

struct ScwCrossingAlert {
  std::string sample_id;
  std::string zone_id;
  ScwCoverageRegime effective_regime{ScwCoverageRegime::S101Only};
  int leg_index{0};
  double distance_nm{0.0};
  double charted_depth_m{0.0};
  double applied_water_level_m{0.0};
  double effective_depth_m{0.0};
  double effective_threshold_m{0.0};
  bool wla_applied{false};
};

struct ScwValidationIssue {
  ScwIssueSeverity severity{ScwIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SafetyContourWlaReport {
  ScwVerdict verdict{ScwVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  std::string system_date;
  double user_safety_contour_m{0.0};
  bool wla_enabled{false};
  int zone_count{0};
  int active_wla_zone_count{0};
  int fallback_zone_count{0};
  int evaluated_leg_count{0};
  int alert_count{0};
  int negative_wl_zone_count{0};
  std::vector<ScwZoneEvaluation> zone_evaluations;
  std::vector<ScwCrossingAlert> alerts;
  std::vector<ScwValidationIssue> issues;
};

const char* scw_verdict_name(ScwVerdict v);
const char* scw_coverage_regime_name(ScwCoverageRegime r);

bool is_valid_scw_iso_date(std::string_view date_str); // YYYY-MM-DD
double resolve_s101_discrete_safety_contour(const std::vector<double>& contours_m,
                                            double user_safety_contour_m);
ScwScenario builtin_s164_safety_contour_wla_scenario();
SafetyContourWlaReport evaluate_safety_contour_wla(const ScwScenario& scenario);
bool parse_safety_contour_wla_ini(std::string_view text, ScwScenario& out, std::string& error);
bool load_safety_contour_wla_file(const std::string& path, ScwScenario& out, std::string& error);
std::string format_safety_contour_wla_summary(const SafetyContourWlaReport& report);
```

---

## 3. 三覆盖区 WLA 判定与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 三覆盖区分级判定规则
1. **`S101Only`**：无 S-102/S-104 覆盖；`effective_threshold_m = resolve_s101_discrete_safety_contour(zone.s101_discrete_contours_m, user_safety_contour_m)`（精确或次深 `>= user_safety_contour_m`，无更深则取最深可用），`wla_applied = false`，`applied_water_level_m = 0.0`；航段距离 `<= detection_distance_nm` 且 `charted_depth_m < effective_threshold_m` 触发穿越告警。
2. **`S101PlusS102Only`**：按 S-102 连续水深精确比对 `effective_threshold_m = user_safety_contour_m`（如 `11.4 m`），`wla_applied = false`，`applied_water_level_m = 0.0`；航段距离 `<= detection_distance_nm` 且 `charted_depth_m < user_safety_contour_m` 触发穿越告警。
3. **`S101PlusS102PlusS104`**：校验 `system_date` 是否落在 `[s104_valid_from, s104_valid_to]` 闭区间内：
   - 当 `wla_enabled && s104_window_valid`：`effective_regime = S101PlusS102PlusS104`，`wla_applied = true`，`applied_water_level_m = zone.s104_water_level_m`，`effective_depth_m = charted_depth_m + applied_water_level_m`，当 `effective_depth_m < user_safety_contour_m` 且航段距离 `<= detection_distance_nm` 触发穿越告警；
   - 当 `wla_enabled && !s104_window_valid`：若 `force_expired_s104 == true`，触发 `S104TimestampExpiredViolation` `Invalid`；否则安全降级至 `S101PlusS102Only`（`wla_applied = false`，`applied_water_level_m = 0.0`）并计入 `fallback_zone_count`；
   - 当 `!wla_enabled`：不应用水位修正，降级按 `S101PlusS102Only` 评估。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`zones` 为空、`system_date` 非有效 `YYYY-MM-DD`、`user_safety_contour_m < 0` 或 `detection_distance_nm < 0` 或非有限、`waypoints.size() < 2`。
2. **`InvalidZoneDefinition`**：`zone_id` 为空或重复、bbox/坐标非法、`S101Only` 离散等深线表为空或含负数/NaN、`S101PlusS102PlusS104` 的 `s104_valid_from`/`s104_valid_to` 非有效 `YYYY-MM-DD` 或 `from > to` 或 `s104_water_level_m` 为 NaN。
3. **`InvalidSampleDefinition`**：`sample_id` 为空或重复、`zone_id` 未知、坐标或 `charted_depth_m` 非法/NaN，或航路点坐标非法/NaN。
4. **`WlaIndicationMissingViolation`**：`wla_enabled == true` 且存在至少一个活跃 `S101PlusS102PlusS104` 区域，但 `permanent_wla_indication_shown == false` 或 `wla_area_delimited == false`。
5. **`S104TimestampExpiredViolation`**：`wla_enabled == true` 且 `force_expired_s104 == true` 且存在 `S101PlusS102PlusS104` 区域其 S-104 时间窗未覆盖 `system_date`。

### 3.3 冻结的三类 `Warning` 规则
1. **`WlaActivePermanentIndication`（`Warning`）**：至少一个 `S101PlusS102PlusS104` 区域处于 WLA 激活态且已正确显示常驻提示与边界标识（驾驶台操作性提醒）。
2. **`PartialWlaCoverageFallback`（`Warning`）**：规划航线经过无 S-104（或无 S-102/S-104、或 S-104 过期降级）区域，已自动回退至 S-102-only 或 S-101 离散等深线。
3. **`NegativeWaterLevelShoaling`（`Warning`）**：活跃 S-104 区域存在负水位（`s104_water_level_m < 0.0`），可用水深低于海图基准面，存在浅化风险。

### 3.4 内置参考套件 `builtin_s164_safety_contour_wla_scenario`
内置 S-164 §7.2.1 三覆盖区参考场景：`user_safety_contour_m = 11.4`、`detection_distance_nm = 0.1`、`wla_enabled = true`、`system_date = "2022-11-14"`，依次穿越 `ZONE_S101_ONLY`（离散 `{5, 10, 15, 20}` → 次深 `15.0 m`）、`ZONE_S101_S102`（S-102 精确 `11.4 m`）与 `ZONE_S101_S102_S104`（S-104 有效窗 `2022-11-13..2022-11-15`，含负水位浅化示例），清晰区分三覆盖区的穿越判定结果。

---

## 4. UTF-8 INI 配置格式（`parse_safety_contour_wla_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[zone]`（`s101_contours = 5,10,15,20`）、`[sample]`、`[waypoint]`；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--safety-contour-wla <path>`：加载并评估指定 UTF-8 INI 场景；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-safety-contour-wla`：输出 `format_safety_contour_wla_summary` 至 `stdout` 并退出 `0`（未传文件时默认评估内置 S-164 §7.2.1 参考套件；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Safety Contour WLA (S-164 §7.2.1)`；
  - 快捷键：**`Ctrl+Alt+W`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_safety_contour_wla` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口通过 **`Invoke-CTest`** 同步放开 `-R "^viewer_safety_contour_wla$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_SAFETY_CONTOUR_WLA_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `scw_default_off.png`（默认折叠态，顶栏零增宽）
    2. `scw_day_panel.png`（Day 配色展开面板）
    3. `scw_dusk_panel.png`（Dusk 配色展开面板）
    4. `scw_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_safety_contour_wla` 覆盖 `S101Only`/`S101PlusS102Only`/`S101PlusS102PlusS104` 三覆盖区判定、S-101 次深离散回退、`11.4 m` 精确比对、`wla_enabled=false` 抑制、`WlaIndicationMissingViolation` 与 `S104TimestampExpiredViolation` 负例、3 类冻结 `Warning` 与 UTF-8 INI 解析/导出（临时文件用 `std::filesystem::temp_directory_path()`）；
2. 离屏 `viewer_safety_contour_wla` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **173/173 Passed（0 失败）**，既有 171 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
