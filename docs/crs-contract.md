# `IHO-S100-CRS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-CRS`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 6 — *Coordinate Reference Systems***（§6-1 至 §6-4.6、Tables 6-1 至 6-25 及 Appendix 6-A，基于 ISO 19111:2007：`IO_IdentifiedObject`、`SC_SingleCRS` 4 类与 `SC_CompoundCRS` 独立性校验、`CS_CoordinateSystem`/`CS_CoordinateSystemAxis` 维数/轴向/范围语义、`CD_Datum`/`CD_Ellipsoid`/`CD_PrimeMeridian` 椭球 `secondParameter` 三选一互斥、`CC_CoordinateOperation`/`CC_ConcatenatedOperation` 级联链衔接与 `CC_ParameterValue` Union 五选一互斥）
- **基线提交**：`origin/main` = `96fa7fcd81d7aeac31628e0397b0a41f849513af`（`IHO-S100-DATA-QUALITY` 正式 Closed，CI #212 `51555613259` 双绿：Ubuntu 127/127、Windows 122/122）
- **输入 BRIEF**：`/workspace/research/iho-s100-crs/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 与既有 `projected_data.*` 的正交边界
- 既有 `projected_data.*` 实现 S-98 §6.1.2 & Appendix H 的 UTM/UPS 数值投影转换；
- 本刀实现 **S-100 Part 6 坐标参考系概念模型与元数据审计**（CRS 定义完整性、单 CRS 与复合 CRS 独立性校验、椭球参数互斥、级联坐标运算链首尾衔接），**纯 C++17 零 Qt / 零 PROJ 或外部依赖**，与 `projected_data.*` 完全正交，**严禁改动 `projected_data.*`**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零 PROJ/外部/网络依赖）：
  - `include/s100/crs.hpp`
  - `src/core/crs.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_crs.cpp` → CTest **`s100_crs`**（原生）
  - `tests/test_viewer_crs.cpp` → CTest **`viewer_crs`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_crs$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `projected_data.*`、`data_quality.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 127 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/crs.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零 PROJ / 零外部依赖：

```cpp
enum class CrsKind : std::uint8_t {
  Geodetic = 1,
  Projected = 2,
  Vertical = 3,
  Image = 4,
  Compound = 5
};

enum class CrsCsKind : std::uint8_t {
  Ellipsoidal = 1,
  Cartesian = 2,
  Vertical = 3,
  Affine = 4
};

enum class CrsDatumKind : std::uint8_t {
  Geodetic = 1,
  Vertical = 2,
  Image = 3
};

// Table 6-10 CS_AxisDirection
enum class CrsAxisDirection : std::uint8_t {
  North = 1,
  East = 2,
  South = 3,
  West = 4,
  Up = 5,
  Down = 6,
  GeocentricX = 7,
  GeocentricY = 8,
  GeocentricZ = 9,
  DisplayLeft = 10,
  DisplayRight = 11,
  DisplayUp = 12,
  DisplayDown = 13
};

// Table 6-11 CS_RangeMeaning
enum class CrsRangeMeaning : std::uint8_t {
  Unspecified = 0,
  Exact = 1,
  WrapAround = 2
};

enum class CrsOperationKind : std::uint8_t {
  Conversion = 1,
  Transformation = 2,
  Concatenated = 3
};

enum class CrsIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class CrsVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

struct CrsIdentifier {
  std::string code;       // Required non-empty (Table 6-2)
  std::string code_space; // Optional
  std::string authority;  // Optional
  std::string version;    // Optional
};

struct CrsPrimeMeridian {
  std::string id;
  CrsIdentifier name;
  double greenwich_longitude{0.0}; // Finite in [-180, 180]
};

struct CrsEllipsoid {
  std::string id;
  CrsIdentifier name;
  double semi_major_axis{0.0};     // Finite > 0
  bool has_semi_minor_axis{false};
  double semi_minor_axis{0.0};     // 0 < b <= a
  bool has_inverse_flattening{false};
  double inverse_flattening{0.0};  // > 1.0 (not allowed for sphere)
  bool is_sphere{false};           // Mutually exclusive with above two
};

struct CrsDatum {
  std::string id;
  CrsIdentifier name;
  CrsDatumKind kind{CrsDatumKind::Geodetic};
  std::vector<std::string> scopes; // M [1..*] (Table 6-12)
  std::string ellipsoid_id;        // Required for GeodeticDatum
  std::string prime_meridian_id;   // Required for GeodeticDatum
  std::string domain_of_validity;  // Optional (missing => Warning)
};

struct CrsAxis {
  std::string id;
  CrsIdentifier name;
  std::string abbrev;              // Required non-empty
  std::string unit;                // Required non-empty
  CrsAxisDirection direction{CrsAxisDirection::North};
  bool has_min_value{false};
  double min_value{0.0};
  bool has_max_value{false};
  double max_value{0.0};
  CrsRangeMeaning range_meaning{CrsRangeMeaning::Unspecified};
};

struct CrsCoordinateSystem {
  std::string id;
  CrsIdentifier name;
  CrsCsKind kind{CrsCsKind::Ellipsoidal};
  std::vector<CrsAxis> axes;
};

struct CrsDefinition {
  std::string id;
  CrsIdentifier name;
  CrsKind kind{CrsKind::Geodetic};
  std::string cs_id;               // Single CRS
  std::string datum_id;            // Geodetic / Vertical / Image CRS
  std::string base_crs_id;         // ProjectedCRS -> GeodeticCRS
  std::string conversion_id;       // ProjectedCRS -> Conversion
  bool is_ellipsoidal_height{false}; // Forbidden on VerticalCRS
  std::vector<std::string> component_crs_ids; // CompoundCRS (>= 2 independent Single CRS)
  std::string domain_of_validity;
};

// Table 6-25 Footnote 2: exactly ONE of the 5 union fields must be set
struct CrsParameterValue {
  std::string name;
  bool has_measure{false};
  double measure_value{0.0};
  std::string measure_unit;
  bool has_string_value{false};
  std::string string_value;
  bool has_integer_value{false};
  std::int64_t integer_value{0};
  bool has_boolean_value{false};
  bool boolean_value{false};
  bool has_value_file{false};
  std::string value_file;
};

struct CrsCoordinateOperation {
  std::string id;
  CrsIdentifier name;
  CrsOperationKind kind{CrsOperationKind::Conversion};
  std::string source_crs_id;
  std::string target_crs_id;
  std::string operation_version;   // Recommended for Transformation (missing => Warning)
  std::string domain_of_validity;  // Optional (missing => Warning)
  std::vector<CrsParameterValue> parameters;
  std::vector<std::string> sub_operation_ids; // ConcatenatedOperation: M [2..*]
};

struct CrsAuditIssue {
  std::string object_id;
  std::string code; // DuplicateCrsObjectId, MissingIdentifierCode, InvalidPrimeMeridian,
                    // InvalidEllipsoidSemiMajorAxis, InvalidEllipsoidSecondParameter,
                    // MissingDatumScope, MissingDatumReference, InvalidCoordinateSystemAxes,
                    // InvalidAxisRange, EllipsoidalHeightInVerticalCrs, InvalidProjectedCrsBase,
                    // InvalidProjectedCrsCs, InsufficientCompoundComponents,
                    // MissingComponentCrs, DependentCompoundComponents,
                    // InvalidOperationCrs, InsufficientSubOperations, BrokenOperationChain,
                    // InvalidParameterValueUnion, MissingOperationVersion, MissingDomainOfValidity
  CrsIssueSeverity severity{CrsIssueSeverity::Invalid};
  std::string detail;
};

struct CrsObjectSummary {
  std::string id;
  std::string category;  // "CRS" / "Datum" / "Operation"
  std::string kind_label;
  std::string detail;
  CrsVerdict status{CrsVerdict::Valid};
};

struct CrsAuditSpec {
  std::vector<CrsPrimeMeridian> prime_meridians;
  std::vector<CrsEllipsoid> ellipsoids;
  std::vector<CrsDatum> datums;
  std::vector<CrsCoordinateSystem> coordinate_systems;
  std::vector<CrsDefinition> crss;
  std::vector<CrsCoordinateOperation> operations;
};

struct CrsAuditReport {
  CrsVerdict verdict{CrsVerdict::Valid};
  std::size_t crs_count{0};
  std::size_t datum_count{0};
  std::size_t operation_count{0};
  std::size_t valid_object_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<CrsAuditIssue> issues;
  std::vector<CrsObjectSummary> summaries;
};

CrsAuditReport evaluate_crs_audit(const CrsAuditSpec& spec);

bool parse_crs_ini(std::string_view text,
                   CrsAuditSpec* out,
                   std::string* error = nullptr);
bool load_crs_spec(const std::filesystem::path& path,
                   CrsAuditSpec* out,
                   std::string* error = nullptr);

std::string format_crs_audit_text(const CrsAuditReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 `IO_IdentifiedObject` 与基准/椭球/子午线（§6-4.1、§6-4.5）
- 注册表内对象 ID 唯一，重复判 `DuplicateCrsObjectId`；`name.code` 非空，否则 `MissingIdentifierCode`。
- `CrsPrimeMeridian`：`greenwich_longitude` 必须有限且位于 `[-180, 180]`，否则 `InvalidPrimeMeridian`。
- `CrsEllipsoid`：`semi_major_axis` 必须有限且 `> 0`；`secondParameter`（`has_semi_minor_axis`、`has_inverse_flattening`、`is_sphere`）三者**必须且仅设其一**；设 `semi_minor_axis` 时须 `0 < b <= a`，设 `inverse_flattening` 时须 `> 1.0`；违反判 `InvalidEllipsoidSecondParameter`。
- `CrsDatum`：至少 1 条非空 `scope`（否则 `MissingDatumScope`）；`GeodeticDatum` 必须引用存在的 `ellipsoid_id` 与 `prime_meridian_id`；`domain_of_validity` 缺失记 `Warning`（`MissingDomainOfValidity`）。

### 3.2 坐标系/坐标轴与 Single / Compound CRS（§6-4.2 – §6-4.4）
- 轴 `abbrev`/`unit` 非空；若 `has_min_value && has_max_value` 则须 `min_value < max_value`（否则 `InvalidAxisRange`）。
- 维数与类型匹配：`VerticalCS` 必须 1 轴且方向为 `Up`/`Down`；`EllipsoidalCS` 必须 2 或 3 轴；`GeodeticCRS` 允许 2D/3D `EllipsoidalCS` 或 3D `CartesianCS`；`ProjectedCRS` 的 `base_crs_id` 须指向 `GeodeticCRS` 且 `cs_id` 须为 2D `CartesianCS`；`VerticalCRS` 严禁 `is_ellipsoidal_height == true`（`EllipsoidalHeightInVerticalCrs`）；`ImageCRS` 关联 `ImageDatum` 与 `CartesianCS`/`AffineCS`。
- `CompoundCRS`：至少 2 个分量（否则 `InsufficientCompoundComponents`）；每个分量必须存在且为 Single CRS（否则 `MissingComponentCrs`）；独立性校核：不得含 2 个水平 CRS（`Geodetic`/`Projected`）、不得含 2 个 `VerticalCRS`、不得将 3D `GeodeticCRS`（已含椭球高）与 `VerticalCRS` 混组（违反判 `DependentCompoundComponents`）。

### 3.3 坐标运算、级联链与 `CC_ParameterValue` Union（§6-4.6）
- `Transformation` 要求 `source_crs_id != target_crs_id` 且均存在；缺失 `operation_version` 记 `Warning`（`MissingOperationVersion`）。
- `ConcatenatedOperation`：`sub_operation_ids.size() >= 2`（否则 `InsufficientSubOperations`），每个子运算须存在且相邻满足 `sub[i].target_crs_id == sub[i+1].source_crs_id`，且首尾匹配 `concat.source_crs_id` / `concat.target_crs_id`（否则 `BrokenOperationChain`）。
- `CrsParameterValue`：5 个 union 字段（`has_measure`、`has_string_value`、`has_integer_value`、`has_boolean_value`、`has_value_file`）计数必须严格等于 `1`，否则 `InvalidParameterValueUnion`。
- **总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- `[prime_meridian.<id>]`、`[ellipsoid.<id>]`、`[datum.<id>]`、`[cs.<id>]`、`[axis.<id>]`、`[crs.<id>]`、`[operation.<id>]`、`[param.<id>]`；
- 缺失文件、非法枚举/数字或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--crs-spec <file>`：加载并评估 Part 6 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-crs`：输出 `format_crs_audit_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--crs-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Coordinate Reference Systems` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+Z`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **CRS & Datum Summary**：Overall Verdict、CRS/Datum/Operation 计数、Valid/Warning/Invalid 汇总；
  2. **CRS & Operations Table**：精简列宽展示对象 ID、类型、基准/坐标系或源→目标 CRS 与状态，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Coordinate Reference Systems` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_crs`
覆盖：4 类 Single CRS（含 `VerticalCRS` 禁椭球高）、`CompoundCRS` 独立性与分量校验、坐标系维数与轴方向/`wrapAround`、椭球 `secondParameter` 三选一互斥与球体规则、`PrimeMeridian` 范围、`ConcatenatedOperation` `2..*` 与链衔接、`CC_ParameterValue` 五选一互斥、总判优先级、INI 合法/非法路径与 `format_crs_audit_text` 断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_crs`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_crs$"`。
- CLI `--dump-crs` 退码 `0`，非法/缺失 `--crs-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_CRS_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `crs_default_off.png`（默认折叠基线）；
  2. `crs_day_panel.png`（Day 调色板展开面板）；
  3. `crs_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `crs_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
