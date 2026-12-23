# `IHO-S100-DATA-LIMITS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-DATA-LIMITS`
- **规范依据**：IHO S-98 Ed 2.0.0 §12.5（Limits of Data：§12.5.1 ENC 无数据区 `NODATA03`/`NODTA` 与 `"No ENC Available"` / `"Refer to official chart"` 永久提示；§12.5.2 官方/非官方 S-101 限界与单侧 `NONHODAT` 朝向规范化；§12.5.3 非 ENC S-100 产品独立 `show_no_data` / `show_non_official_boundary` 开关、产品视觉区分、格网内部 fill-value 豁免与全有或全无一致性）
- **基线提交**：`origin/main` = `87d73f9fcf1227c1290feb41931e7bb8dfc069c4`（`IHO-S100-OFFICIAL-PRIORITY` 正式 Closed，CI #197 `51349056627` 双绿：Ubuntu 99/99、Windows 94/94）
- **输入 BRIEF**：`/workspace/research/iho-s100-data-limits/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt 依赖）：
  - `include/s100/data_limits.hpp`
  - `src/core/data_limits.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_data_limits.cpp` → CTest **`s100_data_limits`**（原生）
  - `tests/test_viewer_data_limits.cpp` → CTest **`viewer_data_limits`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_data_limits$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** 全局 `mm_to_px`、符号/线型绘制、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`host_adapter.*`、`overscale_nodata.*`、`graphical_index.*`、`official_priority.*`、`language_selection.*`、`dual_fuel.*`、`projected_data.*`、`dataset_overlaps.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 99 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不改写既有 `overscale_nodata` 画布渲染循环，不向 `catalogues/` 写入任何新 SVG 资产。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/data_limits.hpp`）

所有符号置于 `namespace s100` 下，零 Qt 依赖：

```cpp
struct LimitsRect {
  double min_x{0.0};
  double min_y{0.0};
  double max_x{0.0};
  double max_y{0.0};
};

enum class BoundaryWinding : std::uint8_t {
  Clockwise = 1,        // S-101 exterior ring: right-hand diagonal hatch faces interior (non-official side)
  CounterClockwise = 2  // Inverted relative to interior; requires reversal for NONHODAT
};

struct DataLimitsViewport {
  LimitsRect bounds;
  bool has_waters{true};
};

struct EncCoverageRegion {
  std::string id;
  LimitsRect bounds;
};

struct NonOfficialChartRegion {
  std::string id;
  LimitsRect bounds;
  BoundaryWinding input_winding{BoundaryWinding::Clockwise};
};

struct NonEncProductLimitSpec {
  std::string product;                     // e.g. "S-102", "S-104", "S-111", "S-124", "S-129"
  bool is_gridded{false};                  // true for gridded coverages (S-102/S-104/S-111)
  bool limit_governance_enabled{true};     // §12.5.3 all-or-none consistency flag
  bool show_no_data{false};
  bool show_non_official_boundary{false};
  bool has_coverage_rect{false};
  LimitsRect coverage_bounds;
  bool has_non_official_data{false};
  std::size_t interior_fill_cell_count{0}; // Fill/nodata cells inside grid extent
};

struct DataLimitsScenario {
  DataLimitsViewport viewport;
  std::vector<EncCoverageRegion> official_enc_regions;
  std::vector<NonOfficialChartRegion> non_official_regions;
  std::vector<NonEncProductLimitSpec> non_enc_products;
};

struct NonOfficialBoundaryDirective {
  std::string region_id;
  std::string line_style;                  // "NONHODAT"
  BoundaryWinding input_winding{BoundaryWinding::Clockwise};
  BoundaryWinding normalized_winding{BoundaryWinding::Clockwise};
  bool orientation_reversed{false};
  bool stroke_on_non_official_side{true};
};

struct NonEncProductLimitAssessment {
  NonEncProductLimitSpec spec;
  std::string visual_style_token;          // Mutually distinct per product
  bool visible_in_viewport{false};
  bool has_exterior_no_data{false};
  bool emit_no_data_limit{false};
  bool emit_non_official_boundary{false};
  bool interior_fill_ignored{false};       // Gridded interior fill-value exemption
};

struct DataLimitsReport {
  double enc_coverage_ratio{0.0};          // Exact [0.0, 1.0] clipped union ratio
  bool has_enc_no_data{false};
  bool nodata_fill_active{false};
  std::string nodata_pattern;              // "NODATA03" when active
  std::string nodata_color_token;          // "NODTA" when active
  bool indication_no_enc_available{false}; // "No ENC Available"
  bool indication_refer_to_official{false};// "Refer to official chart"
  std::string refer_to_official_reason;
  std::vector<NonOfficialBoundaryDirective> nonhodat_boundaries;
  std::size_t reversed_boundary_count{0};
  std::vector<NonEncProductLimitAssessment> non_enc_assessments;
  std::size_t visual_style_collisions{0};
  bool all_or_none_consistent{true};
  std::string consistency_detail;
};

// Deterministic visual differentiation token for a non-ENC S-100 product.
std::string product_limit_visual_token(const std::string& product);

// Evaluates S-98 §12.5.1, §12.5.2, and §12.5.3 limits, indications, and governance.
DataLimitsReport evaluate_data_limits(const DataLimitsScenario& scenario);

// Zero-dependency UTF-8 INI loader for [viewport], [enc_region], [non_official_region], [product_limit].
bool parse_data_limits_spec_text(const std::string& text,
                                 DataLimitsScenario* out,
                                 std::string* error = nullptr);
bool load_data_limits_spec_file(const std::filesystem::path& path,
                                DataLimitsScenario* out,
                                std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-data-limits & CTest.
std::string format_data_limits_text(const DataLimitsReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 ENC 无数据区与强制提示（S-98 §12.5.1）
1. **精确矩形并集覆盖率**：对所有 `official_enc_regions` 与 `viewport.bounds` 求交集后，用确定性坐标离散扫描计算精确并集面积，得 `enc_coverage_ratio = covered_area / viewport_area`（范围 `[0.0, 1.0]`）。
2. **`NODATA03`/`NODTA` 填充**：当 `enc_coverage_ratio < 1.0 - 1e-9` 时：
   - `has_enc_no_data = true`，`nodata_fill_active = true`，`nodata_pattern = "NODATA03"`，`nodata_color_token = "NODTA"`；
   - 若 `viewport.has_waters == true`，触发永久提示 `indication_no_enc_available = true`（文本 `"No ENC Available"`）。
   - 若 `enc_coverage_ratio >= 1.0 - 1e-9`（全覆盖），则 `nodata_fill_active = false`，不触发 `"No ENC Available"`。
3. **`"Refer to official chart"` 提示**：满足以下任一条件即置 `indication_refer_to_official = true`：
   - 视口内存在至少一条可见 `NONHODAT` 边界（`!nonhodat_boundaries.empty()`）；
   - 视口内官方 ENC 覆盖率为 0（`enc_coverage_ratio <= 1e-9`）且存在可见的非官方数据或非 ENC S-100 产品数据（显示完全由非官方/非 ENC 数据组成）。

### 3.2 非官方 S-101 边界与单侧 `NONHODAT` 朝向规范化（S-98 §12.5.2）
- 对每个与 `viewport.bounds` 严格相交（交集面积 `> 0`）的 `NonOfficialChartRegion`，输出一条 `NonOfficialBoundaryDirective`：
  - `line_style = "NONHODAT"`；
  - **单侧朝向规则**：S-101 外环顺时针（`Clockwise`）时单侧斜线齿位于右侧即非官方数据内侧；若输入为 `CounterClockwise`，自动规范化为 `normalized_winding = Clockwise`，置 `orientation_reversed = true`（计入 `reversed_boundary_count`）并确保 `stroke_on_non_official_side = true`。

### 3.3 非 ENC S-100 产品独立限界治理（S-98 §12.5.3）
1. **产品视觉区分**：`product_limit_visual_token` 为各产品分配互不冲突的确定性视觉标识：
   - `S-102` → `LIM_S102_BATHY_DASH`
   - `S-104` → `LIM_S104_WL_DOT`
   - `S-111` → `LIM_S111_CURR_CHEVRON`
   - `S-124` → `LIM_S124_NAVWARN_FRAME`
   - `S-129` → `LIM_S129_UKC_HATCH`
   - 其他产品 → `LIM_<UPPER_ALNUM_PRODUCT>_CUSTOM`
   统计不同产品间的 token 碰撞数至 `visual_style_collisions`（支持产品集应为 `0`）。
2. **独立开关与格网内部 fill-value 豁免**：
   - 每个产品独立评估 `show_no_data` 与 `show_non_official_boundary`；
   - 格网产品（`is_gridded == true`，如 `S-102`/`S-104`/`S-111`）：格网范围内的内部 fill-value 单元（`interior_fill_cell_count > 0`）**不**划内部无数据边界，置 `interior_fill_ignored = true`；仅当视口存在位于 `coverage_bounds` 之外的缺口（`has_exterior_no_data == true`）且 `show_no_data == true` 且 `limit_governance_enabled == true` 时，`emit_no_data_limit = true`。
   - 若 `has_non_official_data == true && show_non_official_boundary == true && limit_governance_enabled == true`，置 `emit_non_official_boundary = true`。
3. **全有或全无一致性（All-or-None）**：
   - 若 `non_enc_products` 中同时存在 `limit_governance_enabled == true` 与 `limit_governance_enabled == false`，置 `all_or_none_consistent = false` 并在 `consistency_detail` 明确列出冲突产品；全部启用或全部关闭（或为空）时 `all_or_none_consistent = true`。

### 3.4 轻量 UTF-8 INI 场景语法（零外部依赖）
- 忽略空行与行首 `#` / `;` 注释行；
- `[viewport]`（必填）：`min_x`、`min_y`、`max_x`、`max_y`（满足 `max_x > min_x && max_y > min_y`）、可选 `has_waters`（默认 `true`）；
- `[enc_region]`（可多节）：`id`、`min_x`、`min_y`、`max_x`、`max_y`；
- `[non_official_region]`（可多节）：`id`、`min_x`、`min_y`、`max_x`、`max_y`、可选 `winding`（`cw`/`clockwise` 或 `ccw`/`counterclockwise`，默认 `cw`）；
- `[product_limit]`（可多节）：`product`、可选 `gridded`、`governance_enabled`（默认 `true`）、`show_no_data`、`show_non_official_boundary`、`min_x`/`min_y`/`max_x`/`max_y`、`has_non_official_data`、`interior_fill_cells`。
- 缺失 `[viewport]`、非法矩形坐标、非法枚举或未知节名时返回 `false` 并填充 `error`。

### 3.5 确定性文本报告（`format_data_limits_text`）
包含清晰分段：
1. 摘要头：`ENC Coverage`, `NODATA03/NODTA`, `Indication [No ENC Available]`, `Indication [Refer to official chart]`, `NONHODAT Boundaries`, `Reversed Orientations`, `Non-ENC All-or-None Consistency`, `Visual Style Collisions`；
2. `NONHODAT Boundaries` 与 `Non-ENC Product Limits (§12.5.3)` 两段确定性明细。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--data-limits-spec <file>`：加载场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-data-limits`：输出 `format_data_limits_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--data-limits-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Data Limits` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+B`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **ENC Coverage & Indications Summary**：`ENC Coverage` 百分比、`NODATA03/NODTA` 状态、`"No ENC Available"` 与 `"Refer to official chart"` 提示状态、`NONHODAT` 边界与反转计数、§12.5.3 全有或全无一致性状态；
  2. **Product Limits & Toggles Table**：精简列宽展示 S-101（Official / Non-Official `NONHODAT`）与各非 ENC 产品（`S-102`、`S-104`、`S-111`、`S-124` 等）的独立样式标识、`No-Data` 开关、`Non-Off` 开关及格网内部 fill-value 豁免状态，零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#197 一次双绿经验）
- `Data Limits` 面板及其**全部子控件**（`QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_data_limits`
覆盖：
1. ENC 全覆盖（无 `NODATA03`、无 `"No ENC Available"`）；
2. 涉水部分/零 ENC 覆盖 → `NODATA03`/`NODTA` + `"No ENC Available"`；
3. 非官方 S-101 区域可见 → `NONHODAT` + `"Refer to official chart"`，含 `CounterClockwise` 反向输入自动反转为 `Clockwise` 并记录 `orientation_reversed == true`；
4. 画面仅由非官方/非 ENC 数据组成 → `"Refer to official chart"`；
5. 非 ENC 产品独立 `show_no_data` / `show_non_official_boundary` 开关、各产品视觉标识零碰撞（`visual_style_collisions == 0`）、格网产品内部 fill-value 豁免（`interior_fill_ignored == true`）、全有或全无一致性检查（一致与冲突双分支）；
6. INI 合法/非法解析路径与 `format_data_limits_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_data_limits`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_data_limits$"`。
- CLI `--dump-data-limits` 退码 `0`，非法/缺失 `--data-limits-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_DATA_LIMITS_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `dl_default_off.png`：默认折叠基线（零回归）；
  2. `dl_day_panel.png`：Day 调色板展开 `Data Limits` 面板；
  3. `dl_dusk_panel.png`：Dusk 调色板展开 `Data Limits` 面板；
  4. `dl_night_panel.png`：Night 调色板展开 `Data Limits` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
