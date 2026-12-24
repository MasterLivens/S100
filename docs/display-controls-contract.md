# `IHO-S100-DISPLAY-CONTROLS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-DISPLAY-CONTROLS`
- **规范依据**：IHO S-98 Ed 2.0.0 **§19.3.1–§19.3.5**（显示色表/对比度/亮度/辉度控制、校准位标注与一键复位、偏离校准位可见性告警、驾驶台 4 类光照 × 3 色表匹配与夜间误压暗 Day 色表高危拦截、R/G/B 各 `>= 256` 级亮度步阶能力）及 **§19.6.4**（`BLKADJ01` 黑电平调整符号双强制弹出触发、黑电平截止风险与 LCD 调节指引）
- **基线提交**：`origin/main` = `d9897165e0f8ef0f453b093e52af78187092a1f2`（`IHO-S100-MANUAL-UPDATES` 正式 Closed，CI #205 `51517993716` 双绿：Ubuntu 115/115、Windows 110/110）
- **输入 BRIEF**：`/workspace/research/iho-s100-display-controls/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/display_controls.hpp`
  - `src/core/display_controls.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_display_controls.cpp` → CTest **`s100_display_controls`**（原生）
  - `tests/test_viewer_display_controls.cpp` → CTest **`viewer_display_controls`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_display_controls$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** `security/`、全局 `mm_to_px`、符号/线型/海图绘制、`manual_update_catalogue.*`、`update_review.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`pick.*`、`sysdb.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 115 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不实现真实硬件 DDC/CI 背光控制、不修改操作系统屏幕亮度、不改动既有 `display_calibration.*`。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/display_controls.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class BridgeLighting : std::uint8_t {
  BrightSunlight = 1,
  GeneralDaylight = 2,
  Twilight = 3,
  NightDarkenedBridge = 4
};

enum class DisplayColourTable : std::uint8_t {
  Day = 1,
  Dusk = 2,
  Night = 3
};

enum class DisplayControlMode : std::uint8_t {
  SingleBrilliance = 1,       // LCD single mariner brilliance control
  ContrastAndBrightness = 2   // Separate contrast & brightness controls
};

enum class DisplayControlChannelKind : std::uint8_t {
  Brilliance = 1,
  Contrast = 2,
  Brightness = 3
};

enum class DisplayControlsVerdict : std::uint8_t {
  Pass = 1,
  PassWithWarning = 2,        // All hard gates pass, but uncalibrated_warning == true
  Fail = 3
};

struct DisplayControlChannelSpec {
  DisplayControlChannelKind kind{DisplayControlChannelKind::Brilliance};
  double current_pct{100.0};        // [0.0, 100.0]
  double calibrated_pct{100.0};     // [0.0, 100.0]
  bool calibration_mark_present{true};
  bool can_return_to_calibrated{true};
};

struct BlkadjEventSpec {
  bool control_adjusted{false};
  bool switched_to_night{false};
  bool blkadj_displayed{false};
  bool blkadj_callable_on_demand{true};
  bool inner_square_visible{true};
  bool inner_square_clearly_visible{false};
};

struct DisplayControlsScenario {
  std::string display_id;
  BridgeLighting lighting{BridgeLighting::BrightSunlight};
  DisplayColourTable colour_table{DisplayColourTable::Day};
  DisplayControlMode control_mode{DisplayControlMode::SingleBrilliance};
  int red_steps{256};
  int green_steps{256};
  int blue_steps{256};
  std::vector<DisplayControlChannelSpec> controls;
  BlkadjEventSpec blkadj;
};

struct DisplayControlChannelResult {
  DisplayControlChannelSpec spec;
  double delta_pct{0.0};            // current_pct - calibrated_pct
  bool is_uncalibrated{false};      // |delta_pct| > 1e-6
  bool infra_ok{true};              // calibration_mark_present && can_return_to_calibrated
};

struct DisplayControlsReport {
  std::string display_id;
  BridgeLighting lighting{BridgeLighting::BrightSunlight};
  DisplayColourTable colour_table{DisplayColourTable::Day};
  DisplayControlMode control_mode{DisplayControlMode::SingleBrilliance};
  int red_steps{0};
  int green_steps{0};
  int blue_steps{0};
  bool lighting_table_ok{false};
  bool improper_day_dimming_at_night{false};
  bool controls_infra_ok{false};
  bool uncalibrated_warning{false};
  std::string uncalibrated_warning_text;
  bool blkadj_required{false};
  bool blkadj_trigger_ok{false};
  bool blkadj_callable_on_demand{false};
  bool black_cutoff_risk{false};
  bool black_level_ok{false};
  std::string lcd_adjustment_guidance;
  bool rgb_capability_ok{false};
  bool overall_pass{false};         // True for Pass or PassWithWarning
  DisplayControlsVerdict verdict{DisplayControlsVerdict::Fail};
  std::vector<DisplayControlChannelResult> channel_results;
};

// Resets every control channel in scenario to its calibrated_pct (S-98 §19.3.2).
void reset_to_calibrated(DisplayControlsScenario* scenario);

// Evaluates S-98 §19.3.1–§19.3.5 & §19.6.4 display controls compliance.
bool evaluate_display_controls(const DisplayControlsScenario& scenario,
                               DisplayControlsReport* out,
                               std::string* error = nullptr);

// Zero-dependency UTF-8 INI loader for [display], [control], [blkadj].
bool parse_display_controls_spec_text(const std::string& text,
                                      DisplayControlsScenario* out,
                                      std::string* error = nullptr);
bool load_display_controls_spec_file(const std::filesystem::path& path,
                                     DisplayControlsScenario* out,
                                     std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-display-controls & CTest.
std::string format_display_controls_text(const DisplayControlsReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 驾驶台光照 × 色表匹配矩阵（§19.3.4）
- `BrightSunlight` → 仅 `Day`；
- `GeneralDaylight` → `Day` 或 `Dusk`；
- `Twilight` → 仅 `Dusk`；
- `NightDarkenedBridge` → 仅 `Night`；若色表为 `Day` 且存在任一通道下调（`current_pct < calibrated_pct - 1e-6`），额外置高危违规 `improper_day_dimming_at_night = true`。

### 3.2 校准基准位、复位能力与非校准告警（§19.3.2 & §19.3.3）
- 启用通道须与 `control_mode` 一致且非空（`SingleBrilliance` 需含 `Brilliance`；`ContrastAndBrightness` 需含 `Contrast` 与 `Brightness`）；
- 所有启用通道须满足 `calibration_mark_present == true && can_return_to_calibrated == true`，否则 `controls_infra_ok = false`；
- 任一通道 `|current_pct - calibrated_pct| > 1e-6` 时，置 `uncalibrated_warning = true` 并输出标准提示：`"Uncalibrated display settings may adversely affect visibility of chart information"`；
- `reset_to_calibrated` 将所有通道 `current_pct` 复位为 `calibrated_pct`（复位后重新评估 `uncalibrated_warning == false`）。

### 3.3 `BLKADJ01` 强制触发、黑电平截止与 LCD 调节指引（§19.3.4 & §19.6.4）
- `blkadj_required = (control_adjusted || switched_to_night)`；`blkadj_trigger_ok = (!blkadj_required || blkadj_displayed)`；
- `blkadj_callable_on_demand` 必须为 `true`；
- `black_cutoff_risk = !inner_square_visible`，`black_level_ok = inner_square_visible`；
- LCD 调节指引 3 分支：
  - `!inner_square_visible` → `"Turn up brilliance until inner square just appears (or switch colour table)"`；
  - `inner_square_clearly_visible` → `"Turn down until inner square disappears, then turn up until just visible"`；
  - `inner_square_visible && !inner_square_clearly_visible` → `"Black level properly set"`。

### 3.4 RGB 256 级步阶与综合裁决（§19.3.5）
- `rgb_capability_ok = (red_steps >= 256 && green_steps >= 256 && blue_steps >= 256)`；
- 硬门禁全通过条件：`hard_ok = lighting_table_ok && controls_infra_ok && blkadj_trigger_ok && blkadj_callable_on_demand && black_level_ok && rgb_capability_ok`；
- **冻结裁决语义**：
  - `!hard_ok` → `verdict = Fail`、`overall_pass = false`；
  - `hard_ok && uncalibrated_warning` → `verdict = PassWithWarning`、`overall_pass = true`（强制展示非校准告警）；
  - `hard_ok && !uncalibrated_warning` → `verdict = Pass`、`overall_pass = true`。

### 3.5 轻量 UTF-8 INI 语法（零外部依赖）
- `[display]`（必填）：`display_id`、`lighting`（`bright_sunlight`/`general_daylight`/`twilight`/`night_darkened_bridge`）、`colour_table`（`day`/`dusk`/`night`）、`control_mode`（`single_brilliance`/`contrast_and_brightness`）、`red_steps`、`green_steps`、`blue_steps`（均须 `> 0`）；
- `[control]`（至少 1 节）：`name`（`brilliance`/`contrast`/`brightness`）、`current_pct`（`0..100`）、`calibrated_pct`（`0..100`）、`calibration_mark_present`、`can_return_to_calibrated`；
- `[blkadj]`（可选，默认全安全值）：`control_adjusted`、`switched_to_night`、`blkadj_displayed`、`blkadj_callable_on_demand`、`inner_square_visible`、`inner_square_clearly_visible`。
- 缺失文件、非法枚举、越界百分比（`< 0` 或 `> 100`）、非正步阶或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--display-controls-spec <file>`：加载并评估场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-display-controls`：输出 `format_display_controls_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--display-controls-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Display Controls` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+L`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Controls Compliance Summary**：Lighting & Colour Table 匹配状态、Control Mode、Calibration Status（`Calibrated` / `Uncalibrated Warning`）、`BLKADJ01` Trigger & Black Level 状态、RGB Steps（`R/G/B >= 256`）与 Overall Verdict（`PASS`/`PASS_WITH_WARNING`/`FAIL`）；
  2. **Controls & Checks Table**：精简列宽展示各控制通道当前值/校准位/偏差及门禁项状态，零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#205 一次双绿经验）
- `Display Controls` 面板及其**全部子控件**必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_display_controls`
覆盖：
1. 全部 4 类驾驶台光照 × 3 色表匹配矩阵（含 `NightDarkenedBridge` + `Day` 压暗触发 `improper_day_dimming_at_night`）；
2. 校准位标注/复位能力缺失失败、偏离校准位触发 `PassWithWarning` + `uncalibrated_warning`、`reset_to_calibrated` 复位消除告警恢复 `Pass`；
3. `BLKADJ01` 调节触发/切 Night 触发未显示失败、不可按需调出失败、`inner_square_visible == false` 黑电平截止失败、LCD 3 种指引分支；
4. RGB 步阶 `256/256/256` 通过与任一通道 `255` 失败；
5. 畸形 INI 拒绝与 `format_display_controls_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_display_controls`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_display_controls$"`。
- CLI `--dump-display-controls` 退码 `0`，非法/缺失 `--display-controls-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_DISPLAY_CONTROLS_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `dc_default_off.png`：默认折叠基线（零回归）；
  2. `dc_day_panel.png`：Day 调色板展开 `Display Controls` 面板；
  3. `dc_dusk_panel.png`：Dusk 调色板展开 `Display Controls` 面板；
  4. `dc_night_panel.png`：Night 调色板展开 `Display Controls` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
