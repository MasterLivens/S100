# `IHO-S164-RADAR-OVERLAY-CHART1` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-RADAR-OVERLAY-CHART1`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 4.5 – Radar and Plotting Information**（`RadarOverlay`，lines 6655–6759；援引 **IHO S-98 Annex C C-9.2.2**）与 **Section 4.9.1 – ECDIS Chart 1**（`ChartOne`、`ChartOne2`，lines 7815–7868；援引 **S-52 18.2.2**）
- **基线提交**：`origin/main` = `04539642ff6f3c02ffb4aba798c68f2c566a1502`（`IHO-S164-FEATURE-INFO-PICK` 正式 Closed，CI #245 `52885311868` 双绿：Ubuntu 189/189、Windows 184/184）
- **输入 BRIEF**：`/workspace/research/iho-s164-radar-overlay-chart1/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，收官 S-164 第 4 章 §4.1–§4.9 100% 覆盖；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、雷达/符号/线型/图幅实际绘制及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/radar_overlay_chart1.hpp`
  - `src/core/radar_overlay_chart1.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_radar_overlay_chart1.cpp` → CTest **`s164_radar_overlay_chart1`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_radar_overlay_chart1.cpp` → CTest **`viewer_radar_overlay_chart1`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_radar_overlay_chart1$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、雷达/符号/线型绘制逻辑、`feature_info_pick.*`、`symbols_redraw_legend.*`、`mode_orientation_bars.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 189 项 CTest 零回归**（Ubuntu 189 / Windows 184），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/radar_overlay_chart1.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class RocIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class RocVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class RocRadarPriority : std::uint8_t { OverRadar = 1, UnderRadar = 2 };

struct RocRadarLayerCheck {
  std::string check_id;             // Unique non-empty ID
  std::string feature_name;         // e.g. "OwnShip", "SafetyContour", "DepthArea", "RadarTrackedTarget", "AisTarget"
  std::string palette{"Day"};       // "Day" / "Dusk"
  std::string profile{"Other"};     // "DisplayBase+Lights" / "Other+HighlightInfo+ShallowWaterDangers"
  double range_scale_nm{3.0};       // > 0
  RocRadarPriority expected_priority{RocRadarPriority::OverRadar};
  RocRadarPriority observed_priority{RocRadarPriority::OverRadar};
  bool is_tracked_or_ais_target{false}; // Tracked radar / AIS targets must render OverRadar when enabled
};

struct RocChartOneSetup {
  double safety_contour_m{10.0};    // Normative: 10.0
  double shallow_contour_m{5.0};    // Normative: 5.0
  double deep_contour_m{30.0};      // Normative: 30.0
  double safety_depth_m{8.0};       // Normative: 8.0
  std::string display_category{"Other"}; // Normative: "Other"
  bool all_text_groups{true};
  bool symbolized_boundaries{true};
  bool contour_labels{true};
  bool four_shades{true};
  bool unknown_objects{true};
};

struct RocChartOnePlotCheck {
  std::string check_id;             // Unique non-empty ID
  int plot_number{1};               // >= 1 (#1 -> 1:60,000; >=2 -> 1:14,000)
  int compilation_scale_den{60000}; // > 0
  bool simplified_point_symbols{false}; // true iff plot #11 or #13
  bool accuracy_selected{false};        // true required on plot #6
};

struct RocChartOneInterrogation {
  std::string check_id;             // Unique non-empty ID
  std::string symbol_name;          // Non-empty Chart 1 symbol identifier
  std::string preslib_description;  // Required non-empty Presentation Library description
};

struct RocScenario {
  std::string scenario_name;
  bool radar_image_overlay_enabled{true};  // false -> Warning (RadarOverlayDisabled)
  bool high_radar_echo_noise{false};       // true -> Warning (HighRadarEchoNoiseScenario)
  bool validate_chart_one{true};
  RocChartOneSetup chart_one_setup;
  std::vector<RocRadarLayerCheck> radar_checks;
  std::vector<RocChartOnePlotCheck> plot_checks;
  std::vector<RocChartOneInterrogation> interrogations;
};

struct RocValidationIssue {
  RocIssueSeverity severity{RocIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct RadarOverlayChart1Report {
  RocVerdict verdict{RocVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int radar_check_count{0};
  int plot_check_count{0};
  int interrogation_count{0};
  int plot_override_count{0};
  std::vector<RocValidationIssue> issues;
};

const char* roc_verdict_name(RocVerdict v);
const char* roc_radar_priority_name(RocRadarPriority p);
RocScenario builtin_s164_radar_overlay_chart1_scenario();
RadarOverlayChart1Report evaluate_radar_overlay_chart1(const RocScenario& scenario);
bool parse_radar_overlay_chart1_ini(std::string_view text, RocScenario& out, std::string& error);
bool load_radar_overlay_chart1_file(const std::string& path, RocScenario& out, std::string& error);
std::string format_radar_overlay_chart1_summary(const RadarOverlayChart1Report& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`radar_checks`、`plot_checks`、`interrogations` 均为空；或存在空/重复 `check_id`、空 `feature_name`/`symbol_name`、非正 `range_scale_nm` / `compilation_scale_den`、`plot_number < 1` 或 NaN 水深值。
2. **`RadarPriorityViolation`**（§4.5 `RadarOverlay`）：`radar_image_overlay_enabled == true` 时，`observed_priority != expected_priority`，或 `is_tracked_or_ais_target && observed_priority != RocRadarPriority::OverRadar`。
3. **`ChartOneSetupMismatch`**（§4.9.1 `ChartOne`）：`validate_chart_one == true` 时，基线参数偏离 `10.0 / 5.0 / 30.0 / 8.0`（容差 `1e-6`）、`display_category != "Other"`，或 `all_text_groups` / `symbolized_boundaries` / `contour_labels` / `four_shades` / `unknown_objects` 任一为 `false`。
4. **`ChartOnePlotScaleMismatch`**（§4.9.1 `ChartOne`）：`plot_number == 1 && compilation_scale_den != 60000`，或 `plot_number >= 2 && compilation_scale_den != 14000`。
5. **`ChartOnePlotSelectorMismatch`**（§4.9.1 `ChartOne`）：`#11` / `#13` 未启用 `simplified_point_symbols == true`；非 `#11`/`#13` 分图误启 `simplified_point_symbols == true`；或 `#6` 未启用 `accuracy_selected == true`。
6. **`ChartOneInterrogationInsufficient`**（§4.9.1 `ChartOne2`）：`validate_chart_one == true` 且 `interrogations.size() < 3`。
7. **`ChartOneMissingPreslibDescription`**（§4.9.1 `ChartOne2`）：任一被查询 Chart 1 符号的 `preslib_description` 为空。

### 3.2 冻结的三类 `Warning` 规则
1. **`RadarOverlayDisabled`（`Warning`）**：`radar_image_overlay_enabled == false`，雷达图像叠加关闭，Over/Under 雷达回波层级检查处于非激活态（§4.5）。
2. **`HighRadarEchoNoiseScenario`（`Warning`）**：`radar_image_overlay_enabled && high_radar_echo_noise`，高噪声雷达回波压力场景激活以验证 OverRadar 要素可读性（§4.5）。
3. **`ChartOnePlotOverrideActive`（`Warning`）**：分图 `#11` / `#13` 启用 `Simplified Point Symbols` 或分图 `#6` 启用 `Accuracy` 覆写（§4.9.1）。

### 3.3 内置参考套件
`builtin_s164_radar_overlay_chart1_scenario()` 覆盖 §4.5 与 §4.9.1：
- `RadarOverlay`（`101AA00X01NE` `3 NM`，Day & Dusk，`DisplayBase+Lights` 与 `Other+HighlightInfo+ShallowWaterDangers`，`high_radar_echo_noise = true`）：覆盖 `OverRadar`（OwnShip、SafetyContour、IsolatedDanger、Lights/Buoys、RadarTrackedTarget、AisTarget）与 `UnderRadar`（DepthArea、LandArea）；
- `ChartOne`：规范基线（`10 / 5 / 30 / 8 m` + `Other` 全项开启）与分图 `#1`（`1:60,000`）、`#6`（`1:14,000` + `Accuracy`）、`#11` / `#13`（`1:14,000` + `Simplified Point Symbols`）；
- `ChartOne2`：3 个 Chart 1 符号光标查询均返回非空表现库说明；
- 内置场景无 `Invalid`，可见 `HighRadarEchoNoiseScenario` 与 `ChartOnePlotOverrideActive`（`RadarOverlayDisabled` 与全部 7 类 `Invalid` 负例在 `s164_radar_overlay_chart1` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]`、`[chart_one_setup]` 与可重复 `[radar_check]`、`[plot_check]`、`[interrogation]`；
- 未知节名或非法枚举/布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--radar-overlay-chart1 <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-radar-overlay-chart1`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Radar Overlay & Chart 1 (S-164 §4.5, §4.9.1)`；快捷键 **`Ctrl+Alt+5`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_radar_overlay_chart1$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_RADAR_OVERLAY_CHART1_OUT_DIR`** 导出 4 张 `1280×800` PNG：`roc_default_off.png`、`roc_day_panel.png`、`roc_dusk_panel.png`、`roc_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_radar_overlay_chart1` 覆盖 §4.5 与 §4.9.1 全部正例与 7 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_radar_overlay_chart1` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **191/191 Passed**，既有 189 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
