# `IHO-S164-SCALE-NAV-PURPOSE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-SCALE-NAV-PURPOSE`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.9 — *Scale and navigation purpose***（`§3.9.1 OverscaleIndication1` / `OverscaleIndication2`、`§3.9.2 LargerScaleData`、`§3.9.3 ScaleBoundary`、`§3.9.4 DifferentScale1` / `OverlappingData`、`§3.9.7 ScaleMinimum`；援引 **IHO S-98 C-12.1.2 / C-12.1.3 / C-12.1.5 / C-12.8 / C-21.2**）
- **基线提交**：`origin/main` = `685e7d8eb5d4f7cbc13307899ed32e4d2fb1cada`（`IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS` 正式 Closed，CI `52747423352` 双绿：Ubuntu 179/179、Windows 174/174，MSVC `/bigobj` 已就绪）
- **输入 BRIEF**：`/workspace/research/iho-s164-scale-nav-purpose/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读比例尺与显示提示判定模块，**严禁修改 `overscale_nodata.*`、符号/线型绘制及任何已闭环模块**；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块：
  - `include/s100/scale_nav_purpose.hpp`
  - `src/core/scale_nav_purpose.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_scale_nav_purpose.cpp` → CTest **`s164_scale_nav_purpose`**（**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_scale_nav_purpose.cpp` → CTest **`viewer_scale_nav_purpose`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_scale_nav_purpose$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `overscale_nodata.*`、`safety_depth_shallow_labels.*`、`safety_contour_display.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 179 项 CTest 零回归**（Ubuntu 179 / Windows 174），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/scale_nav_purpose.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class SnpIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class SnpVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

enum class SnpCaseKind : std::uint8_t {
  OverscaleIndication = 1, // §3.9.1
  LargerScaleData = 2,     // §3.9.2
  ScaleBoundary = 3,       // §3.9.3
  DifferentScaleFill = 4,  // §3.9.4 DifferentScale1
  OverlappingData = 5,     // §3.9.4 OverlappingData
  ScaleMinimum = 6         // §3.9.7 / §3.4.7
};

enum class SnpBoundaryStyle : std::uint8_t {
  None = 0,
  SolidChgrd = 1,   // LS(SOLD,1,CHGRD)
  Sclbdy51 = 2,     // LC(SCLBDY51)
  InvalidStyle = 3
};

struct SnpScaminFeature {
  std::string feature_id;     // Required non-empty, unique
  std::string case_id;        // Must reference an SnpCase
  int scale_minimum{0};       // >= 0 (0 = no SCAMIN)
  bool observed_supplied{false};
  bool observed_visible{true};
};

struct SnpCase {
  std::string case_id;               // Required non-empty, unique
  std::string case_name;             // e.g. "OverscaleIndication1", "OverlappingData", "ScaleMinimum_200k"
  SnpCaseKind kind{SnpCaseKind::OverscaleIndication};
  std::string cell_id;               // Primary cell ID
  int display_scale_den{20000};      // > 0
  int max_display_scale_den{25000};  // > 0
  int largest_available_scale_den{0};// Optional > 0; if < max_display_scale_den -> larger-scale available
  bool chart_scale_boundaries{false};
  bool has_adjacent_different_scale{false};
  SnpBoundaryStyle boundary_style{SnpBoundaryStyle::None};
  bool smaller_scale_fill_complete{true};
  bool is_same_scale_overlap{false};
  int displayed_overlap_cell_count{1}; // Must be == 1 when is_same_scale_overlap
  bool scale_minimum_enabled{true};
  // Observed indications (default true so clean reference cases pass unless explicitly negated)
  bool observed_overscale_indication{true};
  bool observed_overscale_pattern{true};
  double observed_overscale_factor{-1.0}; // < 0 means auto-resolved
  bool observed_larger_scale_indication{true};
  bool observed_overlap_indication{true};
};

struct SnpScenario {
  std::string scenario_name;
  std::vector<SnpCase> cases;
  std::vector<SnpScaminFeature> features;
};

struct SnpCaseResult {
  std::string case_id;
  std::string case_name;
  SnpCaseKind kind{SnpCaseKind::OverscaleIndication};
  std::string cell_id;
  int display_scale_den{0};
  int max_display_scale_den{0};
  bool overscaled{false};
  double overscale_factor{1.0};
  bool overscale_pattern_required{false};
  bool larger_scale_available{false};
  bool scale_boundary_required{false};
  bool overlap_indication_required{false};
  int visible_feature_count{0};
  int suppressed_feature_count{0};
};

struct SnpValidationIssue {
  SnpIssueSeverity severity{SnpIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct ScaleNavPurposeReport {
  SnpVerdict verdict{SnpVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int case_count{0};
  int overscale_case_count{0};
  int larger_scale_case_count{0};
  int overlap_case_count{0};
  int visible_scamin_feature_count{0};
  int suppressed_scamin_feature_count{0};
  std::vector<SnpCaseResult> results;
  std::vector<SnpValidationIssue> issues;
};

const char* snp_verdict_name(SnpVerdict v);
const char* snp_case_kind_name(SnpCaseKind k);
const char* snp_boundary_style_name(SnpBoundaryStyle s);

double compute_overscale_factor_1dp(int max_display_scale_den, int display_scale_den);
bool resolve_scamin_feature_visible(bool scale_minimum_enabled,
                                    int display_scale_den,
                                    int scale_minimum);
SnpScenario builtin_s164_scale_nav_purpose_scenario();
ScaleNavPurposeReport evaluate_scale_nav_purpose(const SnpScenario& scenario);
bool parse_scale_nav_purpose_ini(std::string_view text, SnpScenario& out, std::string& error);
bool load_scale_nav_purpose_file(const std::string& path, SnpScenario& out, std::string& error);
std::string format_scale_nav_purpose_summary(const ScaleNavPurposeReport& report);
```

---

## 3. 比例尺与显示判定规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 核心判定规则
1. **超比例尺因子与 `AP(OVERSC01)`（`§3.9.1`）**：
   - 当 `display_scale_den < max_display_scale_den` 时处于超比例尺态，`overscale_factor = round(10.0 * max_display_scale_den / display_scale_den) / 10.0`（如 `25,000 / 20,000 → 1.3`，`52,000 / 20,000 → 2.6`）；
   - 当同时满足 `largest_available_scale_den > 0 && display_scale_den < largest_available_scale_den`（超过最大可用图幅比例尺，如 `< 1:10,000`）时，必须激活 `AP(OVERSC01)` 纹理提示。
2. **更大比例尺可用提示（`§3.9.2`）**：`largest_available_scale_den > 0 && largest_available_scale_den < max_display_scale_den` 时必须激活更大比例尺可用提示。
3. **比例尺边界线（`§3.9.3`）**：`chart_scale_boundaries && has_adjacent_different_scale` 时，`boundary_style` 必须为 `LS(SOLD,1,CHGRD)` 或 `LC(SCLBDY51)`；若同时存在超比例尺子区则同步验证超比例尺提示。
4. **多比例尺补齐与同比例尺重叠（`§3.9.4`）**：
   - `DifferentScaleFill` 须满足 `smaller_scale_fill_complete == true`；
   - `OverlappingData`（`is_same_scale_overlap == true`）须满足 `displayed_overlap_cell_count == 1` 且 `observed_overlap_indication == true`（常驻 `"overlap"` 提示）。
5. **`ScaleMinimum` 过滤（`§3.9.7`）**：`!scale_minimum_enabled || scale_minimum <= 0 || display_scale_den <= scale_minimum` 时要素可见，否则抑制。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`cases` 为空。
2. **`InvalidCaseConfig`**：`case_id` 为空或重复、`cell_id` 为空、`display_scale_den <= 0`、`max_display_scale_den <= 0`、`largest_available_scale_den < 0` 或要素 `feature_id` 为空/重复/`case_id` 未知/`scale_minimum < 0`。
3. **`MissingOverscaleIndication`** / **`OverscaleFactorMismatch`** / **`MissingOverscalePattern`**：超比例尺时缺失提示、显式因子偏差 `> 1e-6` 或缺失 `AP(OVERSC01)`。
4. **`MissingLargerScaleIndication`**：存在更大比例尺图幅但未显示可用提示。
5. **`InvalidScaleBoundaryStyle`**：需要比例尺边界线时样式非 `LS(SOLD,1,CHGRD)` / `LC(SCLBDY51)`，或 `DifferentScaleFill` 存在未补齐空白区。
6. **`SimultaneousOverlapDisplay`** / **`MissingOverlapIndication`**：同比例尺重叠区显示图幅数 `!= 1` 或缺失常驻 `"overlap"` 提示。
7. **`ScaleMinimumRuleViolation`**：显式观测要素可见性与 `resolve_scamin_feature_visible` 矛盾。

### 3.3 冻结的三类 `Warning` 规则
1. **`OverscaleActive`（`Warning`）**：至少一个用例处于超比例尺显示状态。
2. **`SameScaleOverlapPresent`（`Warning`）**：存在同比例尺重叠图幅且常驻 `"overlap"` 提示激活。
3. **`ScaleMinimumDisabled`（`Warning`）**：存在 `ScaleMinimum` 用例关闭了 `scale_minimum_enabled` 开关。

### 3.4 内置参考套件
`builtin_s164_scale_nav_purpose_scenario()` 覆盖全部 S-164 §3.9 规范场景：
- `OverscaleIndication1`（`1:25,000` 与 `1:52,000` 于 `1:20,000` → 因子 `1.3` 与 `2.6`）、`OverscaleIndication2`（`< 1:10,000` 触发 `AP(OVERSC01)`）；
- `LargerScaleData`（`GB4X0000.000` 下存在更大比例尺图幅）；
- `ScaleBoundary`（`1:45,000` 跨 `1:25,000` / `1:52,000` 边界，`LC(SCLBDY51)` + `1:52,000` 子区超比例尺）；
- `DifferentScale1`（边界外小比例尺无缝补齐）与 `OverlappingData`（`101AA00OVRLP` + `101AA00SCAMN` `1:90,000` 单图显示 + `"overlap"` 提示）；
- `ScaleMinimum` 4 子步（`101AA00SCAMN`，`SCAMIN = 119,000` / `179,999`：`1:90k` 均显、`1:100k` 均显、`1:200k` 均抑、`1:200k` 关闭开关全显）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[case]`、`[feature]`；
- 未知节名或非法字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--scale-nav-purpose <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-scale-nav-purpose`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Scale & Nav Purpose (S-164 §3.9)`；快捷键 **`Ctrl+Alt+Y`**（已核查空闲，为 `Ctrl+Alt+A..Z` 最后一枚空闲字母键）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_scale_nav_purpose$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_SCALE_NAV_PURPOSE_OUT_DIR`** 导出 4 张 `1280×800` PNG：`snp_default_off.png`、`snp_day_panel.png`、`snp_dusk_panel.png`、`snp_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_scale_nav_purpose` 覆盖 §3.9.1/§3.9.2/§3.9.3/§3.9.4/§3.9.7 全部规范用例与负例、3 类冻结 `Warning` 与 UTF-8 INI（临时文件用 `std::filesystem::temp_directory_path()`）；
2. `viewer_scale_nav_purpose` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **181/181 Passed**，既有 179 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
