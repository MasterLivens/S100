# `IHO-S100-PHYSICAL-DISPLAY` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-PHYSICAL-DISPLAY`
- **规范依据**：IHO S-98 Ed 2.0.0 §19.1（*Physical display requirements*，引 IMO MSC.530(106) §10.2：有效海图区 `>= 270×270 mm`、最小分辨率 `L = 864/s`、重绘时间 `< 5 s` 及突发按需重绘双条件豁免）、§10.1.2（*Minimum Requirement for size and resolution*：`nominal_mm × 3.20` 最小符号像素下限与 `CHKSYM01` `5.0 × 5.0 mm` ±1 物理像素公差）及 §10.1.3（*Zooming*：放大可恒定、缩小严禁减小符号与文字尺寸）
- **基线提交**：`origin/main` = `23a5234f199d55b8e169236e7f2d25679493ff5f`（`IHO-S100-COLOUR-TOLERANCE` 正式 Closed，CI #203 `51508689366` 双绿：Ubuntu 111/111、Windows 106/106）
- **输入 BRIEF**：`/workspace/research/iho-s100-physical-display/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/physical_display.hpp`
  - `src/core/physical_display.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_physical_display.cpp` → CTest **`s100_physical_display`**（原生）
  - `tests/test_viewer_physical_display.cpp` → CTest **`viewer_physical_display`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_physical_display$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** `security/`、全局 `mm_to_px`、任何符号/线型/海图绘制逻辑、`display_calibration.*`、`colour_tolerance.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`pick.*`、`sysdb.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 111 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不读取操作系统 EDID / 物理显示器驱动、不改造既有海图渲染管线缩放器、不修改 `display_calibration.*`。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/physical_display.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class RedrawEventKind : std::uint8_t {
  RouteMonitoring = 1,  // Strictly < 5000 ms
  MarinerDemand = 2     // < 5000 ms, or >= 5000 ms iff mariner_informed && route_monitoring_continued
};

enum class RedrawVerdict : std::uint8_t {
  Pass = 1,
  PassWithNotice = 2,
  Fail = 3
};

struct DisplayGeometrySpec {
  std::string display_id;
  double width_mm{0.0};    // > 0
  double height_mm{0.0};   // > 0
  int width_px{0};         // > 0
  int height_px{0};        // > 0
};

struct ChksymMeasurementSpec {
  bool present{false};
  double target_mm{5.0};   // Standard 5.0 mm x 5.0 mm
  double measured_x_mm{0.0};
  double measured_y_mm{0.0};
};

struct SymbolPixelCheckSpec {
  std::string name;
  double nominal_mm{0.0};  // > 0
  double drawn_px{0.0};    // >= 0
};

struct ZoomCheckSpec {
  std::string label;
  double zoom_factor{1.0}; // > 0
  bool hold_constant_on_zoom_in{true};
  double nominal_symbol_mm{0.0};
  double observed_symbol_mm{0.0};
  double nominal_text_mm{0.0};
  double observed_text_mm{0.0};
};

struct RedrawCheckSpec {
  std::string label;
  RedrawEventKind kind{RedrawEventKind::RouteMonitoring};
  double elapsed_ms{0.0};  // >= 0
  bool mariner_informed{false};
  bool route_monitoring_continued{false};
};

struct PhysicalDisplayScenario {
  DisplayGeometrySpec display;
  ChksymMeasurementSpec chksym;
  std::vector<SymbolPixelCheckSpec> symbols;
  std::vector<ZoomCheckSpec> zooms;
  std::vector<RedrawCheckSpec> redraws;
};

struct SymbolPixelCheckResult {
  SymbolPixelCheckSpec spec;
  double min_required_px{0.0}; // nominal_mm * (864.0 / 270.0) = nominal_mm * 3.20
  bool pass{true};
};

struct ZoomCheckResult {
  ZoomCheckSpec spec;
  double expected_symbol_mm{0.0};
  double expected_text_mm{0.0};
  bool symbol_pass{true};
  bool text_pass{true};
  bool pass{true};
  std::string detail;
};

struct RedrawCheckResult {
  RedrawCheckSpec spec;
  RedrawVerdict verdict{RedrawVerdict::Pass};
  bool pass{true};
  std::string detail;
};

struct PhysicalDisplayReport {
  DisplayGeometrySpec display;
  double short_side_mm{0.0};       // s = min(width_mm, height_mm)
  double min_lines_per_mm{0.0};    // L = 864.0 / s
  double max_pixel_pitch_mm{0.0};  // s / 864.0
  double res_x_lines_per_mm{0.0};  // width_px / width_mm
  double res_y_lines_per_mm{0.0};  // height_px / height_mm
  double pitch_x_mm{0.0};          // width_mm / width_px
  double pitch_y_mm{0.0};          // height_mm / height_px
  bool size_ok{false};             // width_mm >= 270.0 && height_mm >= 270.0
  bool resolution_ok{false};       // res_x >= L && res_y >= L (with 1e-9 epsilon)
  bool chksym_checked{false};
  double chksym_err_x_px{0.0};
  double chksym_err_y_px{0.0};
  bool chksym_ok{true};            // err_x_px <= 1.0 && err_y_px <= 1.0 (with 1e-9 epsilon)
  std::vector<SymbolPixelCheckResult> symbol_results;
  std::vector<ZoomCheckResult> zoom_results;
  std::vector<RedrawCheckResult> redraw_results;
  std::size_t symbol_pass_count{0};
  std::size_t symbol_fail_count{0};
  std::size_t zoom_pass_count{0};
  std::size_t zoom_fail_count{0};
  std::size_t redraw_pass_count{0};
  std::size_t redraw_notice_count{0};
  std::size_t redraw_fail_count{0};
  bool overall_pass{false};
};

// S-98 §10.1.3 zoom effective size: never shrinks when zoom_factor <= 1.0.
double compute_zoom_effective_size(double nominal_mm,
                                   double zoom_factor,
                                   bool hold_constant_on_zoom_in);

// Evaluates S-98 §19.1 and §10.1.2–§10.1.3 physical display compliance.
bool evaluate_physical_display(const PhysicalDisplayScenario& scenario,
                               PhysicalDisplayReport* out,
                               std::string* error = nullptr);

// Zero-dependency UTF-8 INI loader for [display], [chksym], [symbol], [zoom], [redraw].
bool parse_physical_display_spec_text(const std::string& text,
                                      PhysicalDisplayScenario* out,
                                      std::string* error = nullptr);
bool load_physical_display_spec_file(const std::filesystem::path& path,
                                     PhysicalDisplayScenario* out,
                                     std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-physical-display & CTest.
std::string format_physical_display_text(const PhysicalDisplayReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 有效海图区尺寸与最小分辨率（§19.1 / IMO MSC.530(106) §10.2）
- 有效海图区：`width_mm >= 270.0 && height_mm >= 270.0`；
- 较短边 `s = min(width_mm, height_mm)`，最小分辨率 `L = 864.0 / s`，最大像元 `s / 864.0`；
- 实测分辨率 `res_x = width_px / width_mm`、`res_y = height_px / height_mm`，要求 `res_x + 1e-9 >= L && res_y + 1e-9 >= L`。

### 3.2 最小符号像素下限与 `CHKSYM01` ±1 物理像素公差（§10.1.2）
- 符号像素下限：`min_required_px = nominal_mm * (864.0 / 270.0)`（`nominal_mm * 3.20`），要求 `drawn_px + 1e-9 >= min_required_px`；
- `CHKSYM01`（`5.0 × 5.0 mm`）：`err_x_px = |measured_x_mm - target_mm| / pitch_x_mm`、`err_y_px = |measured_y_mm - target_mm| / pitch_y_mm`，要求 `err_x_px <= 1.0 + 1e-9 && err_y_px <= 1.0 + 1e-9`。

### 3.3 缩放尺寸守恒（§10.1.3）
- `compute_zoom_effective_size`：`zoom_factor <= 1.0` 恒返回 `nominal_mm`（严禁缩小）；`zoom_factor > 1.0` 时 `hold_constant_on_zoom_in == true` 返回 `nominal_mm`，否则返回 `nominal_mm * zoom_factor`；
- `[zoom]` 审计：缩小时（`zoom_factor < 1.0`）要求 `observed_symbol_mm + 1e-9 >= nominal_symbol_mm` 且 `observed_text_mm + 1e-9 >= nominal_text_mm`；放大且 `hold_constant_on_zoom_in == true` 时要求 `|observed - nominal| <= 1e-6`；放大且不恒定时要求 `observed + 1e-9 >= nominal`。

### 3.4 重绘时间门禁（§19.1）
- `RouteMonitoring`：严格要求 `elapsed_ms < 5000.0`（`5000.0 ms` 判 `Fail`）；
- `MarinerDemand`：`elapsed_ms < 5000.0` 判 `Pass`；`elapsed_ms >= 5000.0` 仅在 `mariner_informed && route_monitoring_continued` 同时为真时判 `PassWithNotice`（计入 `redraw_notice_count` 且 `pass = true`），缺任一项判 `Fail`。

### 3.5 轻量 UTF-8 INI 语法（零外部依赖）
- `[display]`（必填）：`width_mm`、`height_mm`、`width_px`、`height_px`、可选 `display_id`；
- `[chksym]`（可选）：`measured_x_mm`、`measured_y_mm`、可选 `target_mm`（默认 `5.0`）；
- `[symbol]`（可多节）：`name`、`nominal_mm`、`drawn_px`；
- `[zoom]`（可多节）：`label`、`zoom_factor`、`hold_constant`、`nominal_symbol_mm`、`observed_symbol_mm`、`nominal_text_mm`、`observed_text_mm`；
- `[redraw]`（可多节）：`label`、`kind`（`route_monitoring`/`mariner_demand`）、`elapsed_ms`、可选 `mariner_informed`、`route_monitoring_continued`。
- 缺失文件、非正尺寸/像素/缩放因子、负重绘时长或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--physical-display-spec <file>`：加载并评估场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-physical-display`：输出 `format_physical_display_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--physical-display-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Physical Display` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+D`**（已全量核验 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Display Compliance Summary**：Chart Area（`W×H mm` + `>=270×270`）、Resolution（`res_x/res_y` vs `L_min = 864/s`）、`CHKSYM01`（`err_x/y <= 1.0 px`）、Overall Verdict（`PASS`/`FAIL`）及 Symbols / Zoom / Redraw 计数；
  2. **Checks Diagnostics Table**：精简列宽展示各 Symbol / Zoom / Redraw 检查行与状态，零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#203 一次双绿经验）
- `Physical Display` 面板及其**全部子控件**必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_physical_display`
覆盖：
1. `270×270 mm` 临界通过与 `< 270 mm` 失败；
2. `L = 864/s` 分辨率门禁（`270×270 mm @ 864×864 px -> 3.20 lines/mm` 通过、`863×864 px` 失败；大屏 `400×300 mm -> s=300, L_min=2.88 lines/mm`）；
3. 最小符号像素下限（`5.0 mm -> >= 16.0 px` 通过、`15.5 px` 失败）与 `CHKSYM01` ±1 物理像素临界；
4. 缩放尺寸守恒（放大恒定、缩小严禁变小、`observed < nominal` 失败）；
5. 重绘时间门禁（`route_monitoring` `4999 ms` 通过、`5000 ms` 失败；`mariner_demand` `6500 ms` 仅在通知海员且继续航线监控时 `PassWithNotice`，缺任一项失败）；
6. 畸形 INI 拒绝与 `format_physical_display_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_physical_display`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_physical_display$"`。
- CLI `--dump-physical-display` 退码 `0`，非法/缺失 `--physical-display-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_PHYSICAL_DISPLAY_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `pd_default_off.png`：默认折叠基线（零回归）；
  2. `pd_day_panel.png`：Day 调色板展开 `Physical Display` 面板；
  3. `pd_dusk_panel.png`：Dusk 调色板展开 `Physical Display` 面板；
  4. `pd_night_panel.png`：Night 调色板展开 `Physical Display` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
