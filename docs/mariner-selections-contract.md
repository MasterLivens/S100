# `IHO-S164-MARINER-SELECTIONS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-MARINER-SELECTIONS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.3.1 & Section 3.3.2 — *Independent Mariner Selections***（`§3.3.1` `SimplifiedSymbolsFalse` / `SimplifiedSymbolsTrue` 与 `§3.3.2` `PlainBoundaries` / `Symbolisedboundaries`；援引 **IHO S-98 C-7.2.3** 与 **S-98 C-7.2.5**；图幅 `101AA00X0001.000`，公共设置 Display Category `Other`、安全等深线 `10 m`、安全水深 `10 m`）
- **基线提交**：`origin/main` = `e0fb93ef0bb31d799d816da6103b64bd08634d2e`（`IHO-S164-SAFETY-CONTOUR-WLA` 正式 Closed，CI #236 `52725609149` 双绿：Ubuntu 173/173、Windows 168/168）
- **输入 BRIEF**：`/workspace/research/iho-s164-mariner-selections/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为只读的航海者独立选择解析与一致性核查核心，**严禁修改任何符号或线型绘制逻辑**；
- 与已闭环的 `viewing_group_filter.*`、`portrayal_engine.*`、`invalid_features.*` 及所有其他模块完全正交，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/mariner_selections.hpp`
  - `src/core/mariner_selections.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_mariner_selections.cpp` → CTest **`s164_mariner_selections`**（原生；**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_mariner_selections.cpp` → CTest **`viewer_mariner_selections`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_mariner_selections$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑、`portrayal_engine.*`、`viewing_group_filter.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 173 项 CTest 零回归**（Ubuntu 173 / Windows 168），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/mariner_selections.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class MsIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class MsVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class MsBoundaryStyle : std::uint8_t {
  Unknown = 0,
  Plain = 1,
  Symbolized = 2,
  Conflicting = 3  // Both plain and symbolized enabled simultaneously -> Invalid
};

enum class MsFeatureKind : std::uint8_t {
  PointSymbol = 1,   // S-164 §3.3.1 (S-98 C-7.2.3)
  AreaBoundary = 2   // S-164 §3.3.2 (S-98 C-7.2.5)
};

enum class MsPortrayalMode : std::uint8_t {
  Unspecified = 0,
  PaperChartPoint = 1,
  SimplifiedPoint = 2,
  PlainBoundary = 3,
  SymbolizedBoundary = 4
};

struct MsInspectionEntry {
  std::string entry_id;          // Required non-empty, unique
  std::string case_name;         // e.g. "SimplifiedSymbolsFalse", "PlainBoundaries"
  std::string cell_id;           // e.g. "101AA00X0001.000"
  MsFeatureKind feature_kind{MsFeatureKind::PointSymbol};
  double lat_deg{0.0};
  double lon_deg{0.0};
  int display_scale{10000};      // > 0 (10000 for §3.3.1, 5000 for §3.3.2)
  bool simplified_points{false}; // Orthogonal to boundary_style
  MsBoundaryStyle boundary_style{MsBoundaryStyle::Symbolized};
  bool all_text_groups_selected{false};
  // When Unspecified, evaluator resolves observed_mode = expected_mode;
  // when explicitly set and != expected_mode, emits SelectionModeMismatch Invalid.
  MsPortrayalMode observed_mode{MsPortrayalMode::Unspecified};
};

struct MsScenario {
  std::string scenario_name;
  std::string display_category{"Other"}; // S-164 common setup: Other
  double safety_contour_m{10.0};         // S-164 common setup: 10 m
  double safety_depth_m{10.0};           // S-164 common setup: 10 m
  std::vector<MsInspectionEntry> entries;
};

struct MsEntryResult {
  std::string entry_id;
  std::string case_name;
  std::string cell_id;
  MsFeatureKind feature_kind{MsFeatureKind::PointSymbol};
  double lat_deg{0.0};
  double lon_deg{0.0};
  int display_scale{0};
  bool simplified_points{false};
  MsBoundaryStyle boundary_style{MsBoundaryStyle::Unknown};
  bool all_text_groups_selected{false};
  MsPortrayalMode expected_mode{MsPortrayalMode::Unspecified};
  MsPortrayalMode effective_mode{MsPortrayalMode::Unspecified};
  bool matched{false};
};

struct MsValidationIssue {
  MsIssueSeverity severity{MsIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct MarinerSelectionsReport {
  MsVerdict verdict{MsVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  std::string display_category;
  double safety_contour_m{0.0};
  double safety_depth_m{0.0};
  int entry_count{0};
  int point_entry_count{0};
  int boundary_entry_count{0};
  int simplified_point_count{0};
  int plain_boundary_count{0};
  int mismatch_count{0};
  std::vector<MsEntryResult> results;
  std::vector<MsValidationIssue> issues;
};

const char* ms_verdict_name(MsVerdict v);
const char* ms_boundary_style_name(MsBoundaryStyle s);
const char* ms_feature_kind_name(MsFeatureKind k);
const char* ms_portrayal_mode_name(MsPortrayalMode m);

MsPortrayalMode resolve_expected_mariner_mode(MsFeatureKind kind,
                                              bool simplified_points,
                                              MsBoundaryStyle boundary_style);
MsScenario builtin_s164_mariner_selections_scenario();
MarinerSelectionsReport evaluate_mariner_selections(const MsScenario& scenario);
bool parse_mariner_selections_ini(std::string_view text, MsScenario& out, std::string& error);
bool load_mariner_selections_file(const std::string& path, MsScenario& out, std::string& error);
std::string format_mariner_selections_summary(const MarinerSelectionsReport& report);
```

---

## 3. 独立选择解析与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 独立选择解析规则
- `MsFeatureKind::PointSymbol`（§3.3.1，S-98 C-7.2.3）：`simplified_points == false` → `PaperChartPoint`；`simplified_points == true` → `SimplifiedPoint`（完全独立于 `boundary_style`）。
- `MsFeatureKind::AreaBoundary`（§3.3.2，S-98 C-7.2.5）：`boundary_style == Plain` → `PlainBoundary`；`boundary_style == Symbolized` → `SymbolizedBoundary`（完全独立于 `simplified_points`）。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`entries` 为空、`display_category` 为空、`safety_contour_m < 0` 或 `safety_depth_m < 0` 或非有限。
2. **`InvalidInspectionEntry`**：`entry_id` 为空或重复、`cell_id` 为空、经纬度越界（`|lat| > 90` / `|lon| > 180` / NaN）或 `display_scale <= 0`。
3. **`InvalidBoundaryStyle`**：`boundary_style == Unknown` 或 `boundary_style == Conflicting`（同时激活 Plain 与 Symbolized）。
4. **`SelectionModeMismatch`**：显式提供的 `observed_mode != Unspecified` 且与按航海者选择解析出的 `expected_mode` 不一致。

### 3.3 冻结的三类 `Warning` 规则
1. **`SimplifiedPointsActive`（`Warning`）**：至少一条检查项启用了 `simplified_points = true`。
2. **`PlainBoundariesActive`（`Warning`）**：至少一条检查项启用了 `boundary_style = Plain`。
3. **`TextGroupsAllSelected`（`Warning`）**：至少一条检查项启用了 `all_text_groups_selected = true`（如 S-164 §3.3.2 `PlainBoundaries` 推荐设置）。

### 3.4 内置参考套件 `builtin_s164_mariner_selections_scenario`
内置覆盖 S-164 §3.3.1 & §3.3.2 全部 4 个用例与规范坐标（图幅 `101AA00X0001.000`，`Other` / `10 m` / `10 m`）：
- `SimplifiedSymbolsFalse`（`-32.621333, 61.350000`，`1:10,000`，`simplified_points = false` → `PaperChartPoint`）
- `SimplifiedSymbolsTrue`（`-32.621333, 61.350000`，`1:10,000`，`simplified_points = true` → `SimplifiedPoint`）
- `PlainBoundaries`（`1:5,000`，`-32.615000` 配 `61.347333` / `61.356667` / `61.365833`，`simplified_points = false`、`boundary_style = Plain`、`all_text_groups_selected = true` → `PlainBoundary`）
- `Symbolisedboundaries`（`1:5,000`，同三点，`boundary_style = Symbolized` → `SymbolizedBoundary`）

---

## 4. UTF-8 INI 配置格式（`parse_mariner_selections_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[entry]`；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--mariner-selections <path>`：加载并评估指定 UTF-8 INI 场景；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-mariner-selections`：输出 `format_mariner_selections_summary` 至 `stdout` 并退出 `0`（未传文件时默认评估内置 S-164 §3.3.1–§3.3.2 参考套件；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Mariner Selections (S-164 §3.3.1–§3.3.2)`；
  - 快捷键：**`Ctrl+Alt+J`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_mariner_selections` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口通过 **`Invoke-CTest`** 同步放开 `-R "^viewer_mariner_selections$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_MARINER_SELECTIONS_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `ms_default_off.png`（默认折叠态，顶栏零增宽）
    2. `ms_day_panel.png`（Day 配色展开面板）
    3. `ms_dusk_panel.png`（Dusk 配色展开面板）
    4. `ms_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_mariner_selections` 覆盖 §3.3.1 / §3.3.2 全部 4 用例与规范坐标、两项开关完全正交、`InvalidBoundaryStyle` 与 `SelectionModeMismatch` 负例、3 类冻结 `Warning` 与 UTF-8 INI 解析/导出（临时文件用 `std::filesystem::temp_directory_path()`）；
2. 离屏 `viewer_mariner_selections` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **175/175 Passed（0 失败）**，既有 173 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
