# `IHO-S164-SAFETY-CONTOUR-DISPLAY` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-SAFETY-CONTOUR-DISPLAY`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.3.4 — *Safety contour***（`SafetyContourDisplay1` 出厂默认 `30 m`、`SafetyContourDisplay2` 次深等深线、`SafetyContourDisplay3` 不安全水域孤立危险物、`SafetyContourDisplay4` 四色水深；援引 **IHO S-98 C-7.2.5**）
- **基线提交**：`origin/main` = `98904fa2dcbf4e63ebf64b27bbf2ef916e16714a`（`IHO-S164-MARINER-SELECTIONS` 正式 Closed，CI #237 `52730774801` 双绿：Ubuntu 175/175、Windows 170/170）
- **输入 BRIEF**：`/workspace/research/iho-s164-safety-contour-display/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀只判定**哪条等深线应当作为显示的安全等深线**，以及四色水深的浅水/深水等深线与不安全水域孤立危险物是否应显示；**严禁修改任何符号或线型绘制逻辑**。
- 已闭环的 `IHO-S101-SAFETY-CONTOUR`、`IHO-S100-ENHANCED-SAFETY-CONTOUR`、`IHO-S164-SAFETY-CONTOUR-DETECTION`、`IHO-S164-SAFETY-CONTOUR-WLA`、`IHO-S164-MARINER-SELECTIONS` 与 `IHO-S100-DATE-DEPENDENT`（§3.3.3）**均不得重开或修改**。
- 纯 C++17、零 Qt、零外部依赖、零网络 I/O。§3.4 用户选择安全等深线与 S-102/S-104 不在本刀范围。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块：
  - `include/s100/safety_contour_display.hpp`
  - `src/core/safety_contour_display.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_safety_contour_display.cpp` → CTest **`s164_safety_contour_display`**（**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_safety_contour_display.cpp` → CTest **`viewer_safety_contour_display`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_safety_contour_display$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `enhanced_safety_contour.*`、`safety_contour_detection.*`、`safety_contour_wla.*`、`mariner_selections.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 175 项 CTest 零回归**（Ubuntu 175 / Windows 170），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/safety_contour_display.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class ScdpIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class ScdpVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct ScdpCell {
  std::string cell_id;                 // Required non-empty, unique
  std::vector<double> contours_m;      // Available depth contours, each >= 0 and finite
};

struct ScdpIsolatedDanger {
  std::string danger_id;               // Required non-empty, unique
  std::string cell_id;                 // Must reference a loaded cell
  double depth_m{0.0};                 // Finite
  bool in_unsafe_water{false};         // True when enclosed by the displayed safety contour on the unsafe side
};

struct ScdpCase {
  std::string case_name;               // SafetyContourDisplay1..4
  std::string cell_id;
  bool safety_contour_set{true};       // false => factory default 30 m
  double selected_safety_contour_m{30.0};
  bool shallow_water_dangers{false};
  bool four_shades{false};
  bool four_shades_supported{true};
  int display_scale{52000};            // > 0
  std::string display_category{"Display Base"};
  // Optional observed values. Unset sentinel: observed_displayed_contour_m < 0 means "not supplied".
  double observed_displayed_contour_m{-1.0};
  bool observed_isolated_dangers_shown{false};
  bool observed_isolated_dangers_supplied{false};
};

struct ScdpScenario {
  std::string scenario_name;
  std::vector<ScdpCell> cells;
  std::vector<ScdpIsolatedDanger> dangers;
  std::vector<ScdpCase> cases;
};

struct ScdpCaseResult {
  std::string case_name;
  std::string cell_id;
  bool used_default_30m{false};
  double selected_safety_contour_m{0.0};
  double displayed_safety_contour_m{0.0};
  bool exact_match{false};
  bool next_deeper{false};
  bool four_shades_applied{false};
  double shallow_contour_m{0.0};
  double deep_contour_m{0.0};
  int isolated_danger_count{0};
  bool isolated_dangers_displayed{false};
};

struct ScdpValidationIssue {
  ScdpIssueSeverity severity{ScdpIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SafetyContourDisplayReport {
  ScdpVerdict verdict{ScdpVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int case_count{0};
  int default_30m_count{0};
  int next_deeper_count{0};
  int isolated_danger_display_count{0};
  int four_shades_count{0};
  std::vector<ScdpCaseResult> results;
  std::vector<ScdpValidationIssue> issues;
};

const char* scdp_verdict_name(ScdpVerdict v);
bool resolve_displayed_safety_contour(const std::vector<double>& contours_m,
                                      double selected_m,
                                      double& displayed_m,
                                      bool& exact_match);
ScdpScenario builtin_s164_safety_contour_display_scenario();
SafetyContourDisplayReport evaluate_safety_contour_display(const ScdpScenario& scenario);
bool parse_safety_contour_display_ini(std::string_view text, ScdpScenario& out, std::string& error);
bool load_safety_contour_display_file(const std::string& path, ScdpScenario& out, std::string& error);
std::string format_safety_contour_display_summary(const SafetyContourDisplayReport& report);
```

---

## 3. 显示安全等深线解析与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 解析规则
1. **出厂默认（`SafetyContourDisplay1`）**：`safety_contour_set == false` 时，所选安全等深线取 **`30 m`**。`101AA00X0000.000` 含 `30 m` 等深线，显示安全等深线为 `30 m`。
2. **精确或次深（`SafetyContourDisplay2`）**：若图幅等深线表中存在与所选值相差 `<= 1e-6` 的等深线，显示该精确等深线；否则显示**严格更深**的下一条等深线。所选 `15 m` 时，仅 `101AA00X01SE.000` 显示 `15 m`，其余图幅显示 `20 m`。
3. **孤立危险物（`SafetyContourDisplay3`）**：`shallow_water_dangers == true` 时，位于显示安全等深线所围不安全水域内的孤立危险物应显示。参考设置分别为 `5 m` 与 `10 m`。
4. **四色水深（`SafetyContourDisplay4`）**：仅当 `four_shades && four_shades_supported`。浅水等深线为显示安全等深线的**上一条更浅**可用等深线，深水等深线为**下一条更深**可用等深线。大比例尺图幅等深线 `0, 2, 5, 10, 20 m`：
   - 显示安全等深线 `5 m` → 浅水 `2 m`、深水 `10 m`；
   - 显示安全等深线 `10 m` → 浅水 `5 m`、深水 `20 m`。
   - `four_shades && !four_shades_supported` 时不解析四色对，不因此判 Invalid。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`cells` 或 `cases` 为空。
2. **`InvalidCellDefinition`**：`cell_id` 为空或重复、等深线表为空、等深线为负或非有限。
3. **`InvalidCaseDefinition`**：`case_name` 为空、`cell_id` 未知、`display_scale <= 0`、所选安全等深线为负或非有限。
4. **`InvalidIsolatedDanger`**：`danger_id` 为空或重复、`cell_id` 未知、`depth_m` 非有限。
5. **`NoNextDeeperContour`**：所选值在该图幅中不存在，且没有任何更深等深线。
6. **`ShallowerContourViolation`**：解析出的显示安全等深线浅于所选值（容差 `1e-6`），或显式 `observed_displayed_contour_m >= 0` 且浅于所选值。
7. **`DisplayedContourMismatch`**：显式观测显示等深线与解析结果不一致。
8. **`FourShadeContourMissing`**：四色水深已应用，但显示安全等深线缺少更浅或更深的相邻等深线。

### 3.3 冻结的三类 `Warning` 规则
1. **`DefaultSafetyContour30m`（`Warning`）**：至少一个用例使用出厂默认 `30 m`。
2. **`NextDeeperContourSelected`（`Warning`）**：至少一个用例因所选值不在图幅等深线表中而取次深等深线。
3. **`IsolatedDangerInUnsafeWater`（`Warning`）**：至少一个用例在开启浅水危险物后，判定不安全水域中的孤立危险物应显示。

### 3.4 内置参考套件
`builtin_s164_safety_contour_display_scenario()` 覆盖：
- `SafetyContourDisplay1`：未设置，`101AA00X0000.000`，`1:52,000`，Display Base，显示 `30 m`；
- `SafetyContourDisplay2`：所选 `15 m`；`101AA00X01SE.000` 显示 `15 m`；其余大比例尺图幅（等深线 `0, 2, 5, 10, 20`）与 `101AA00X0000.000`（另含 `30, 50, 100, 200, 300, 400`）显示 `20 m`；
- `SafetyContourDisplay3`：浅水危险物开启，安全等深线 `5 m` 与 `10 m`，不安全水域孤立危险物应显示；
- `SafetyContourDisplay4`：四色水深，`5 m` → 浅水 `2 m` / 深水 `10 m`；`10 m` → 浅水 `5 m` / 深水 `20 m`。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[cell]`（`contours = 0,2,5,10,20`）、`[danger]`、`[case]`；
- 未知节名或非法字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--safety-contour-display <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-safety-contour-display`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Safety Contour Display (S-164 §3.3.4)`；快捷键 **`Ctrl+Alt+O`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_safety_contour_display$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_SAFETY_CONTOUR_DISPLAY_OUT_DIR`** 导出 4 张 `1280×800` PNG：`sd_default_off.png`、`sd_day_panel.png`、`sd_dusk_panel.png`、`sd_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_safety_contour_display` 覆盖默认 `30 m`、`15 m` 精确/次深 `20 m`、孤立危险物、四色水深对、`NoNextDeeperContour` 与 `ShallowerContourViolation` 负例、3 类冻结 `Warning` 与 INI（临时文件用 `std::filesystem::temp_directory_path()`）；
2. `viewer_safety_contour_display` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **177/177 Passed**，既有 175 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
