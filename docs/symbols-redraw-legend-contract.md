# `IHO-S164-SYMBOLS-REDRAW-LEGEND` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-SYMBOLS-REDRAW-LEGEND`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 4.7–4.8**（`§4.7.1 SymbolSize`、`§4.7.2 ChartSymbols`、`§4.7.3 CheckSym`、`§4.7.4 TextSize`、`§4.7.5 Redraw`、`§4.8 UnitsLegend`；援引 **IHO S-98 C-20.1** 与 **S-52 2.3.1f-g / 3.1.5 / 5.1 / 10.6.2 / 16.1**）
- **基线提交**：`origin/main` = `49c0a344a627222455cccd0928fd540e7ddc2eac`（`IHO-S164-MODE-ORIENTATION-BARS` 正式 Closed，CI #243 `52764944335` 双绿：Ubuntu 185/185、Windows 180/180）
- **输入 BRIEF**：`/workspace/research/iho-s164-symbols-redraw-legend/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，**严禁修改 `mm_to_px`、符号/字体/图例实际绘制及任何已闭环模块**；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块：
  - `include/s100/symbols_redraw_legend.hpp`
  - `src/core/symbols_redraw_legend.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_symbols_redraw_legend.cpp` → CTest **`s164_symbols_redraw_legend`**（**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_symbols_redraw_legend.cpp` → CTest **`viewer_symbols_redraw_legend`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_symbols_redraw_legend$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/字体/图例绘制逻辑；
- **不得修改** `mode_orientation_bars.*`、`wla_display_operation.*`、`imo_legend.*`、`physical_display.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 185 项 CTest 零回归**（Ubuntu 185 / Windows 180），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/symbols_redraw_legend.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class SrlIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class SrlVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct SrlSymbolCheck {
  std::string check_id;
  std::string symbol_name;       // e.g. "CHKSYM01", "BOYLAT14"
  bool is_chksym01{false};
  double min_preslib_mm{3.0};    // > 0
  double rendered_mm{5.2};       // > 0
  int height_px{18};             // > 0 (>= 16 for CHKSYM01)
};

struct SrlTextCheck {
  std::string check_id;
  std::string surface;           // "Chart", "PickReport", "MarinersNote"
  double viewing_distance_m{1.0};// > 0
  double uppercase_mm{3.6};      // >= 3.5 * viewing_distance_m
};

struct SrlRedrawCheck {
  std::string check_id;
  bool is_heavy_area{false};     // false = continuous motion (< 5.0 s), true = dense area
  double redraw_s{1.2};          // >= 0
  bool user_informed{false};
  bool previous_display_retained{false};
};

struct SrlLegendCheck {
  std::string check_id;
  std::string depth_unit{"m"};
  std::string height_unit{"m"};
  int compilation_scale_den{25000}; // > 0
  std::string catzoc_indicator;     // Required non-empty
  std::string non_bathy_quality;    // Optional -> Warning if empty
  std::string sounding_datum;       // Dataset-level, required non-empty
  std::string vertical_datum;       // Dataset-level, required non-empty
  bool uses_feature_level_verdat{false}; // true -> Invalid
  std::string horizontal_datum{"WGS 84"};
  double safety_depth_m{10.0};
  double selected_safety_contour_m{15.0};
  double displayed_safety_contour_m{20.0};
  bool both_safety_contours_quoted{true};
  std::string magvar_text;          // Required non-empty (VALMAG RYRMGV (VALACM))
  std::string latest_update_text;   // Required non-empty (ISDT/UPDN)
  std::string position_unit{"deg-min"};
  std::string distance_unit{"NM"};
  std::string speed_unit{"kn"};
};

struct SrlScenario {
  std::string scenario_name;
  std::vector<SrlSymbolCheck> symbol_checks;
  std::vector<SrlTextCheck> text_checks;
  std::vector<SrlRedrawCheck> redraw_checks;
  std::vector<SrlLegendCheck> legend_checks;
};

struct SrlValidationIssue {
  SrlIssueSeverity severity{SrlIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct SymbolsRedrawLegendReport {
  SrlVerdict verdict{SrlVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int symbol_check_count{0};
  int text_check_count{0};
  int redraw_check_count{0};
  int legend_check_count{0};
  int slow_redraw_informed_count{0};
  int dual_contour_legend_count{0};
  std::vector<SrlValidationIssue> issues;
};

const char* srl_verdict_name(SrlVerdict v);
SrlScenario builtin_s164_symbols_redraw_legend_scenario();
SymbolsRedrawLegendReport evaluate_symbols_redraw_legend(const SrlScenario& scenario);
bool parse_symbols_redraw_legend_ini(std::string_view text, SrlScenario& out, std::string& error);
bool load_symbols_redraw_legend_file(const std::string& path, SrlScenario& out, std::string& error);
std::string format_symbols_redraw_legend_summary(const SymbolsRedrawLegendReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：全部检查数组均为空，或存在重复/空 `check_id`、非正尺寸/视距/比例尺、负重绘时间、NaN。
2. **`SymbolBelowPreslibMin`**（`rendered_mm < min_preslib_mm`）/ **`ChkSymMmOutOfRange`**（`is_chksym01 && (rendered_mm < 5.0 || rendered_mm > 5.5)`）/ **`ChkSymPixelsTooSmall`**（`is_chksym01 && height_px < 16`）。
3. **`TextBelowViewingDistanceMin`**（`uppercase_mm < 3.5 * viewing_distance_m`）。
4. **`RedrawExceededWithoutFallback`**：常规移动 `redraw_s >= 5.0`；密集区 `redraw_s > 5.0` 且 `!(user_informed && previous_display_retained)`。
5. **`LegendFieldMissingOrInvalid`**：水深/高度单位非 `"m"`、`horizontal_datum != "WGS 84"`、缺失必填图例项、`uses_feature_level_verdat == true`，或 `|selected - displayed| > 1e-6 && !both_safety_contours_quoted`。

### 3.2 冻结的三类 `Warning` 规则
1. **`SlowRedrawUserInformed`（`Warning`）**：密集区重绘超过 `5.0 s`，但已正确提示用户并保留上一帧画面（§4.7.5）。
2. **`SafetyContourBothQuoted`（`Warning`）**：选定安全等深线在 ENC 中不可用，图例正确并列标出选定值与显示值（§4.8）。
3. **`NonBathymetricQualityAbsent`（`Warning`）**：数据集缺少可选非水深质量属性，同时已报告水深 `CATZOC`（§4.8）。

### 3.3 内置 6 项参考套件
`builtin_s164_symbols_redraw_legend_scenario()` 覆盖 §4.7.1 `SymbolSize`、§4.7.2–§4.7.3 `CHKSYM01`（`5.2 mm` / `18 px`）、§4.7.4 `TextSize`（海图 / Pick Report / 水手注记 @ `1.0 m` 视距 `>= 3.5 mm`）、§4.7.5 `Redraw`（常规 `1.8 s` + Lowesmore 密集区 `5.4 s` 带提示保留画面）、§4.8 `UnitsLegend`（`15 m / 20 m` 双值并列 + 非水深质量缺省），3 类冻结 `Warning` 均可见。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[symbol]`、`[text]`、`[redraw]`、`[legend]`；
- 未知节名或非法字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--symbols-redraw-legend <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-symbols-redraw-legend`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Symbols, Redraw & Legend (S-164 §4.7–§4.8)`；快捷键 **`Ctrl+Alt+3`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_symbols_redraw_legend$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_SYMBOLS_REDRAW_LEGEND_OUT_DIR`** 导出 4 张 `1280×800` PNG：`srl_default_off.png`、`srl_day_panel.png`、`srl_dusk_panel.png`、`srl_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_symbols_redraw_legend` 覆盖 §4.7–§4.8 全部 6 项规范用例与负例、3 类冻结 `Warning` 与 UTF-8 INI（临时文件用 `std::filesystem::temp_directory_path()`）；
2. `viewer_symbols_redraw_legend` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **187/187 Passed**，既有 185 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
