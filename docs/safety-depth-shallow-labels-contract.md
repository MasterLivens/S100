# `IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.4.2–3.4.4**（`§3.4.2` `SafetyDepth` 测深点强调、`§3.4.3` `ShallowPattern` 不安全水域菱形浅水纹、`§3.4.4` `ContourLabels` 等深线标注开关；援引 **IHO S-98 C-12.9.5** 与 **S-98 C-9.5.4**）
- **基线提交**：`origin/main` = `65f8bd24f34f2378a256276f8b2cff7b51ff4558`（`IHO-S164-SAFETY-CONTOUR-DISPLAY` 正式 Closed，CI #238 `52736153700` 双绿：Ubuntu 177/177、Windows 172/172）
- **输入 BRIEF**：`/workspace/research/iho-s164-safety-depth-shallow-labels/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读显示判定核查模块，**严禁修改任何符号或线型绘制逻辑**；
- 与已闭环的 `safety_contour_display.*`、`safety_contour_detection.*`、`safety_contour_wla.*`、`enhanced_safety_contour.*`、`mariner_selections.*` 及全部其他模块完全正交，**零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块：
  - `include/s100/safety_depth_shallow_labels.hpp`
  - `src/core/safety_depth_shallow_labels.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_safety_depth_shallow_labels.cpp` → CTest **`s164_safety_depth_shallow_labels`**（**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_safety_depth_shallow_labels.cpp` → CTest **`viewer_safety_depth_shallow_labels`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_safety_depth_shallow_labels$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `safety_contour_display.*`、`safety_contour_detection.*`、`safety_contour_wla.*`、`enhanced_safety_contour.*`、`mariner_selections.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 177 项 CTest 零回归**（Ubuntu 177 / Windows 172），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/safety_depth_shallow_labels.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class SdlIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class SdlVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

enum class SdlSoundingState : std::uint8_t {
  Unspecified = 0,
  Suppressed = 1,
  Normal = 2,
  Emphasised = 3
};

struct SdlCase {
  std::string case_id;          // Required non-empty, unique
  std::string case_name;        // e.g. "SafetyDepth10_30", "ShallowPattern", "ContourLabels"
  std::string cell_id;          // e.g. "101AA00X0000.000", "101AA00X01NE.000"
  int display_scale{52000};     // > 0
  double safety_depth_m{10.0};  // >= 0
  double safety_contour_m{30.0};// >= 0
  bool spot_soundings_on{true};
  bool shallow_pattern_on{false};
  bool contour_labels{false};
  bool other_depth_contours{false};
};

struct SdlSounding {
  std::string item_id;          // Required non-empty, unique
  std::string case_id;          // Must reference an SdlCase
  double depth_m{0.0};          // Finite
  // Optional observed state; Unspecified means auto-resolved to expected.
  SdlSoundingState observed_state{SdlSoundingState::Unspecified};
};

struct SdlDepthArea {
  std::string item_id;          // Required non-empty, unique
  std::string case_id;          // Must reference an SdlCase
  double min_depth_m{0.0};      // Finite, <= max_depth_m
  double max_depth_m{0.0};      // Finite
  bool observed_supplied{false};
  bool observed_shallow_pattern{false};
};

struct SdlContour {
  std::string item_id;          // Required non-empty, unique
  std::string case_id;          // Must reference an SdlCase
  double depth_m{0.0};          // Finite, >= 0
  bool observed_supplied{false};
  bool observed_labelled{false};
};

struct SdlScenario {
  std::string scenario_name;
  std::vector<SdlCase> cases;
  std::vector<SdlSounding> soundings;
  std::vector<SdlDepthArea> depth_areas;
  std::vector<SdlContour> contours;
};

struct SdlCaseResult {
  std::string case_id;
  std::string case_name;
  std::string cell_id;
  double safety_depth_m{0.0};
  double safety_contour_m{0.0};
  int emphasised_sounding_count{0};
  int normal_sounding_count{0};
  int suppressed_sounding_count{0};
  int shallow_pattern_area_count{0};
  int labelled_contour_count{0};
  bool safety_depth_exceeds_contour{false};
};

struct SdlValidationIssue {
  SdlIssueSeverity severity{SdlIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SafetyDepthShallowLabelsReport {
  SdlVerdict verdict{SdlVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int case_count{0};
  int emphasised_sounding_count{0};
  int shallow_pattern_area_count{0};
  int labelled_contour_count{0};
  int safety_depth_exceeds_contour_count{0};
  std::vector<SdlCaseResult> results;
  std::vector<SdlValidationIssue> issues;
};

const char* sdl_verdict_name(SdlVerdict v);
const char* sdl_sounding_state_name(SdlSoundingState s);

SdlSoundingState resolve_expected_sounding_state(bool spot_soundings_on,
                                                 double depth_m,
                                                 double safety_depth_m);
bool resolve_expected_shallow_pattern(bool shallow_pattern_on,
                                      double max_depth_m,
                                      double safety_contour_m);
bool resolve_expected_contour_label(bool contour_labels,
                                    bool other_depth_contours,
                                    double contour_depth_m,
                                    double safety_contour_m);

SdlScenario builtin_s164_safety_depth_shallow_labels_scenario();
SafetyDepthShallowLabelsReport evaluate_safety_depth_shallow_labels(const SdlScenario& scenario);
bool parse_safety_depth_shallow_labels_ini(std::string_view text, SdlScenario& out, std::string& error);
bool load_safety_depth_shallow_labels_file(const std::string& path, SdlScenario& out, std::string& error);
std::string format_safety_depth_shallow_labels_summary(const SafetyDepthShallowLabelsReport& report);
```

---

## 3. 显示判定与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 判定规则
1. **安全水深测深点强调（`§3.4.2 SafetyDepth`）**：
   - `spot_soundings_on == false` → `Suppressed`；
   - `spot_soundings_on == true` 且 `depth_m < safety_depth_m` → `Emphasised`，否则 `Normal`；
   - 显式支持 `safety_depth_m > safety_contour_m`（如 `12 m / 10 m`）。
2. **不安全水域浅水纹（`§3.4.3 ShallowPattern`，S-98 C-12.9.5）**：
   - `shallow_pattern_on == true` 且 `max_depth_m <= safety_contour_m` → 启用菱形浅水纹；安全水域（`min_depth_m >= safety_contour_m` 且 `max_depth_m > safety_contour_m`）及 `shallow_pattern_on == false` 时严禁启用。
3. **等深线标注（`§3.4.4 ContourLabels`，S-98 C-9.5.4）**：
   - `contour_labels == false` → 全部不标注；
   - `contour_labels == true` → 安全等深线（`|contour_depth_m - safety_contour_m| <= 1e-6`）必标注；其余等深线仅在 `other_depth_contours == true` 时标注。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`cases` 为空。
2. **`InvalidCaseConfig`**：`case_id` 为空或重复、`cell_id` 为空、`display_scale <= 0`、`safety_depth_m < 0` / `safety_contour_m < 0` 或非有限。
3. **`InvalidItemDefinition`**：`item_id` 为空或重复、`case_id` 未知、水深为 NaN 或 `SdlDepthArea` 满足 `min_depth_m > max_depth_m` 或 `SdlContour` `depth_m < 0`。
4. **`SafetyDepthEmphasisMismatch`**：显式 `observed_state != Unspecified` 且与 `resolve_expected_sounding_state` 不一致。
5. **`ShallowPatternRuleViolation`**：显式 `observed_supplied == true` 且 `observed_shallow_pattern != resolve_expected_shallow_pattern`。
6. **`ContourLabelRuleViolation`**：显式 `observed_supplied == true` 且 `observed_labelled != resolve_expected_contour_label`。

### 3.3 冻结的三类 `Warning` 规则
1. **`SafetyDepthExceedsSafetyContour`（`Warning`）**：存在用例满足 `safety_depth_m > safety_contour_m`（如 §3.4.2 第 4 组 `12 m > 10 m`，规范合法但作操作提醒）。
2. **`ShallowPatternActive`（`Warning`）**：至少一个不安全水深区域启用了菱形浅水纹。
3. **`SpotSoundingsHidden`（`Warning`）**：存在用例设置 `spot_soundings_on == false` 且包含测深点，测深点强调处于隐藏态。

### 3.4 内置 6 场景参考套件
`builtin_s164_safety_depth_shallow_labels_scenario()` 覆盖：
1. `SafetyDepth_10_30`（`101AA00X0000.000`, `1:52,000`, `10 m / 30 m`）
2. `SafetyDepth_4_5`（`101AA00X0000.000`, `1:52,000`, `4 m / 5 m`）
3. `SafetyDepth_7_10`（`101AA00X0000.000`, `1:52,000`, `7 m / 10 m`）
4. `SafetyDepth_12_10`（`101AA00X0000.000`, `1:52,000`, `12 m / 10 m`，触发 `SafetyDepthExceedsSafetyContour`）
5. `ShallowPattern_10`（`101AA00X0000.000`, `1:52,000`, `safety_contour = 10 m`, `shallow_pattern_on = true`, `spot_soundings_on = false`，触发 `ShallowPatternActive` 与 `SpotSoundingsHidden`）
6. `ContourLabels_10`（`101AA00X01NE.000`, `1:25,000`, `safety_contour = 10 m`, `contour_labels = true`, `other_depth_contours = true`）

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[case]`、`[sounding]`、`[depth_area]`、`[contour]`；
- 未知节名或非法字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--safety-depth-labels <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-safety-depth-labels`：输出摘要并退出 `0`；未传文件时评估内置 6 场景套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Safety Depth & Labels (S-164 §3.4.2–§3.4.4)`；快捷键 **`Ctrl+Alt+X`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_safety_depth_shallow_labels$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_SAFETY_DEPTH_LABELS_OUT_DIR`** 导出 4 张 `1280×800` PNG：`sdl_default_off.png`、`sdl_day_panel.png`、`sdl_dusk_panel.png`、`sdl_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_safety_depth_shallow_labels` 覆盖 §3.4.2 四组规范配置（含 `12 m > 10 m`）、§3.4.3 浅水纹、§3.4.4 双开关标注、`SafetyDepthEmphasisMismatch`/`ShallowPatternRuleViolation`/`ContourLabelRuleViolation` 负例、3 类冻结 `Warning` 与 INI（临时文件用 `std::filesystem::temp_directory_path()`）；
2. `viewer_safety_depth_shallow_labels` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **179/179 Passed**，既有 177 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
