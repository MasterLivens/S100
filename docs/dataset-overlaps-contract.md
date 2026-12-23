# `IHO-S100-DATASET-OVERLAPS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-DATASET-OVERLAPS`
- **规范依据**：IHO S-98 Ed 2.0.0 §20.3（*Dataset overlaps and gaps*）与 Annex E Table 11 比例尺波段
- **基线提交**：`origin/main` = `83084788228b9dd11bca5d90b4d1dda5c1e28fe3`（`IHO-S100-CONTEXT-PARAMETERS` 正式 Closed，CI #192 `51321216216` 双绿：Ubuntu 89/89、Windows 84/84）
- **输入 BRIEF**：`/workspace/research/iho-s100-dataset-overlaps/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt 依赖）：
  - `include/s100/dataset_overlaps.hpp`
  - `src/core/dataset_overlaps.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_dataset_overlaps.cpp` → CTest **`s100_dataset_overlaps`**（原生）
  - `tests/test_viewer_dataset_overlaps.cpp` → CTest **`viewer_dataset_overlaps`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_dataset_overlaps$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **只读**访问既有模块与 `catalogues/`，**严禁修改** `catalogues/` 下任何文件；
- **不得修改** 全局 `mm_to_px`、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`include/s100/dataset_selection.hpp`、`include/s100/dataset_masks.hpp`、`include/s100/overscale_nodata.hpp`、`include/s100/enhanced_safety_contour.hpp`、`include/s100/water_level_adjustment.hpp`、`include/s100/catalogue_registry.hpp`、`include/s100/context_parameters.hpp` 或既有海图绘制管线（可只读调用 `s100::scale_bands(...)`）；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 89 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不改写主海图渲染管线的实时多图元裁剪/遮罩算法（已由 `dataset_masks` / `dataset_render_plan` 覆盖）；
- 不涉及 ENC 自动裁剪或编辑数据文件；
- 不涉及 S-57 双燃料重叠特殊处理。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/dataset_overlaps.hpp`）

所有符号置于 `namespace s100` 下，零 Qt 依赖：

```cpp
inline constexpr double kEncOverlapBufferMetres = 5.0;

struct OverlapDatasetEntry {
  std::string dataset_id;
  std::string product;        // normalized uppercase, e.g. "S-101", "S-102", "S-104", "S-111", "S-124"
  std::string producer_code;  // e.g. "GB", "FR", "US"
  std::optional<std::uint64_t> minimum_display_scale;
  std::uint64_t optimum_display_scale{0};
  int edition{1};
  int update_number{0};
  bool used_for_wla{false};   // S-98 §20.3: S-102/S-104 used for Water Level Adjustment
  Bounds bounds;              // WGS84 west/south/east/north, valid = true
};

enum class OverlapStatus : std::uint8_t {
  BufferAllowed = 1,     // ENC same-scale overlap <= 5.0 m (no indication)
  PermanentOverlap = 2,  // ENC > 5.0 m, or WLA-active S-102/S-104 overlap -> permanent "overlap" + single winner
  OnDemandOverlap = 3    // Non-ENC (or non-WLA S-102/S-104) same-scale overlap -> on-demand "Overlap in <PRODUCT> data"
};

enum class OverlapIndicationKind : std::uint8_t {
  None = 0,
  Permanent = 1,   // text = "overlap"
  OnDemand = 2     // text = "Overlap in <PRODUCT> data"
};

struct OverlapPairAssessment {
  std::string product;
  std::string dataset_a;
  std::string dataset_b;
  std::vector<int> shared_scale_bands;
  Bounds overlap_bounds;
  double overlap_width_m{0.0};
  double overlap_height_m{0.0};
  double penetration_depth_m{0.0};  // min(overlap_width_m, overlap_height_m)
  bool wla_exception{false};
  OverlapStatus status{OverlapStatus::BufferAllowed};
  OverlapIndicationKind indication_kind{OverlapIndicationKind::None};
  std::string indication_text;      // "", "overlap", or "Overlap in <PRODUCT> data"
  std::string selected_dataset_id;  // non-empty for PermanentOverlap
  std::string suppressed_dataset_id;// non-empty for PermanentOverlap
};

struct OverlapAnalysisReport {
  std::vector<OverlapDatasetEntry> datasets;
  std::vector<OverlapPairAssessment> overlaps;
  std::vector<std::string> permanent_indications;  // deduplicated, e.g. {"overlap"}
  std::vector<std::string> on_demand_indications;  // deduplicated sorted, e.g. {"Overlap in S-111 data", "Overlap in S-124 data"}
  std::size_t suppressed_non_enc_gaps{0};
  std::size_t suppressed_cross_product_overlaps{0};
  std::size_t suppressed_cross_scale_overlaps{0};
};

// Computes WGS84 intersection bounds and metric dimensions at mid-latitude.
// Returns false if `a` and `b` have no positive-area overlap.
bool compute_overlap_metrics_m(const Bounds& a,
                               const Bounds& b,
                               Bounds* intersection_out,
                               double* width_m_out,
                               double* height_m_out,
                               double* depth_m_out);

// Evaluates S-98 §20.3 overlaps, single-dataset selection, and non-indication suppressions.
OverlapAnalysisReport analyze_dataset_overlaps(const std::vector<OverlapDatasetEntry>& datasets);

// Parses lightweight INI scenario text / file (zero external dependencies).
bool parse_overlap_spec_text(const std::string& text,
                             std::vector<OverlapDatasetEntry>* out,
                             std::string* error = nullptr);

bool load_overlap_spec_file(const std::filesystem::path& path,
                            std::vector<OverlapDatasetEntry>* out,
                            std::string* error = nullptr);

// Deterministic plain-text summary for CLI --dump-overlaps and CTest assertions.
std::string format_dataset_overlaps_text(const OverlapAnalysisReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 同比例尺判定与米制侵入深度
1. **比例尺波段**：直接只读调用 `s100::scale_bands(d.minimum_display_scale, d.optimum_display_scale)`（`dataset_selection.hpp` Annex E Table 11）。两数据集存在至少一个共同波段即判定为同比例尺范围；无共同波段（或任一无效）归入 `suppressed_cross_scale_overlaps`（不产生指示）。
2. **米制侵入深度计算（`compute_overlap_metrics_m`）**：
   - 交集矩形 `west = max(a.west, b.west)`, `east = min(a.east, b.east)`, `south = max(a.south, b.south)`, `north = min(a.north, b.north)`；
   - 仅当 `east > west && north > south` 时存在正面积重叠；
   - 中点纬度 `mid_lat_rad = ((south + north) * 0.5) * (pi / 180.0)`；
   - `height_m = (north - south) * 111320.0`；
   - `width_m = (east - west) * 111320.0 * std::max(0.0, std::cos(mid_lat_rad))`；
   - `penetration_depth_m = std::min(width_m, height_m)`。

### 3.2 S-98 §20.3 重叠分类与单数据集选择
对每一对无序数据集 `(i, j)`（先按 `dataset_id` 确定性排序后配对）：
1. **跨产品**：`a.product != b.product`：
   - 若存在正面积地理重叠 → `suppressed_cross_product_overlaps++`，**零指示**（S-98 §20.3 跨产品重叠免报）。
2. **同产品但无交集**：
   - 若为非 ENC 产品（`product != "S-101"`）且共享比例尺波段 → `suppressed_non_enc_gaps++`，**零指示**（S-98 §20.3 非 ENC 覆盖缝隙免报）。
3. **同产品且正面积重叠，但无共享比例尺波段**：
   - `suppressed_cross_scale_overlaps++`，**零指示**。
4. **同产品、共享比例尺波段且正面积重叠**：
   - **ENC（`product == "S-101"`）**：
     - `penetration_depth_m <= kEncOverlapBufferMetres (5.0 m)` → `status = BufferAllowed`，`indication_kind = None`，不产生 `"overlap"` 指示；
     - `penetration_depth_m > 5.0 m` → `status = PermanentOverlap`，`indication_kind = Permanent`，`indication_text = "overlap"`，执行确定性单选。
   - **S-102 / S-104 WLA 例外**（`(product == "S-102" || product == "S-104") && a.used_for_wla && b.used_for_wla`）：
     - `wla_exception = true`，`status = PermanentOverlap`，`indication_kind = Permanent`，`indication_text = "overlap"`，执行确定性单选。
   - **其他非 ENC 产品**（`S-111`、`S-124` 或未同时启用 WLA 的 `S-102`/`S-104`）：
     - `status = OnDemandOverlap`，`indication_kind = OnDemand`，`indication_text = "Overlap in " + product + " data"`（如 `"Overlap in S-111 data"`、`"Overlap in S-124 data"`）。
5. **确定性单数据集胜出规则（用于 `PermanentOverlap`）**：
   按以下优先级选出唯一 `selected_dataset_id`，另一方记为 `suppressed_dataset_id`：
   1. 更大比例尺（即更小的正数 `optimum_display_scale` 分母）；
   2. 更高的 `edition`；
   3. 更高的 `update_number`；
   4. 字典序更小的 `dataset_id`。

### 3.3 轻量场景文件语法（零外部依赖）
- 忽略空行与 `#` / `;` 注释行；
- 每个 `[dataset]` 节定义一个 `OverlapDatasetEntry`，键名大小写不敏感：
  - `id`（必填）、`product`（必填，规范化大写）、`producer`（可选）、`min_scale`（可选整数）、`opt_scale`（必填正整数）、`edition`（可选，默认 `1`）、`update`（可选，默认 `0`）、`used_for_wla`（可选 `true`/`false`/`1`/`0`，默认 `false`）、`bounds = west, south, east, north`（必填，要求 `east > west && north > south` 且在 WGS84 合法范围内）。
- 无法打开、缺少必填字段、数值/包络非法或有效数据集数为 0 时返回 `false` 并填充明确 `error`。

### 3.4 确定性文本报告（`format_dataset_overlaps_text`）
包含清晰分段：
1. 摘要头：`Datasets: <D>`, `Evaluated Overlaps: <N>`, `Permanent Indications: <P>`, `On-Demand Indications: <O>`；
2. `Permanent Indications` 列表（无则 `(none)`，有则列出 `"overlap"`）；
3. `On-Demand Indications` 列表（无则 `(none)`，有则逐行输出如 `Overlap in S-111 data`）；
4. `Overlap Assessments` 逐对明细：`Product | Pair (A vs B) | Depth (m) | Status | Indication | Selected / Suppressed`；
5. `Non-Indication Suppressions (S-98 §20.3)`：`Non-ENC Gaps: <G>`, `Cross-Product Overlaps: <C>`, `Cross-Scale Overlaps: <S>`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--overlap-spec <file>`：加载数据集重叠场景文件；缺失参数、文件不存在或格式非法时写明确错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-overlaps`：将 `format_dataset_overlaps_text(...)` 输出至 `stdout` 并以退码 **`0`** 退出（若 `--overlap-spec` 非法仍以退码 `2` 退出）。

### 4.2 右侧默认折叠 `Dataset Overlaps` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+O`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Indications（永久 / 按需指示）**：醒目列出永久指示 `"overlap"`（含 ENC / WLA 单选胜出与抑制说明）及按需指示 `"Overlap in ??? data"`；
  2. **Overlap Analysis（配对与免报明细）**：紧凑表格展示 `Product`、`Pair`、`Depth(m)`、`Status`、`Winner`，下方注明非 ENC 缝隙、跨产品与跨比例尺免报计数。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#192 一次双绿经验）
- `Dataset Overlaps` 面板及其**全部子控件**（含 `QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式调用 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表，杜绝 Windows 原生 `QWindows11Style` 亮白背景或表头溢出。
- 面板 `setVisible(true)` 时必须**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`，保证右侧面板贴紧右缘无白边。
- **Day / Dusk / Night 亮度分级断言**：
  - `dusk_panel_luma < day_panel_luma - 20.0`；
  - `night_panel_luma < dusk_panel_luma`；
  - `night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_dataset_overlaps`
覆盖：
1. ENC 同比例尺侵入深度 `<= 5.0 m`（如 `~3.5 m`）→ `BufferAllowed`，零永久 `"overlap"`；
2. ENC 同比例尺侵入深度 `> 5.0 m`（如 `~120 m`）→ `PermanentOverlap` + 永久 `"overlap"` + 确定性单数据集胜出与抑制；
3. 非 ENC（`S-111`、`S-124`）同比例尺重叠 → `OnDemandOverlap` + `"Overlap in S-111 data"` / `"Overlap in S-124 data"`；
4. `S-102` 与 `S-104` 标记 `used_for_wla = true` 同比例尺重叠 → `PermanentOverlap`（`wla_exception = true`）+ 永久 `"overlap"` + 单选胜出；
5. 非 ENC 覆盖缝隙（`suppressed_non_enc_gaps > 0`）、跨产品不同制作方重叠（`suppressed_cross_product_overlaps > 0`）、跨比例尺波段重叠（`suppressed_cross_scale_overlaps > 0`）均产生**零指示**；
6. 合法与非法场景文件解析错误路径及 `format_dataset_overlaps_text` 确定性文本输出断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_dataset_overlaps`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_dataset_overlaps$"`。
- CLI `--dump-overlaps` 退码 `0`（`stdout` 含 `overlap`、`Overlap in S-111 data`、`BUFFER_OK`、胜出数据集及免报统计），非法/缺失 `--overlap-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_OVERLAPS_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `ovl_default_off.png`：默认折叠基线（零回归）；
  2. `ovl_day_panel.png`：Day 调色板展开 `Dataset Overlaps` 面板（显示永久 `"overlap"`、按需 `"Overlap in S-111 data"`、配对表格与免报摘要）；
  3. `ovl_dusk_panel.png`：Dusk 调色板展开 `Dataset Overlaps` 面板；
  4. `ovl_night_panel.png`：Night 调色板展开 `Dataset Overlaps` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
