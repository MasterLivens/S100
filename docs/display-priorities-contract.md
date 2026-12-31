# `IHO-S164-DISPLAY-PRIORITIES` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-DISPLAY-PRIORITIES`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.6 & 3.8**（`§3.6.1 DifferentPriority`、`§3.8.1 SamePriority`、`§3.8.3 LineSuppression`、`§3.8.5 TextDisplay1`–`3`、`§3.8.6 AreaBorders`、`§3.8.7 UnknownSymbols`、`§3.8.8 BoundaryDisplay1`–`3`，lines 4949–5360；援引 **IHO S-98 Annex C C-7.2.9**）
- **基线提交**：`origin/main` = `1cab8e5c39bea7ab3224819a706e42b25305168f`（`IHO-S164-DUAL-FUEL-DISPLAY-PICK` 正式 Closed，CI #249 `52908503287` 双绿：Ubuntu 197/197、Windows 192/192；S-164 第 4、5、6、7、9 章 100% 闭环）
- **输入 BRIEF**：`/workspace/research/iho-s164-display-priorities/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `scale_nav_purpose.*`、`interop_portrayal.*`、`dual_fuel_display_pick.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制算法、符号/线型/文字光栅化及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/display_priorities.hpp`
  - `src/core/display_priorities.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_display_priorities.cpp` → CTest **`s164_display_priorities`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_display_priorities.cpp` → CTest **`viewer_display_priorities`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_display_priorities$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`dual_fuel_display_pick.*`、`interop_portrayal.*`、`scale_nav_purpose.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 197 项 CTest 零回归**（Ubuntu 197 / Windows 192），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/display_priorities.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class DprIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class DprVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class DprGeometryKind : std::uint8_t { Surface = 1, Curve = 2, Point = 3 }; // Painter's order: Surface < Curve < Point
enum class DprDisplayCategory : std::uint8_t { BaseDisplay = 1, Standard = 2, Other = 3 };
enum class DprAlternative : std::uint8_t { Alternative1 = 1, Alternative2 = 2 };

struct DprDrawItem {
  std::string item_id;               // Unique non-empty ID
  std::string feature_name;          // Non-empty
  int drawing_priority{5};           // [0, 9]; higher drawn later (on top)
  DprGeometryKind geometry{DprGeometryKind::Surface};
  bool is_unknown_symbol{false};
  bool unknown_symbol_shown{false};  // Required true (QUESMRK1) when is_unknown_symbol == true
  bool is_area_border{false};
  bool symbolized_boundaries_on{true};
  bool symbolized_border_drawn{true};
};

struct DprLineSuppressionCheck {
  std::string check_id;              // Unique non-empty ID
  std::string edge_id;               // Non-empty
  bool expected_suppressed{true};
  bool observed_suppressed{true};
};

struct DprTextDisplayCheck {
  std::string check_id;              // Unique non-empty ID
  std::string label;                 // Non-empty
  DprDisplayCategory active_category{DprDisplayCategory::Standard};
  DprDisplayCategory item_min_category{DprDisplayCategory::BaseDisplay};
  bool text_display_on{true};
  bool observed_visible{true};
  bool is_masked_feature{false};
  DprAlternative masked_text_alt{DprAlternative::Alternative1};
  bool drawn_on_masked_region{false}; // true -> Invalid
};

struct DprBoundaryCheck {
  std::string check_id;              // Unique non-empty ID
  std::string boundary_kind;         // "UnofficialData", "ScaleBoundary", "OverscalePattern"
  bool chart_scale_boundaries_on{true};
  DprAlternative presentation_alt{DprAlternative::Alternative1};
  bool observed_displayed{true};     // Required true when applicable
};

struct DprScenario {
  std::string scenario_name;
  std::string dataset_id{"101AA002J5X0001.000"};
  std::vector<DprDrawItem> draw_sequence; // Observed painter's order (bottom -> top)
  std::vector<DprLineSuppressionCheck> line_checks;
  std::vector<DprTextDisplayCheck> text_checks;
  std::vector<DprBoundaryCheck> boundary_checks;
};

struct DprValidationIssue {
  DprIssueSeverity severity{DprIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DisplayPrioritiesReport {
  DprVerdict verdict{DprVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  std::string dataset_id;
  int draw_item_count{0};
  int line_check_count{0};
  int text_check_count{0};
  int boundary_check_count{0};
  int same_priority_tie_count{0};
  int unknown_fallback_count{0};
  int alt2_active_count{0};
  std::vector<std::string> expected_draw_order_ids; // priority ASC, Surface < Curve < Point
  std::vector<DprValidationIssue> issues;
};

const char* dpr_verdict_name(DprVerdict v);
const char* dpr_geometry_name(DprGeometryKind g);
const char* dpr_category_name(DprDisplayCategory c);
const char* dpr_alternative_name(DprAlternative a);
DprScenario builtin_s164_display_priorities_scenario();
DisplayPrioritiesReport evaluate_display_priorities(const DprScenario& scenario);
bool parse_display_priorities_ini(std::string_view text, DprScenario& out, std::string& error);
bool load_display_priorities_file(const std::string& path, DprScenario& out, std::string& error);
std::string format_display_priorities_summary(const DisplayPrioritiesReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：4 类检查数组均为空；空/重复 ID；空 `feature_name`/`edge_id`/`label`；`drawing_priority < 0 || drawing_priority > 9`；未知 `boundary_kind`（仅允许 `UnofficialData`、`ScaleBoundary`、`OverscalePattern`）。
2. **`DisplayPriorityOrderViolation`**（§3.6.1 / §3.8.1）：`draw_sequence` 相邻项 `(a, b)` 违反画家顺序（`a.drawing_priority < b.drawing_priority || (a.drawing_priority == b.drawing_priority && static_cast<int>(a.geometry) <= static_cast<int>(b.geometry))`）；`expected_draw_order_ids` 输出确定性规范绘制序。
3. **`LineSuppressionMismatch`**（§3.8.3）：`observed_suppressed != expected_suppressed`。
4. **`TextCategoryVisibilityViolation`**（§3.8.5）：`expected_visible = text_display_on && (static_cast<int>(item_min_category) <= static_cast<int>(active_category))`，若 `observed_visible != expected_visible` 或 `is_masked_feature && drawn_on_masked_region` 判 `Invalid`。
5. **`AreaBorderStyleViolation`**（§3.8.6）：`is_area_border && symbolized_boundaries_on && !symbolized_border_drawn`。
6. **`MissingUnknownSymbolFallback`**（§3.8.7）：`is_unknown_symbol && !unknown_symbol_shown`。
7. **`BoundaryDisplayViolation`**（§3.8.8）：`UnofficialData` / `OverscalePattern` 时 `!observed_displayed`，或 `ScaleBoundary` 且 `chart_scale_boundaries_on && !observed_displayed`。

### 3.2 冻结的三类 `Warning` 规则
1. **`SamePriorityGeometryTieBreak`（`Warning`）**：合法绘制序列中相邻要素具有相同 `drawing_priority`，并按 `Surface → Curve → Point` 正确决平（§3.8.1）。
2. **`UnknownSymbolFallbackDisplayed`（`Warning`）**：未知要素/符号正确触发 `QUESMRK1` 兜底显示（§3.8.7）。
3. **`Alternative2OptimizationActive`（`Warning`）**：遮罩要素文字（§3.8.5）或非官方/比例尺边界（§3.8.8）启用了规范允许的 `Alternative2` 优化方案。

### 3.3 内置参考套件
`builtin_s164_display_priorities_scenario()` 基于 `101AA002J5X0001.000` 覆盖 §3.6.1、§3.8.1、§3.8.3、§3.8.5、§3.8.6、§3.8.7、§3.8.8：
- 包含不同优先级（`3`、`5`、`8`）与同优先级 `Surface → Curve → Point` 决平、`QUESMRK1` 未知符号兜底、符号化面边界；
- 包含共边线抑制、`BaseDisplay` / `Standard` / `Other` 文字过滤与 `Alternative2` 遮罩文字、非官方数据边界（`Alternative2` 橙色斜线在上）、比例尺边界与跨界超比例尺纹理；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 7 类 `Invalid` 负例在 `s164_display_priorities` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[draw]`、`[line]`、`[text]`、`[boundary]`；
- 未知节名或非法枚举/布尔/整数返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--display-priorities <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-display-priorities`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Display Priorities (S-164 §3.6, §3.8)`；快捷键 **`Ctrl+Alt+9`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_display_priorities$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_DISPLAY_PRIORITIES_OUT_DIR`** 导出 4 张 `1280×800` PNG：`dpr_default_off.png`、`dpr_day_panel.png`、`dpr_dusk_panel.png`、`dpr_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_display_priorities` 覆盖 §3.6 & §3.8 全部正例与 7 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_display_priorities` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **199/199 Passed**，既有 197 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
