# `IHO-S100-SPATIAL-SCHEMA` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-SPATIAL-SCHEMA`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 7 — *Spatial Schema***（`§7-1`–`§7-4.3.5`，基于 ISO 19107:2003 与 S-100 扩展曲线/样条子集：`DirectPosition`/禁用 `GM_PointRef`、`GM_Point`/`GM_MultiPoint`（含 2.5D）/`GM_Curve`/`GM_CompositeCurve`/`GM_Polygon`、12 种 `S100_GM_CurveInterpolation`、圆弧/圆/样条/多项式样条校验，以及 **Level 1 / 2a / 2b / 3a / 3b** 五级递进拓扑配置分级）
- **基线提交**：`origin/main` = `9c9567706b8a2a2f8f35a6395ac1b0ad3f04280c`（`IHO-S100-CORE-METADATA` 正式 Closed，CI #217 `52481193102` 双绿：Ubuntu 137/137、Windows 87/87 + 45 viewer = 132/132）
- **输入 BRIEF**：`/workspace/research/iho-s100-spatial-schema/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- Part 4a/4b/4c（`core_metadata.*`、`imagery_gridded_metadata.*`、`data_quality.*`）、Part 6（`crs.*`）、Part 10b（`gml_data_format.*`）与 Part 15（`data_protection_permits.*`）均已闭环；
- 本刀作为完全独立的正交模块落地 **S-100 Part 7 空间模式几何模型、12 种曲线插值与 Level 1–3b 拓扑配置分级校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/spatial_schema.hpp`
  - `src/core/spatial_schema.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_spatial_schema.cpp` → CTest **`s100_spatial_schema`**（原生）
  - `tests/test_viewer_spatial_schema.cpp` → CTest **`viewer_spatial_schema`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_spatial_schema$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `core_metadata.*`、`imagery_gridded_metadata.*`、`gml_data_format.*`、`data_protection_permits.*`、`crs.*`、`data_quality.*`、`coverage.*`、`hdf5_product.*`、`iso8211.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 137 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/spatial_schema.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
inline constexpr double kMaxGeodesicRadiusMeters = 20003931.46; // WGS84 conservative antipodal upper bound

enum class SpIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class SpVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class SpProfileLevel : std::uint8_t {
  None = 0,
  Level1 = 1,
  Level2a = 2,
  Level2b = 3,
  Level3a = 4,
  Level3b = 5
};

enum class SpCurveInterpolation : std::uint8_t {
  None = 0,
  Linear = 1,
  Geodesic = 2,
  CircularArc3Points = 3,
  Loxodromic = 4,
  Elliptical = 5,
  Conic = 6,
  CircularArcCenterPointWithRadius = 7,
  PolynomialSpline = 8,
  BezierSpline = 9,
  BSpline = 10,
  BlendedParabolic = 11
};

enum class SpCurveKind : std::uint8_t {
  CurveSegment = 1,
  ArcByCenterPoint = 2,
  CircleByCenterPoint = 3,
  SplineCurve = 4,
  PolynomialSpline = 5
};

struct SpDirectPosition {
  double x{0.0};
  double y{0.0};
  bool has_z{false};
  double z{0.0};
  bool has_weight{false};
  double weight{1.0};
  std::string per_point_crs; // Must be empty (CRS belongs at dataset/aggregate level)
};

struct SpKnot {
  double value{0.0};
  int multiplicity{1};
};

struct SpPoint {
  std::string id;
  SpDirectPosition position;
  std::string per_primitive_crs; // Must be empty
};

struct SpMultiPoint {
  std::string id;
  std::vector<SpDirectPosition> positions; // >= 1, 2D or 2.5D points only
  std::string per_primitive_crs;           // Must be empty
};

struct SpCurve {
  std::string id;
  SpCurveKind kind{SpCurveKind::CurveSegment};
  SpCurveInterpolation interpolation{SpCurveInterpolation::Linear};
  std::string start_point_id; // Level 2a+: must reference SpPoint
  std::string end_point_id;   // Level 2a+: must reference SpPoint
  bool uses_point_ref{false}; // §7-4.1.3: GM_PointRef is forbidden
  std::string per_primitive_crs;
  std::vector<SpDirectPosition> control_points;
  // S100_ArcByCenterPoint / S100_CircleByCenterPoint:
  bool has_radius{false};
  double radius_m{0.0};
  bool has_start_angle{false};
  double start_angle_deg{0.0};
  bool has_angular_distance{false};
  double angular_distance_deg{360.0};
  // S100_GM_SplineCurve / S100_GM_PolynomialSpline:
  int degree{0};
  bool is_rational{false};
  bool has_num_derivatives_interior{false};
  int num_derivatives_interior{0};
  std::vector<SpKnot> knots;
  // §7-4.2.22.1 accuracy advisory:
  bool accuracy_critical{false};
};

struct SpOrientedCurveRef {
  std::string curve_id;
  int orientation{+1}; // +1 forward, -1 reverse
};

struct SpCompositeCurve {
  std::string id;
  std::vector<SpOrientedCurveRef> components;
};

struct SpRing {
  std::vector<SpDirectPosition> vertices; // Closed ring: vertices.front() == vertices.back(), >= 4 points
  int orientation{+1};                    // +1 clockwise (exterior), -1 counter-clockwise (interior)
  std::vector<std::string> curve_ids;     // Optional curve references
};

struct SpPolygon {
  std::string id;
  bool is_abstract_surface{false}; // Part 7 forbids instantiating abstract GM_Surface directly
  SpRing exterior;
  std::vector<SpRing> interiors;
  std::string per_primitive_crs;
};

struct SpCoverageExtent {
  bool present{false};
  double min_x{0.0};
  double min_y{0.0};
  double max_x{0.0};
  double max_y{0.0};
};

struct SpatialSchemaSpec {
  std::string dataset_id;
  std::string crs_id; // Dataset/aggregate-level SC_CRS identifier
  SpProfileLevel declared_level{SpProfileLevel::Level3a};
  double tolerance{1e-9};
  SpCoverageExtent extent;
  std::vector<SpPoint> points;
  std::vector<SpMultiPoint> multipoints;
  std::vector<SpCurve> curves;
  std::vector<SpCompositeCurve> composite_curves;
  std::vector<SpPolygon> polygons;
};

struct SpDiagnostic {
  std::string code; // InvalidDirectPosition, PerPrimitiveCrsForbidden, PointRefForbidden,
                    // AbstractSurfaceForbidden, DuplicatePrimitiveId,
                    // InvalidCurveControlPoints, InvalidArcCircleInterpolation,
                    // InvalidArcCircleParameters, InvalidSplineParameters,
                    // SplineAccuracyWarning, DiscontinuousCompositeCurve,
                    // SurfaceNotAllowedAtLevel, MissingCurveEndpointRef,
                    // CurveSelfIntersection, RingNotClosedOrSimple, InvalidRingOrientation,
                    // InvalidInteriorRingTopology, CurveIntersectionWithoutSharedPoint,
                    // DuplicateGeometry, OverlappingSurfaces, NonExhaustiveSurfaceCover,
                    // ProfileLevelNotMet
  SpIssueSeverity severity{SpIssueSeverity::Invalid};
  std::string clause;  // e.g. "7-4.1.3", "7-4.2.20", "7-4.3.2"
  std::string subject;
  std::string detail;
};

struct SpatialSchemaReport {
  SpVerdict verdict{SpVerdict::Valid};
  std::string dataset_id;
  std::string crs_id;
  SpProfileLevel declared_level{SpProfileLevel::Level3a};
  SpProfileLevel achieved_level{SpProfileLevel::None};
  bool meets_level1{false};
  bool meets_level2a{false};
  bool meets_level2b{false};
  bool meets_level3a{false};
  bool meets_level3b{false};
  std::size_t point_count{0};
  std::size_t multipoint_count{0};
  std::size_t curve_count{0};
  std::size_t composite_curve_count{0};
  std::size_t polygon_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<SpDiagnostic> diagnostics;
};

std::string_view spatial_profile_level_name(SpProfileLevel level);
std::string_view curve_interpolation_name(SpCurveInterpolation interp);

SpatialSchemaReport evaluate_spatial_schema(const SpatialSchemaSpec& spec);

bool parse_spatial_schema_ini(std::string_view text,
                              SpatialSchemaSpec* out,
                              std::string* error = nullptr);
bool load_spatial_schema_file(const std::filesystem::path& path,
                              SpatialSchemaSpec* out,
                              std::string* error = nullptr);

std::string format_spatial_schema_text(const SpatialSchemaReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 坐标、位置与图元基类（`§7-4.1`、`§7-4.2.6`–`§7-4.2.19`）
- 所有 `DirectPosition` 坐标（`x`、`y` 及可选 `z`）须为有限实数 → 否则记 `InvalidDirectPosition`（`Invalid`）。
- CRS 仅绑定数据集/聚合级；若任一 `DirectPosition` 或图元声明逐点/逐图元 CRS → 记 `PerPrimitiveCrsForbidden`（`Invalid`）。
- `§7-4.1.3`：任一曲线声明 `uses_point_ref == true`（`GM_PointRef`）→ 记 `PointRefForbidden`（`Invalid`）。
- 同类型图元内重复 ID → 记 `DuplicatePrimitiveId`（`Invalid`）。
- `GM_CompositeCurve`（`§7-4.2.17`）：组件须解析到已声明 `SpCurve`，除首段外每段起点必须与前段终点在 `tolerance` 内重合 → 否则记 `DiscontinuousCompositeCurve`（`Invalid`）。
- `GM_Polygon`：禁止直接实例化抽象 `GM_Surface`（`is_abstract_surface == true` → `AbstractSurfaceForbidden`，`Invalid`）。

### 3.2 12 种曲线插值、圆弧/圆与样条约束（`§7-4.2.1`、`§7-4.2.20`–`§7-4.2.23`）
- 控制点数：`none`/`linear`/`geodesic`/`loxodromic` `>= 2`；`circularArc3Points` 奇数且 `>= 3`；`elliptical >= 4`；`conic >= 5`；`blendedParabolic >= 3` → 否则记 `InvalidCurveControlPoints`（`Invalid`）。
- `S100_ArcByCenterPoint` / `S100_CircleByCenterPoint`：
  - `circularArcCenterPointWithRadius` 仅限这两类对象，且这两类对象不得用其他插值 → 否则 `InvalidArcCircleInterpolation`（`Invalid`）。
  - 恰好 1 个中心点；`0 < radius_m < kMaxGeodesicRadiusMeters`；`start_angle_deg ∈ [0, 360]`；`angular_distance_deg ∈ [-360, 360]`；`S100_CircleByCenterPoint` 若显式给出 `angular_distance_deg`，须为 `+360.0` 或 `-360.0`（否则默认 `start=0.0, angular=+360.0`）→ 否则 `InvalidArcCircleParameters`（`Invalid`）。
- `S100_GM_SplineCurve` / `S100_GM_PolynomialSpline`：
  - 插值须为 `polynomialSpline` / `bezierSpline` / `bSpline`（其中 `PolynomialSpline` 须为 `polynomialSpline`）；`degree >= 1`；
  - 节点参数（如提供）严格单调递增 `knots[i].value > knots[i-1].value` 且 `multiplicity >= 1`；
  - `is_rational == true` 当且仅当所有控制点均提供正权重 `weight > 0`；
  - `S100_GM_PolynomialSpline`：`num_derivatives_interior` 默认 `degree - 1`，合法范围 `[0, degree - 1]`；三次样条（`degree == 3`）控制点数须满足 `count >= 4 && (count - 1) % 3 == 0` → 违反任一记 `InvalidSplineParameters`（`Invalid`）。
- **高精度边界样条告警（`§7-4.2.22.1`）**：若 `accuracy_critical == true` 且插值为 `polynomialSpline`/`bezierSpline`/`bSpline`/`blendedParabolic`，记 `SplineAccuracyWarning`（冻结为 **`Warning`**）。

### 3.3 五级递进拓扑配置约束（`§7-4.3.1`–`§7-4.3.5`）
评估器分别判定 `meets_level1` / `meets_level2a` / `meets_level2b` / `meets_level3a` / `meets_level3b`，并按以下规则给出最高实际满足级别 `achieved_level` 与诊断：
1. **Level 1（0D/1D）**：满足 3.1/3.2 基础图元校验且不含 2D `GM_Polygon`；若 `declared_level` 为 `Level1`/`Level2a`/`Level2b` 却含面 → 记 `SurfaceNotAllowedAtLevel`（`Invalid`）。
2. **Level 2a（0D/1D）**：
   - 每条曲线必须引用有效起终点 `SpPoint` 且坐标与首尾控制点在 `tolerance` 内一致（`MissingCurveEndpointRef`）；
   - 曲线不得自相交（`CurveSelfIntersection`）；
   - 若存在闭合环/多边形：环必须闭合且简单无自相交（`RingNotClosedOrSimple`）；外环必须顺时针且 `orientation == +1`、内环必须逆时针且 `orientation == -1`（`InvalidRingOrientation`）；所有内环必须完全位于外环内部，内环之间及内外环之间不得交叉，**允许单点切触**（超单点切触或越界/交叉记 `InvalidInteriorRingTopology`）。
3. **Level 2b（0D/1D 几何复形）**：满足 Level 2a + 任意两条曲线不得在未引用公共 `SpPoint` 的位置相交（`CurveIntersectionWithoutSharedPoint`）+ 禁止重复点坐标与重复曲线段（`DuplicateGeometry`）。
4. **Level 3a（0D/1D/2D）**：满足 3.1/3.2 基础校验 + Level 2a 全部曲线与面环/洞/绕向约束（支持 2D `GM_Polygon`）。
5. **Level 3b（0D/1D/2D 互斥满铺）**：满足 Level 3a + Level 2b 曲线复形/去重约束 + 任意两 `GM_Polygon` 内部重叠面积为 0（`OverlappingSurfaces`）+ 声明有效 `[extent]` 且多边形并集无空隙满铺覆盖该 `[extent]`（`NonExhaustiveSurfaceCover`）。
- 若 `declared_level` 对应条款未满足（高于 `achieved_level`），记 `ProfileLevelNotMet`（`Invalid`）。
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- 仅接受 `[schema]`、`[extent]`、`[point.<id>]`、`[multipoint.<id>]`、`[curve.<id>]`、`[composite_curve.<id>]`、`[surface.<id>]`；
- 缺失文件、非法枚举/数字/坐标格式或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--spatial-schema <file>`：加载并评估 Part 7 INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-spatial-schema`：输出 `format_spatial_schema_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--spatial-schema` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Spatial Schema (Part 7)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+S`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Spatial Schema & Profile Level Summary**：Dataset/CRS、Declared vs Achieved Level（`Level1..Level3b`）、Overall Verdict、Point/MultiPoint/Curve/Composite/Polygon 计数；
  2. **Primitives, Conformance & Diagnostics Table**：精简列宽展示五级配置状态与诊断明细（含条款号），无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Spatial Schema (Part 7)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_spatial_schema`
覆盖：12 种 `S100_GM_CurveInterpolation` 与控制点数边界、`S100_ArcByCenterPoint` / `S100_CircleByCenterPoint` 半径/角度/默认圆角与插值互斥、`S100_GM_SplineCurve` / `S100_GM_PolynomialSpline` 节点严格单调/有理权重/三次样条 `3N+1` 与 `accuracy_critical` `Warning`、`GM_PointRef` 与逐点 CRS 禁令、`GM_CompositeCurve` 连续性、Level 1 / 2a / 2b / 3a / 3b 递进校验（起终点引用、无自相交、外顺内逆绕向、洞包含与允许单点切触 vs 多点/交叉拒收、相交必共点、禁止重复几何、Level 3b 面互斥与满铺校验）、INI 合法/非法路径与 `format_spatial_schema_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_spatial_schema`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_spatial_schema$"`。
- CLI `--dump-spatial-schema` 退码 `0`，非法/缺失 `--spatial-schema` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_SPATIAL_SCHEMA_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `sp_default_off.png`（默认折叠基线）；
  2. `sp_day_panel.png`（Day 调色板展开面板）；
  3. `sp_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `sp_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
