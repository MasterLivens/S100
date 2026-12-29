# `IHO-S100-IMAGERY-GRIDDED-METADATA` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-IMAGERY-GRIDDED-METADATA`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 4b — *Metadata for Imagery and Gridded Data***（§4b-1 至 §4b-4、Table 4b-1 及 ISO 19115-2:2009/2018 扩展：14 项 UML 包双字母前缀注册表、`MI_Metadata` 头、`MI_Georectified`/`MI_GCP` 与 `MI_Georeferenceable`、`MI_CoverageDescription`/`MI_ImageDescription` + `MI_Band` + `MI_RangeElementDescription`、`QE_CoverageResult`/`QE_Usability` + `LE_ProcessStep`/`LE_Processing`/`LE_Algorithm`/`LE_ProcessStepReport`/`LE_Source` 扩展血缘，以及 `MI_AcquisitionInformation` 全实体与跨引用校验）
- **基线提交**：`origin/main` = `a4acf881f2c1a8ec48639f87fde0ed21be832c75`（`IHO-S100-GML-DATA-FORMAT` 正式 Closed，CI #215 `51570138973` 双绿：Ubuntu 133/133、Windows 128/128）
- **输入 BRIEF**：`/workspace/research/iho-s100-imagery-gridded-metadata/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `data_quality.*` 覆盖 Part 4c，`coverage.*`/`hdf5_product.*` 覆盖 Part 10c 格网数据；
- 本刀作为完全独立的正交模块落地 **S-100 Part 4b（ISO 19115-2）影像与格网元数据模型与合规审计**，服务 S-102/S-104/S-111/S-61 等格网与影像产品，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/imagery_gridded_metadata.hpp`
  - `src/core/imagery_gridded_metadata.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_imagery_gridded_metadata.cpp` → CTest **`s100_imagery_gridded_metadata`**（原生）
  - `tests/test_viewer_imagery_gridded_metadata.cpp` → CTest **`viewer_imagery_gridded_metadata`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_imagery_gridded_metadata$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `gml_data_format.*`、`data_protection_permits.*`、`crs.*`、`data_quality.*`、`coverage.*`、`hdf5_product.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 133 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/imagery_gridded_metadata.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class ImIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ImVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class ImCellGeometry : std::uint8_t {
  Point = 1,
  Area = 2,
  Voxel = 3
};

enum class ImContentKind : std::uint8_t {
  Coverage = 1,
  Image = 2
};

enum class ImTransferFunctionType : std::uint8_t {
  Unspecified = 0,
  Linear = 1,
  Logarithmic = 2,
  Exponential = 3
};

enum class ImSuitability : std::uint8_t {
  Suitable = 1,
  Conditional = 2,
  Unsuitable = 3
};

struct ImPackageDescriptor {
  std::string prefix;   // 14 Table 4b-1 bi-alpha codes: MD, MI, DQ, QE, CI, LI, LE, EX, GM, MX, PT, RS, SC, SV
  std::string standard; // e.g. "ISO 19115-1", "ISO 19115-2", "ISO 19157", ...
};

struct ImGcp {
  std::string gcp_id;
  double grid_x{0.0};
  double grid_y{0.0};
  double geo_lon{0.0};        // [-180, 180]
  double geo_lat{0.0};        // [-90, 90]
  bool has_accuracy_m{false};
  double accuracy_m{0.0};     // >= 0
};

struct ImGeorectified {
  bool present{false};
  bool check_point_availability{false};
  ImCellGeometry cell_geometry{ImCellGeometry::Area};
  bool transformation_dimension_availability{false};
  std::vector<ImGcp> gcps;
};

struct ImGeoreferenceable {
  bool present{false};
  bool control_point_availability{false};
  bool orientation_parameter_availability{false};
  std::string geolocation_info_id;
};

struct ImBand {
  std::string band_id;
  std::string units;
  bool has_min_value{false};
  double min_value{0.0};
  bool has_max_value{false};
  double max_value{0.0};
  int bits_per_value{0}; // Must be > 0
  bool has_peak_response{false};
  double peak_response{0.0};
  ImTransferFunctionType transfer_function{ImTransferFunctionType::Unspecified};
};

struct ImRangeElementDescription {
  std::string name;
  std::string definition;
  std::vector<std::string> range_elements; // >= 1
};

struct ImContentInfo {
  bool present{false};
  ImContentKind kind{ImContentKind::Coverage};
  std::string attribute_description; // Required
  std::string content_type;          // image | thematicClassification | physicalMeasurement |
                                     // auxilliaryInformation | qualityInformation | referenceInformation |
                                     // modelResult | coordinate
  bool has_cloud_cover{false};
  double cloud_cover_percentage{0.0}; // [0, 100]
  std::vector<ImBand> bands;
  std::vector<ImRangeElementDescription> range_elements;
};

struct ImCoverageResult {
  std::string result_id;
  std::string spatial_representation_type; // grid | vector | tin | stereoModel
  std::string result_format;
  std::string result_file;
};

struct ImUsability {
  std::string usability_id;
  std::string target_application;
  ImSuitability suitability{ImSuitability::Suitable};
  std::string summary;
};

struct ImProcessStep {
  std::string step_id;
  std::string description;
  std::string date_time; // ISO-8601
  // LE_Processing:
  std::string processing_id;
  std::string software_reference;
  std::string procedure_description;
  std::string runtime_parameters;
  // LE_Algorithm:
  std::string algorithm_id;
  std::string algorithm_citation;
  std::string algorithm_description;
  // LE_ProcessStepReport:
  std::string report_name;
  std::string report_file_type;
  // LE_Source:
  std::string source_id;
  std::string source_processed_level;
  bool has_source_resolution_m{false};
  double source_resolution_m{0.0};
};

struct ImPlatform {
  std::string platform_id;
  std::string description;
};

struct ImInstrument {
  std::string instrument_id;
  std::string instrument_type;
  std::string mounted_on_platform_id; // Must resolve to ImPlatform if non-empty
};

struct ImOperation {
  std::string operation_id;
  std::string description;
  std::string status; // completed | onGoing | planned | underDevelopment
};

struct ImObjective {
  std::string objective_id;
  std::string objective_type;
  std::string function;
};

struct ImRequirement {
  std::string requirement_id;
  std::string priority; // critical | highImportance | mediumImportance | lowImportance
};

struct ImPlan {
  std::string plan_type; // point | swath | area
  std::string status;
};

struct ImEvent {
  std::string event_id;
  std::string trigger;  // manual | preProgrammed | sensor
  std::string context;  // acquisition | pass | wayPoint
  std::string sequence; // instantaneous | start | end
  std::string time_iso;
};

struct ImPlatformPass {
  std::string pass_id;
  std::string related_event_id; // Must resolve to ImEvent if non-empty
};

struct ImAcquisitionInfo {
  std::vector<ImPlatform> platforms;
  std::vector<ImInstrument> instruments;
  std::vector<ImOperation> operations;
  std::vector<ImObjective> objectives;
  std::vector<ImRequirement> requirements;
  std::vector<ImPlan> plans;
  std::vector<ImEvent> events;
  std::vector<ImPlatformPass> passes;
};

struct ImageryGriddedMetadataSpec {
  std::string file_identifier;          // Required
  std::string dataset_title;            // Required
  std::string product_specification;    // Required (e.g. S-102, S-104, S-111, S-61)
  std::string metadata_standard_name{"ISO 19115-2"};
  std::string date_stamp;               // Required YYYY-MM-DD
  std::string reference_system;         // Optional
  std::vector<std::string> used_packages; // Validated against Table 4b-1 14 prefixes
  ImGeorectified georectified;
  ImGeoreferenceable georeferenceable;
  ImContentInfo content;
  std::vector<ImCoverageResult> coverage_results;
  std::vector<ImUsability> usabilities;
  std::vector<ImProcessStep> process_steps;
  ImAcquisitionInfo acquisition;
};

struct ImDiagnostic {
  std::string code; // UnknownPackagePrefix, MissingHeaderField, InvalidDateStamp,
                    // MissingSpatialRepresentation, MissingCheckPoints, InvalidGcpCoordinate,
                    // MissingGeolocationInfo, InvalidBandBits, InvalidBandRange, InvalidCloudCover,
                    // InvalidRangeElement, UnsuitableForApplication, DuplicateIdentifier,
                    // UnresolvedPlatformRef, UnresolvedEventRef
  ImIssueSeverity severity{ImIssueSeverity::Invalid};
  std::string subject;
  std::string detail;
};

struct ImageryGriddedMetadataReport {
  ImVerdict verdict{ImVerdict::Valid};
  std::string file_identifier;
  std::string dataset_title;
  std::string product_specification;
  std::string metadata_standard_name;
  std::string date_stamp;
  std::string reference_system;
  std::vector<ImPackageDescriptor> resolved_packages;
  std::size_t gcp_count{0};
  std::size_t band_count{0};
  std::size_t range_element_count{0};
  std::size_t process_step_count{0};
  std::size_t platform_count{0};
  std::size_t instrument_count{0};
  std::size_t event_count{0};
  std::size_t pass_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<ImDiagnostic> diagnostics;
};

// Table 4b-1 bi-alpha package registry lookup
bool lookup_part4b_package(std::string_view prefix, ImPackageDescriptor* out);
const std::vector<ImPackageDescriptor>& part4b_package_registry();

ImageryGriddedMetadataReport evaluate_imagery_gridded_metadata(const ImageryGriddedMetadataSpec& spec);

bool parse_imagery_gridded_metadata_ini(std::string_view text,
                                        ImageryGriddedMetadataSpec* out,
                                        std::string* error = nullptr);
bool load_imagery_gridded_metadata_file(const std::filesystem::path& path,
                                        ImageryGriddedMetadataSpec* out,
                                        std::string* error = nullptr);

std::string format_imagery_gridded_metadata_text(const ImageryGriddedMetadataReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 Table 4b-1 包注册表与 `MI_Metadata` 头（§4b-3.2.1）
- 精确注册全部 14 项双字母前缀（`MD`, `MI`, `DQ`, `QE`, `CI`, `LI`, `LE`, `EX`, `GM`, `MX`, `PT`, `RS`, `SC`, `SV`）及其归属 ISO 标准；`used_packages` 中出现未知前缀记 `UnknownPackagePrefix`（`Invalid`）。
- `file_identifier`、`dataset_title`、`product_specification`、`date_stamp`（合法 `YYYY-MM-DD`）必填，缺失/非法记 `MissingHeaderField` / `InvalidDateStamp`（`Invalid`）。

### 3.2 空间表示、内容与波段（§4b-3.2.3 – §4b-3.2.4）
- `georectified.present` 与 `georeferenceable.present` 均未提供 → `MissingSpatialRepresentation`（`Warning`）；
- `MI_Georectified`：`check_point_availability == true` 且 `gcps.empty()` → `MissingCheckPoints`（`Invalid`）；GCP 经度须在 `[-180, 180]`、纬度 `[-90, 90]`、坐标有限且 `accuracy_m >= 0`，否则 `InvalidGcpCoordinate`（`Invalid`）；
- `MI_Georeferenceable`：`control_point_availability == true` 且 `geolocation_info_id.empty()` → `MissingGeolocationInfo`（`Invalid`）；
- `MI_Band`：`bits_per_value <= 0` → `InvalidBandBits`（`Invalid`）；`has_min_value && has_max_value && min_value > max_value` → `InvalidBandRange`（`Invalid`）；`cloud_cover_percentage` 超出 `[0, 100]` → `InvalidCloudCover`（`Invalid`）；
- `MI_RangeElementDescription`：`name`/`definition` 为空或 `range_elements` 为空 → `InvalidRangeElement`（`Invalid`）。

### 3.3 扩展血缘、可用性与采集交叉引用（§4b-3.2.2 & §4b-3.2.5）
- 任一 `QE_Usability` 为 `Unsuitable` → 记 `UnsuitableForApplication`（冻结为 **`Warning`**）；
- 同实体类型内重复 ID（`platform_id`、`instrument_id`、`event_id`、`pass_id`、`band_id`、`step_id`、`gcp_id`）→ `DuplicateIdentifier`（`Invalid`）；
- `MI_Instrument.mounted_on_platform_id` 非空但未命中已声明 `MI_Platform` → `UnresolvedPlatformRef`（`Invalid`）；
- `MI_PlatformPass.related_event_id` 非空但未命中已声明 `MI_Event` → `UnresolvedEventRef`（`Invalid`）；
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- `[metadata]`、`[georectified]`、`[gcp.<id>]`、`[georeferenceable]`、`[content]`、`[band.<id>]`、`[range_element.<id>]`、`[coverage_result.<id>]`、`[usability.<id>]`、`[process_step.<id>]`、`[platform.<id>]`、`[instrument.<id>]`、`[operation.<id>]`、`[objective.<id>]`、`[requirement.<id>]`、`[plan.<id>]`、`[event.<id>]`、`[platform_pass.<id>]`；
- 缺失文件、非法枚举/数字或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--imagery-meta <file>`：加载并评估 Part 4b INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-imagery-meta`：输出 `format_imagery_gridded_metadata_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--imagery-meta` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Imagery & Gridded Metadata (Part 4b)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+M`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **MI_Metadata & Verdict Summary**：Product/Title/DateStamp、Overall Verdict、GCP/Band/Step/Platform/Instrument/Event 计数与 Packages 列表；
  2. **Packages, Content, Acquisition & Diagnostics Table**：精简列宽展示波段/采集实体与诊断项，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Imagery & Gridded Metadata (Part 4b)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_imagery_gridded_metadata`
覆盖：Table 4b-1 14 项包注册表与未知前缀拦截、有效 S-102/S-111 `MI_Georectified` + `MI_Band` + `LE_ProcessStep` + `MI_AcquisitionInformation` 完整评估、`MI_Georeferenceable` 路径、`QE_CoverageResult` 与 `QE_Usability`（`unsuitable` → `Warning`）、`MissingCheckPoints`/`InvalidGcpCoordinate`/`InvalidBandBits`/`InvalidBandRange`/`InvalidCloudCover`/`InvalidRangeElement`/`DuplicateIdentifier`/`UnresolvedPlatformRef`/`UnresolvedEventRef`、INI 合法/非法路径与 `format_imagery_gridded_metadata_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_imagery_gridded_metadata`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_imagery_gridded_metadata$"`。
- CLI `--dump-imagery-meta` 退码 `0`，非法/缺失 `--imagery-meta` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_IMAGERY_META_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `im_default_off.png`（默认折叠基线）；
  2. `im_day_panel.png`（Day 调色板展开面板）；
  3. `im_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `im_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
