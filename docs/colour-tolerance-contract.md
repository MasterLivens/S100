# `IHO-S100-COLOUR-TOLERANCE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-COLOUR-TOLERANCE`
- **规范依据**：IHO S-98 Ed 2.0.0 §19.3.6（*Colour conversion tolerances and tests*：§19.3.6.1 CIE 1976 `L*u*v*` 最亮白参考点转换、三项硬公差 `ΔE* >= 10` / `Δ(u*,v*) <= 16` 或 `<= 8` / `ΔL ±20%` 与黑色 `<= 0.52 cd/m²`、**Table 7** 四组公差例外与 `tabular ΔE* < 20` 豁免、§19.3.6.1 Note Night 调色板不适用豁免政策，及 §19.3.6.2 仪器化校准验证测试）
- **基线提交**：`origin/main` = `3ed50aefafe46a767157112955dd324e557b4e02`（`IHO-S100-IMPORT-SSE` 正式 Closed，CI #202 `51505302782` 双绿：Ubuntu 109/109、Windows 104/104）
- **输入 BRIEF**：`/workspace/research/iho-s100-colour-tolerance/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/colour_tolerance.hpp`
  - `src/core/colour_tolerance.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_colour_tolerance.cpp` → CTest **`s100_colour_tolerance`**（原生）
  - `tests/test_viewer_colour_tolerance.cpp` → CTest **`viewer_colour_tolerance`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_colour_tolerance$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件（仅允许只读解析 `catalogues/S-101/PC_2.0.0/ColorProfiles/colorProfile.xml`）；
- **不得修改** `security/`、全局 `mm_to_px`、任何符号/线型/海图绘制逻辑、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`pick.*`、`sysdb.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 109 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不实现真实硬件分光光度计/色度计串口采集、不写入 ICC/LUT 驱动、不改写既有 `display_calibration.*` 的 20 格测试图逻辑。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/colour_tolerance.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class ColourTolerancePalette : std::uint8_t {
  Day = 1,
  Dusk = 2,
  Night = 3   // §19.3.6.1 Note: L*u*v* tolerances Not Applicable
};

enum class CalibrationTestMethod : std::uint8_t {
  IntegratedSystem = 1,   // Δ(u*, v*) <= 16.0
  IndependentMonitor = 2  // Δ(u*, v*) <= 8.0
};

enum class PairwiseExemptionReason : std::uint8_t {
  None = 0,
  Table7 = 1,
  TabularDeltaEBelow20 = 2
};

enum class ColourToleranceVerdict : std::uint8_t {
  Pass = 1,
  Fail = 2,
  NotApplicableNight = 3
};

struct CieXyL {
  double x{0.0};
  double y{0.0};
  double L{0.0};  // cd/m^2 (Y = L)
};

struct CieLuv {
  double L_star{0.0};
  double u_star{0.0};
  double v_star{0.0};
  double u_prime{0.0};
  double v_prime{0.0};
};

struct Table7ExceptionPair {
  const char* token_a{""};
  const char* token_b{""};
  double tabular_delta_e_ref{0.0};
};

struct ColourSampleSpec {
  std::string token;
  CieXyL defined;
  CieXyL measured;
  bool is_black{false};  // True if explicit or defined.L == 0.0 or token == "CHBLK"
};

struct ColourToleranceScenario {
  ColourTolerancePalette palette{ColourTolerancePalette::Day};
  CalibrationTestMethod method{CalibrationTestMethod::IntegratedSystem};
  std::string display_id;
  std::string white_ref_token; // Optional; auto-selects max defined.L white/brightest token when empty
  std::string color_profile_path; // Optional read-only S-101 colorProfile.xml path
  std::vector<ColourSampleSpec> samples;
};

struct TokenToleranceResult {
  std::string token;
  bool is_black{false};
  CieLuv defined_luv;
  CieLuv measured_luv;
  double delta_uv{0.0};
  double delta_e{0.0};
  double luminance_error_pct{0.0}; // For non-black tokens
  double max_delta_uv_allowed{16.0};
  bool chroma_pass{true};
  bool luminance_pass{true};
  bool overall_pass{true};
};

struct PairwiseDeltaEResult {
  std::string token_a;
  std::string token_b;
  double tabular_delta_e{0.0};
  double measured_delta_e{0.0};
  PairwiseExemptionReason exemption{PairwiseExemptionReason::None};
  bool pass{true};
};

struct ColourToleranceReport {
  ColourTolerancePalette palette{ColourTolerancePalette::Day};
  CalibrationTestMethod method{CalibrationTestMethod::IntegratedSystem};
  std::string display_id;
  std::string white_ref_token;
  CieXyL white_ref_defined;
  double max_delta_uv_allowed{16.0};
  bool night_not_applicable{false};
  ColourToleranceVerdict verdict{ColourToleranceVerdict::Pass};
  std::vector<TokenToleranceResult> token_results;
  std::vector<PairwiseDeltaEResult> pairwise_results;
  std::size_t token_pass_count{0};
  std::size_t token_fail_count{0};
  std::size_t pairwise_pass_count{0};
  std::size_t pairwise_fail_count{0};
  std::size_t pairwise_exempt_count{0};
  double worst_delta_uv{0.0};
  double worst_luminance_error_pct{0.0};
  double min_tested_pairwise_delta_e{0.0}; // 0 if no non-exempt pair
  bool has_tested_pairwise{false};
};

// Validates CIE xyL coordinates (denominator -2x + 12y + 3 > 0, x>=0, y>=0, L>=0).
bool cie_xyl_to_uv_prime(const CieXyL& xyl, double* u_prime, double* v_prime);
std::optional<CieLuv> cie_xyl_to_luv(const CieXyL& xyl, const CieXyL& white_ref);
double cie_luv_delta_uv(const CieLuv& a, const CieLuv& b);
double cie_luv_delta_e(const CieLuv& a, const CieLuv& b);

// S-98 Table 7 tolerance exceptions (symmetric lookup).
const std::vector<Table7ExceptionPair>& table7_tolerance_exceptions();
bool is_table7_exception_pair(const std::string& token_a, const std::string& token_b);

// Read-only loader for S-101 ColorProfiles/colorProfile.xml palette defined CIE xyL entries.
bool load_s101_color_profile_defined_xyl(const std::filesystem::path& xml_path,
                                         ColourTolerancePalette palette,
                                         std::vector<ColourSampleSpec>* out_samples,
                                         std::string* error = nullptr);

// Evaluates S-98 §19.3.6.1 tolerances & §19.3.6.2 instrumental calibration verification.
bool evaluate_colour_tolerance(const ColourToleranceScenario& scenario,
                               ColourToleranceReport* out,
                               std::string* error = nullptr);

// Zero-dependency UTF-8 INI loader for [meta] and [sample].
bool parse_colour_tolerance_spec_text(const std::string& text,
                                      ColourToleranceScenario* out,
                                      std::string* error = nullptr);
bool load_colour_tolerance_spec_file(const std::filesystem::path& path,
                                     ColourToleranceScenario* out,
                                     std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-colour-tolerance & CTest.
std::string format_colour_tolerance_text(const ColourToleranceReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 CIE 1976 `L*u*v*` 与最亮白参考点（S-98 §19.3.6.1）
1. `u' = 4x / (-2x + 12y + 3)`、`v' = 9y / (-2x + 12y + 3)`；分母 `<= 0`、负坐标或负亮度一律返回错误。
2. **参考白点 `(Y0, u0', v0')`**：必须取当前色表中**定义亮度 `L` 最大的白色/最亮 token**（如 S-101 Day 色表 `CHWHT`/`DEPDW`/`UIBCK` `L = 80 cd/m²`），而非显示器白点；若 `white_ref_token` 非空，必须匹配已加载样本且 `defined.L > 0`，否则报错。
3. 标准 CIE 1976 `L*`：`yr = Y / Y0`；`Y <= 0` 时 `L* = 0`；`yr > 216.0 / 24389.0` 时 `L* = 116 * cbrt(yr) - 16`，否则 `L* = (24389.0 / 27.0) * yr`；`u* = 13 * L* * (u' - u0')`、`v* = 13 * L* * (v' - v0')`。

### 3.2 S-98 Table 7 公差例外与三项硬公差裁决（§19.3.6.1 & §19.3.6.2）
1. **Table 7 四组对称例外**：
   - `DEPMD` ↔ `{CHWHT, DEPDW, UIBCK}`（11）
   - `CHBRN` ↔ `{ADINF}`（14）
   - `DEPMS` ↔ `{DEPVS, UIAFD}`（17）
   - `DEPMD` ↔ `{CHGRF, NODTA}`（18）
2. **Rule 1（两两区分度 `ΔE* >= 10.0`）**：对所有 `i < j`，用定义值算 `tabular_delta_e`；属于 Table 7 或 `tabular_delta_e < 20.0` 标 `Exempt`（`Table7` / `TabularDeltaEBelow20`）；其余要求 `measured_delta_e >= 10.0`。
3. **Rule 2（定义色 vs 实测色 `Δ(u*, v*)`）**：`IntegratedSystem` 要求 `<= 16.0`；`IndependentMonitor` 要求 `<= 8.0`。
4. **Rule 3（亮度公差 `ΔL`）**：
   - 普通非黑 token（`defined.L > 0` 且 `!is_black`）：`|measured.L - defined.L| <= 0.20 * defined.L`（±20%）；
   - 黑色 token（`is_black || defined.L == 0.0 || token == "CHBLK"`）：要求 `measured.L <= 0.52`（`cd/m²`）。
5. **Night 调色板豁免（§19.3.6.1 Note）**：`palette == Night` 时仍计算全部诊断数值供参考，但置 `night_not_applicable = true`、`verdict = NotApplicableNight`，不产生误报失败。

### 3.3 轻量 UTF-8 INI 与只读 `colorProfile.xml` 加载
- `[meta]`：`palette`（`Day`/`Dusk`/`Night`）、`method`（`integrated`/`independent`）、可选 `white_ref_token`、`display_id`、`color_profile`（相对或绝对路径，只读加载定义色，`measured` 默认等于 `defined` 可由同名 `[sample]` 覆盖）；
- `[sample]`（可多节）：`token`、`defined_x`/`defined_y`/`defined_L`、`measured_x`/`measured_y`/`measured_L`、可选 `is_black`。
- 缺失文件、非法枚举/数值、零样本、分母 `<= 0` 或负亮度返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--colour-tolerance-spec <file>`：加载并评估场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-colour-tolerance`：输出 `format_colour_tolerance_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--colour-tolerance-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Colour Tolerance` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+V`**（已核实 `src/viewer/main.cpp` 空闲；注：BRIEF 原建议 `Ctrl+Shift+T` 已被 `ts_shortcut` 占用，位于 `src/viewer/main.cpp:6465`，故正式冻结为 `Ctrl+Shift+V`）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Calibration Summary**：Palette、Method（`Integrated <=16` / `Independent <=8`）、White Ref（token + `Y0`）、Verdict（`PASS`/`FAIL`/`N/A (Night)`）、Token Pass/Fail、Pairwise Pass/Fail/Exempt、最差 `Δ(u*,v*)` / `ΔL%` / 最小受检 `ΔE*`；
  2. **Token & Pairwise Diagnostics Table**：精简列宽展示关键 token 与受检/豁免/失败配对诊断，零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#202 一次双绿经验）
- `Colour Tolerance` 面板及其**全部子控件**必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_colour_tolerance`
覆盖：
1. `xyL -> L*u*v*` 数值精度、最亮白参考点自动选取与显式指定；
2. Table 7 全部 4 组例外配对双向豁免与 `tabular ΔE* < 20` 豁免；
3. 受检配对 `measured ΔE* < 10` 失败、`>= 10` 通过；
4. `Integrated (<=16)` vs `Independent (<=8)` 边界（如 `Δ(u*,v*) ≈ 12` 在 Integrated 通过、Independent 失败）；
5. 亮度 `±20%` 边界与黑色 `<= 0.52 cd/m²`（`0.52` 通过、`0.53` 失败）；
6. `Night` 调色板 `NotApplicableNight` 政策；
7. 真实仓库 `catalogues/S-101/PC_2.0.0/ColorProfiles/colorProfile.xml` Day 色表只读自检（零偏移实测全通过且 Table 7 例外正确豁免）；
8. 畸形 INI 拒绝与 `format_colour_tolerance_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_colour_tolerance`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_colour_tolerance$"`。
- CLI `--dump-colour-tolerance` 退码 `0`，非法/缺失 `--colour-tolerance-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_COLOUR_TOLERANCE_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `ct_default_off.png`：默认折叠基线（零回归）；
  2. `ct_day_panel.png`：Day 调色板展开 `Colour Tolerance` 面板；
  3. `ct_dusk_panel.png`：Dusk 调色板展开 `Colour Tolerance` 面板；
  4. `ct_night_panel.png`：Night 调色板展开 `Colour Tolerance` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
