# `IHO-S164-MODE-ORIENTATION-BARS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-MODE-ORIENTATION-BARS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 4.1–4.3**（`§4.1` `ModeOrientation1`–`3`、`NoDataAvailable`、`NonNorthUp`；`§4.2` `ScaleBar`；`§4.3` `LatitudeBar`；援引 **IHO S-98 Annex C C-4.2 / C-9.4 / C-10.4 / C-12.9.1 / C-12.9.2**）
- **基线提交**：`origin/main` = `86e8df5e91e94eba7d6860deaeb8343c877174f5`（`IHO-S164-WLA-DISPLAY-OPERATION` 正式 Closed，CI #242 `52759849119` 双绿：Ubuntu 183/183、Windows 178/178）
- **输入 BRIEF**：`/workspace/research/iho-s164-mode-orientation-bars/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读显示模式、定向、指北针、无 ENC 提示及比例尺条/纬度条判定模块，**严禁修改 `mm_to_px`、画布绘制、符号/线型绘制及任何已闭环模块**；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块：
  - `include/s100/mode_orientation_bars.hpp`
  - `src/core/mode_orientation_bars.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_mode_orientation_bars.cpp` → CTest **`s164_mode_orientation_bars`**（**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_mode_orientation_bars.cpp` → CTest **`viewer_mode_orientation_bars`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_mode_orientation_bars$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `wla_display_operation.*`、`scale_nav_purpose.*`、`overscale_nodata.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 183 项 CTest 零回归**（Ubuntu 183 / Windows 178），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/mode_orientation_bars.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class MobIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class MobVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

enum class MobOrientation : std::uint8_t {
  NorthUp = 1,
  CourseUp = 2,
  HeadUp = 3
};

enum class MobMotionMode : std::uint8_t {
  RelativeMotion = 1,
  TrueMotion = 2
};

enum class MobBarKind : std::uint8_t {
  None = 0,
  ScaleBar = 1,    // display_scale_den < 80000
  LatitudeBar = 2  // display_scale_den > 80000
};

struct MobCase {
  std::string case_id;          // Required non-empty, unique
  std::string case_name;        // ModeOrientation1..3, NoDataAvailable, NonNorthUp, ScaleBar, LatitudeBar
  MobOrientation orientation{MobOrientation::NorthUp};
  MobMotionMode motion_mode{MobMotionMode::TrueMotion};
  int display_scale_den{25000}; // > 0
  double own_lat_deg{0.0};
  double own_lon_deg{0.0};
  bool enc_available{true};
  bool no_enc_indication_shown{false};
  bool north_arrow_top_left{true};
  bool north_arrow_overlaps_bar{false};
  bool north_arrow_realigned_true_north{true};
  bool true_motion_auto_reset_supported{true};
  double true_motion_reset_margin_pct{20.0}; // > 0 when TrueMotion
  bool manual_area_adjust_supported{true};
  double turn_rate_deg_s{0.0};  // [0, 20] for NonNorthUp
  double reorient_hz{0.0};      // <= 2.0 Hz (0 = fixed)
  bool text_legible{true};
  MobBarKind observed_bar{MobBarKind::None}; // None => auto-resolved by scale
  double bar_left_margin_mm{3.0};            // Must be in [2.0, 4.0]
};

struct MobScenario {
  std::string scenario_name;
  std::vector<MobCase> cases;
};

struct MobCaseResult {
  std::string case_id;
  std::string case_name;
  MobOrientation orientation{MobOrientation::NorthUp};
  MobMotionMode motion_mode{MobMotionMode::TrueMotion};
  int display_scale_den{0};
  MobBarKind expected_bar{MobBarKind::ScaleBar};
  MobBarKind effective_bar{MobBarKind::ScaleBar};
  double bar_left_margin_mm{0.0};
  bool no_enc_warning{false};
  bool non_north_up{false};
  bool at_80k_boundary{false};
};

struct MobValidationIssue {
  MobIssueSeverity severity{MobIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct ModeOrientationBarsReport {
  MobVerdict verdict{MobVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int case_count{0};
  int scale_bar_count{0};
  int latitude_bar_count{0};
  int no_enc_case_count{0};
  int non_north_up_count{0};
  std::vector<MobCaseResult> results;
  std::vector<MobValidationIssue> issues;
};

const char* mob_verdict_name(MobVerdict v);
const char* mob_orientation_name(MobOrientation o);
const char* mob_motion_mode_name(MobMotionMode m);
const char* mob_bar_kind_name(MobBarKind b);

MobBarKind resolve_expected_mob_bar(int display_scale_den);
MobScenario builtin_s164_mode_orientation_bars_scenario();
ModeOrientationBarsReport evaluate_mode_orientation_bars(const MobScenario& scenario);
bool parse_mode_orientation_bars_ini(std::string_view text, MobScenario& out, std::string& error);
bool load_mode_orientation_bars_file(const std::string& path, MobScenario& out, std::string& error);
std::string format_mode_orientation_bars_summary(const ModeOrientationBarsReport& report);
```

---

## 3. 显示状态判定与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 判定规则
1. **指北针（`§4.1 ModeOrientation1`）**：必须在海图区左上角且不与比例尺条/纬度条重叠；非北向上（`CourseUp`/`HeadUp`）时必须重对齐真北。
2. **真运动与手动调整（`§4.1 ModeOrientation2`–`3`）**：真运动须支持按选定距离（`> 0`）自动重绘邻区；须支持手动调整海图显示区与本船位置。
3. **无 ENC 覆盖（`§4.1 NoDataAvailable`）**：`!enc_available` 时必须给出 `"No ENC available"` 提示。
4. **非北向上重定向（`§4.1 NonNorthUp`）**：`0 <= turn_rate_deg_s <= 20` 时，`reorient_hz <= 2.0`（`0` 为固定）且 `text_legible == true`。
5. **比例尺条 vs 纬度条（`§4.2` / `§4.3`）**：`display_scale_den < 80000` 须为 `ScaleBar`，`display_scale_den > 80000` 须为 `LatitudeBar`，`== 80000` 时 `ScaleBar` 或 `LatitudeBar` 均允许并触发 `ScaleThresholdBoundary80k` `Warning`；左边距须满足 `2.0 <= bar_left_margin_mm <= 4.0`。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`cases` 为空、`case_id` 为空或重复、`display_scale_den <= 0`、经纬度越界/NaN、负/NaN 转向率或重定向频率。
2. **`NorthArrowMissingOrOverlap`** / **`NorthArrowNotRealigned`**。
3. **`TrueMotionResetUnsupported`** / **`ManualAreaAdjustUnsupported`**。
4. **`MissingNoEncIndication`**。
5. **`NonNorthUpRateExceeded`** / **`NonNorthUpTextIllegible`**。
6. **`WrongBarForScale`** / **`BarMarginOutOfRange`**。

### 3.3 冻结的三类 `Warning` 规则
1. **`NoEncCoverageWarning`（`Warning`）**：无 ENC 覆盖区 `"No ENC available"` 提示激活。
2. **`NonNorthUpPresentationActive`（`Warning`）**：处于非北向上定向且指北针已重对齐真北。
3. **`ScaleThresholdBoundary80k`（`Warning`）**：显示比例尺恰好等于 `1:80,000` 边界。

### 3.4 内置参考套件
`builtin_s164_mode_orientation_bars_scenario()` 覆盖全部 7 项规范测试（`ModeOrientation1`–`3`、`NoDataAvailable` @ `32°27.88'S 061°20.66'E`、`NonNorthUp` @ `10 deg/s` / `1.5 Hz`、`ScaleBar` @ `1:25,000` / `3.0 mm`、`LatitudeBar` @ `1:300,000` / `3.0 mm`）外加一条 `1:80,000` 边界用例，确保 3 类冻结 `Warning` 均可见。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[case]`；
- 未知节名或非法字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--mode-orientation-bars <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-mode-orientation-bars`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Mode, Orientation & Bars (S-164 §4.1–§4.3)`；快捷键 **`Ctrl+Alt+2`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_mode_orientation_bars$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_MODE_ORIENTATION_BARS_OUT_DIR`** 导出 4 张 `1280×800` PNG：`mob_default_off.png`、`mob_day_panel.png`、`mob_dusk_panel.png`、`mob_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_mode_orientation_bars` 覆盖 §4.1–§4.3 全部 7 项规范用例、`1:80,000` 边界、全部负例、3 类冻结 `Warning` 与 UTF-8 INI（临时文件用 `std::filesystem::temp_directory_path()`）；
2. `viewer_mode_orientation_bars` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **185/185 Passed**，既有 183 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
