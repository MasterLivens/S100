# `IHO-S100-IMAGERY-GRIDDED-DATA` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-IMAGERY-GRIDDED-DATA`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 8 — *Imagery and Gridded Data***（`§8-4`、`§8-5`、`§8-6`、`§8-7`、`§8-8`、`§8-9`、`§8-13` 与规范性附录 **Appendix 8-A Abstract Test Suite** 8-A-1～8-A-8：`S100_IF_Collection` 集合元数据、四类空间结构 `S100_IF_PointSet` / `S100_IF_PointCoverage` / `S100_IF_TINCoverage`（含重心插值）/ `S100_IF_GridCoverage`（含规则与四叉树可变像元格网）、`§8-7.7` 三组核心枚举与禁用值拦截、`§8-6` 分块方案、`§8-8` 空间参考分类、`§8-13` 要素导向影像与 `Appendix 8-A` 一致性摘要）
- **基线提交**：`origin/main` = `e7daeb5a5de6fb3b9542143d7fb1a50cc56686df`（`IHO-S100-GFM` 正式 Closed，CI #219 `52491639756` 双绿：Ubuntu 141/141、Windows 89/89 + 47 viewer = 136/136）
- **输入 BRIEF**：`/workspace/research/iho-s100-imagery-gridded-data/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `coverage.*` / `hdf5_product.*` 面向 S-102/Part 10c，`imagery_gridded_metadata.*` 覆盖 Part 4b，`spatial_schema.*` 覆盖 Part 7，`gfm.*` 覆盖 Part 3；
- 本刀作为完全独立的正交模块落地 **S-100 Part 8 通用影像与格网数据空间模型与覆盖校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/imagery_gridded_data.hpp`
  - `src/core/imagery_gridded_data.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_imagery_gridded_data.cpp` → CTest **`s100_imagery_gridded_data`**（原生）
  - `tests/test_viewer_imagery_gridded_data.cpp` → CTest **`viewer_imagery_gridded_data`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_imagery_gridded_data$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `coverage.*`、`hdf5_product.*`、`imagery_gridded_metadata.*`、`gfm.*`、`spatial_schema.*`、`core_metadata.*`、`gml_data_format.*`、`data_protection_permits.*`、`crs.*`、`data_quality.*`、`iso8211.*`、`nav_warning.*`、`feature_catalogue.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 141 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/imagery_gridded_data.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class IgdIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class IgdVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class IgdMemberKind : std::uint8_t {
  PointSet = 1,
  PointCoverage = 2,
  TinCoverage = 3,
  GridCoverage = 4
};

enum class IgdGridKind : std::uint8_t {
  RegularGrid = 1,
  VariableCellQuadTree = 2,
  GeoreferenceableGrid = 3
};

enum class IgdSpatialRefKind : std::uint8_t {
  Georectified = 1,
  Georeferenced = 2,
  Georeferenceable = 3
};

// Table 8-11 CV_CommonPointRule (Start & End prohibited in S-100 Ed. 5.2.0)
enum class IgdCommonPointRule : std::uint8_t {
  Unspecified = 0,
  Average = 1,
  Low = 2,
  High = 3,
  All = 4,
  Start = 5, // Prohibited
  End = 6    // Prohibited
};

// Table 8-12 CV_SequenceType (Only Linear and Morton allowed on S100_IF_Grid)
enum class IgdSequenceType : std::uint8_t {
  Unspecified = 0,
  Linear = 1,
  Boustrophedonic = 2,
  CantorDiagonal = 3,
  Spiral = 4,
  Morton = 5,
  Hilbert = 6
};

// Table 8-13 S100_CV_InterpolationMethod (Linear, Quadratic, Cubic, LostArea prohibited)
enum class IgdInterpolationMethod : std::uint8_t {
  Unspecified = 0,
  NearestNeighbor = 1,
  Linear = 2,      // Prohibited
  Quadratic = 3,   // Prohibited
  Cubic = 4,       // Prohibited
  Bilinear = 5,
  Biquadratic = 6,
  Bicubic = 7,
  LostArea = 8,    // Prohibited
  Barycentric = 9,
  Discrete = 10
};

enum class IgdTilingSchemeKind : std::uint8_t {
  SimpleGrid = 1,
  VariableDensitySimpleGrid = 2,
  VariableTileSize = 3,
  PolygonalTiles = 4
};

enum class IgdFeatureOrientedMode : std::uint8_t {
  None = 0,
  SingleFeatureCode = 1,
  CompositeMultiFeature = 2
};

struct IgdRangeField {
  std::string name;
  std::string data_type;
};

struct IgdPoint3D {
  double x{0.0};
  double y{0.0};
  double z{0.0};
};

struct IgdPointValuePair {
  IgdPoint3D point;
  std::vector<std::string> values; // Must match range_type.size()
};

struct IgdTinTriangle {
  std::size_t v0{0};
  std::size_t v1{0};
  std::size_t v2{0};
};

struct IgdPointSet {
  std::string id;
  std::string crs_id; // Optional override; must match collection CRS if non-empty
  std::vector<IgdPoint3D> points; // >= 1
};

struct IgdPointCoverage {
  std::string id;
  std::vector<IgdRangeField> range_type; // >= 1
  IgdCommonPointRule common_point_rule{IgdCommonPointRule::Average};
  IgdInterpolationMethod interpolation{IgdInterpolationMethod::Discrete};
  std::string domain_extent; // Optional (0..1)
  std::vector<IgdPointValuePair> pairs; // >= 1
  IgdFeatureOrientedMode feature_oriented_mode{IgdFeatureOrientedMode::None};
  std::string feature_code_attribute;
};

struct IgdTinCoverage {
  std::string id;
  std::vector<IgdRangeField> range_type; // >= 1
  IgdCommonPointRule common_point_rule{IgdCommonPointRule::Average};
  IgdInterpolationMethod interpolation{IgdInterpolationMethod::Barycentric};
  std::vector<IgdPoint3D> vertices; // >= 3
  std::vector<IgdTinTriangle> triangles; // >= 1; distinct valid vertex indices
};

struct IgdGridCoverage {
  std::string id;
  IgdGridKind grid_kind{IgdGridKind::RegularGrid};
  IgdSpatialRefKind spatial_ref_kind{IgdSpatialRefKind::Georectified};
  int dimension{2}; // >= 2 (2D / 3D)
  std::vector<std::string> axis_names;    // size == dimension
  std::vector<std::int64_t> extent_low;   // size == dimension
  std::vector<std::int64_t> extent_high;  // size == dimension, low[d] <= high[d]
  IgdSequenceType sequencing_rule{IgdSequenceType::Linear};
  std::vector<std::string> scan_direction; // e.g. "+x", "+y" (size == dimension when provided)
  std::vector<std::int64_t> start_sequence; // size == dimension when provided
  std::vector<IgdRangeField> range_type;   // >= 1
  IgdCommonPointRule common_point_rule{IgdCommonPointRule::Average};
  IgdInterpolationMethod interpolation{IgdInterpolationMethod::Bilinear};
  std::string interpolation_parameters;    // Applicable only to Biquadratic / Bicubic
  bool has_missing_values{false};
  std::string fill_value;                  // Required when has_missing_values == true on RegularGrid
  // Georectified affine transform:
  std::vector<double> origin;              // size == dimension when Georectified
  std::vector<std::vector<double>> offset_vectors; // size == dimension, each size == dimension, non-zero
  // Variable cell quad tree flags:
  bool has_cell_index_field{false};
  bool has_aggregation_level_field{false};
  IgdFeatureOrientedMode feature_oriented_mode{IgdFeatureOrientedMode::None};
  std::string feature_code_attribute;
};

struct IgdTile {
  std::string tile_id; // Required, unique within collection
  std::string size_desc;
  std::string position_desc;
  std::string density_desc;
};

struct IgdTilingScheme {
  std::string scheme_id;
  IgdTilingSchemeKind kind{IgdTilingSchemeKind::SimpleGrid};
  std::vector<IgdTile> tiles;
};

struct IgdCollectionMetadata {
  std::string collection_id;
  std::string identification_metadata; // Required (1)
  std::string content_metadata;        // Required (1)
  std::string crs_id;                  // Required (1)
  std::string structural_metadata;     // Optional (0..1)
  std::string acquisition_metadata;    // Optional (0..1)
  std::string quality_metadata;        // Optional (0..1)
};

struct ImageryGriddedDataSpec {
  IgdCollectionMetadata metadata;
  std::vector<IgdPointSet> point_sets;
  std::vector<IgdPointCoverage> point_coverages;
  std::vector<IgdTinCoverage> tin_coverages;
  std::vector<IgdGridCoverage> grid_coverages;
  std::vector<IgdTilingScheme> tiling_schemes; // At most 1 allowed (§8-6)
};

struct IgdDiagnostic {
  std::string code; // MissingCollectionMetadata, EmptyCollection, DuplicateMemberId,
                    // InvalidPointSet, InvalidRangeType, ProhibitedCommonPointRule,
                    // ProhibitedInterpolationMethod, ProhibitedSequenceType,
                    // IncompatibleInterpolationForCoverage, InvalidTinGeometry,
                    // InvalidGridExtent, InvalidQuadTreeGrid, InvalidStartSequence,
                    // IncompatibleStartSequence, UnexpectedInterpolationParameters,
                    // MissingFillValue, InvalidGeorectifiedTransform,
                    // MultipleTilingSchemes, InvalidTileDefinition, DuplicateTileId,
                    // InvalidFeatureOrientedImage
  IgdIssueSeverity severity{IgdIssueSeverity::Invalid};
  std::string clause;  // e.g. "8-5.3", "8-6", "8-7.4", "8-7.7.1", "8-8.1", "8-A-6"
  std::string subject;
  std::string detail;
};

struct IgdAppendix8ACheck {
  std::string id;     // "8-A-1" .. "8-A-8"
  std::string title;
  std::string status; // "Pass" | "Fail" | "NotApplicable"
};

struct ImageryGriddedDataReport {
  IgdVerdict verdict{IgdVerdict::Valid};
  std::string collection_id;
  std::string crs_id;
  std::size_t point_set_count{0};
  std::size_t point_coverage_count{0};
  std::size_t tin_coverage_count{0};
  std::size_t grid_coverage_count{0};
  std::size_t tiling_scheme_count{0};
  std::size_t tile_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<IgdAppendix8ACheck> appendix_8a_summary;
  std::vector<IgdDiagnostic> diagnostics;
};

bool interpolate_tin_barycentric(double i, double j, double k,
                                 double v1, double v2, double v3,
                                 double* out_value);

bool compute_georectified_position(const IgdGridCoverage& grid,
                                   const std::vector<double>& grid_coords,
                                   std::vector<double>* out_crs_coords);

ImageryGriddedDataReport evaluate_imagery_gridded_data(const ImageryGriddedDataSpec& spec);

bool parse_imagery_gridded_data_ini(std::string_view text,
                                    ImageryGriddedDataSpec* out,
                                    std::string* error = nullptr);
bool load_imagery_gridded_data_file(const std::filesystem::path& path,
                                    ImageryGriddedDataSpec* out,
                                    std::string* error = nullptr);

std::string format_imagery_gridded_data_text(const ImageryGriddedDataReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 集合元数据与成员基数（`§8-5.3`）
- `identification_metadata`、`content_metadata`、`crs_id` 必填非空 → 缺失记 `MissingCollectionMetadata`（`Invalid`）。
- 集合至少包含 1 个成员（`point_sets` / `point_coverages` / `tin_coverages` / `grid_coverages` 总数 `>= 1`）→ 空集合记 `EmptyCollection`（`Invalid`）；所有成员 ID 在集合内唯一（重复记 `DuplicateMemberId`，`Invalid`）。

### 3.2 四类空间结构与三组核心枚举（`§8-7.1`–`§8-7.7`、`§8-8`）
- **`CV_CommonPointRule`（Table 8-11）**：仅允许 `Average`/`Low`/`High`/`All`；`Start`/`End` 严格拦截记 `ProhibitedCommonPointRule`（`Invalid`）。
- **`S100_CV_InterpolationMethod`（Table 8-13）**：仅允许 `NearestNeighbor`/`Bilinear`/`Biquadratic`/`Bicubic`/`Barycentric`/`Discrete`；`Linear`/`Quadratic`/`Cubic`/`LostArea` 严格拦截记 `ProhibitedInterpolationMethod`（`Invalid`）。
- **覆盖类型与插值匹配**：`Bilinear`/`Biquadratic`/`Bicubic` 仅限 `GridCoverage`；`Barycentric` 仅限 `TinCoverage`（且 `TinCoverage` 须用 `Barycentric`）；`PointCoverage` 仅允许 `Discrete` 或 `NearestNeighbor` → 错配记 `IncompatibleInterpolationForCoverage`（`Invalid`）。
- **`S100_IF_PointSet`**：至少 1 个有限 3D 点，若提供成员 `crs_id` 须与集合 `crs_id` 一致 → 否则 `InvalidPointSet`（`Invalid`）。
- **`S100_IF_PointCoverage`**：`range_type` 非空、`pairs` 非空且每条记录值数量匹配 `range_type.size()` → 否则 `InvalidRangeType`（`Invalid`）。
- **`S100_IF_TINCoverage`**：`range_type` 非空、`vertices.size() >= 3`、`triangles` 非空且每个三角形 3 个顶点索引均 `< vertices.size()` 且互异 → 否则 `InvalidTinGeometry`（`Invalid`）。`interpolate_tin_barycentric` 校验 `i,j,k >= 0` 且 `|i+j+k-1| <= 1e-9` 并计算 `i*v1 + j*v2 + k*v3`。
- **`S100_IF_GridCoverage`**：
  - `dimension >= 2`，`axis_names`/`extent_low`/`extent_high` 长度均等于 `dimension` 且每轴 `extent_low[d] <= extent_high[d]` → 否则 `InvalidGridExtent`（`Invalid`）。
  - `sequencing_rule` 仅允许 `Linear`（规则格网）或 `Morton`（四叉树可变像元格网），其它 ISO 序列值（`Boustrophedonic`/`CantorDiagonal`/`Spiral`/`Hilbert`）按 Table 8-9 Note 3 严格判 **`Invalid`**（`ProhibitedSequenceType`）。
  - `VariableCellQuadTree`（`8-A-6`）：必须 `interpolation == NearestNeighbor`、`sequencing_rule == Morton` 且具备像元索引与聚合层级字段 → 否则 `InvalidQuadTreeGrid`（`Invalid`）。
  - `start_sequence`（如提供）：长度须等于 `dimension` 且每轴落在 `[extent_low[d], extent_high[d]]`（越界/维数错记 `InvalidStartSequence`，`Invalid`）；若 `sequencing_rule == Linear` 且搭配正向扫描（`+`）却从 `extent_high` 起点出发，记 `IncompatibleStartSequence`（冻结为 **`Warning`**）。
  - `interpolation_parameters`：非空且 `interpolation` 不为 `Biquadratic`/`Bicubic` 时，记 `UnexpectedInterpolationParameters`（冻结为 **`Warning`**）。
  - `RegularGrid` 存在缺失值（`has_missing_values == true`）时 `fill_value` 必填 → 缺失记 `MissingFillValue`（`Invalid`）。
  - `Georectified`：`origin` 维度匹配且 `offset_vectors` 数量与维数匹配且均为有限非零向量 → 否则 `InvalidGeorectifiedTransform`（`Invalid`）。`compute_georectified_position` 计算 `origin + Σ grid_coords[d] * offset_vectors[d]`。

### 3.3 分块方案、要素导向影像与 `Appendix 8-A`（`§8-6`、`§8-13`、`Appendix 8-A`）
- `tiling_schemes.size() > 1` → 记 `MultipleTilingSchemes`（`Invalid`）；每个 `IgdTile` 须有非空唯一 `tile_id` 及非空尺寸/位置/密度描述 → 否则 `InvalidTileDefinition` / `DuplicateTileId`（`Invalid`）。
- `SingleFeatureCode` 模式须提供非空 `feature_code_attribute` 且对应 `range_type` 字段存在 → 否则 `InvalidFeatureOrientedImage`（`Invalid`）。
- 报告固定输出 `8-A-1` 至 `8-A-8` 一致性摘要（`Pass` / `Fail` / `NotApplicable`）。
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- 仅接受 `[collection]`、`[point_set.<id>]`、`[point_coverage.<id>]`、`[tin_coverage.<id>]`、`[grid_coverage.<id>]`、`[tiling_scheme.<id>]`、`[tile.<id>]`；
- 缺失文件、非法枚举/数字格式或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--imagery-gridded <file>`：加载并评估 Part 8 INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-imagery-gridded`：输出 `format_imagery_gridded_data_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--imagery-gridded` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Imagery & Gridded Data (Part 8)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+I`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Collection, Verdict & Appendix 8-A Summary**：Collection/CRS、Overall Verdict、PointSet/PointCov/TIN/Grid/Tiling 计数与 Appendix 8-A 通过概览；
  2. **Coverages, Appendix 8-A & Diagnostics Table**：精简列宽展示成员类型/插值/排序/空间参考与诊断明细（含条款号），无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Imagery & Gridded Data (Part 8)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_imagery_gridded_data`
覆盖：合法 `S100_IF_PointSet` / `S100_IF_PointCoverage` / `S100_IF_TINCoverage`（含重心坐标插值）/ 规则与四叉树可变像元 `S100_IF_GridCoverage`（含 `Georectified` 仿射坐标映射与 `S100_TilingScheme`）全绿 `Valid`；禁用枚举拦截（`CV_CommonPointRule` `start`/`end`、`S100_CV_InterpolationMethod` `linear`/`quadratic`/`cubic`/`lostarea`、非 `linear`/`Morton` 的格网 `sequencingRule`）；覆盖类型与插值错配、四叉树格网规则、`startSequence` 越界与正向起点告警、`interpolationParameters` 条件告警、TIN 退化/越界索引、多于 1 个 `S100_TilingScheme` 与重复 `tileID`、缺失必填元数据与 `Georectified` 变换校验、Appendix 8-A 摘要、INI 合法/非法路径与 `format_imagery_gridded_data_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_imagery_gridded_data`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_imagery_gridded_data$"`。
- CLI `--dump-imagery-gridded` 退码 `0`，非法/缺失 `--imagery-gridded` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_IMAGERY_GRIDDED_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `igd_default_off.png`（默认折叠基线）；
  2. `igd_day_panel.png`（Day 调色板展开面板）；
  3. `igd_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `igd_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
