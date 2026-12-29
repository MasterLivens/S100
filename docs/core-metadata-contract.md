# `IHO-S100-CORE-METADATA` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-CORE-METADATA`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 4a — *Metadata***（§4a-1 至 §4a-5.8、Tables 4a-1 / 4a-4 / 4a-5 / 4a-7 及 ISO 19115-1:2018 S-100 Profile：`S100_Metadata` 必填 `metadataIdentifier`、`resourceScope` 与非 dataset 必填 `resourceScopeName`、`parentMetadata` 层级一致性、`CI_Responsibility` Note 5/6 约束、`MD_DataIdentification` 与地理范围/分辨率校验、`SV_ServiceIdentification` 服务发现与耦合资源校验、**S-100 Compliancy Categories 1–4** 能力定级与虚报拦截）
- **基线提交**：`origin/main` = `d527be5dbd4b3b4897fcbf5c31a97b75266ac84e`（`IHO-S100-IMAGERY-GRIDDED-METADATA` 正式 Closed，CI #216 `52476292093` 双绿：Ubuntu 135/135、Windows 86/86 + 44 viewer = 130/130）
- **输入 BRIEF**：`/workspace/research/iho-s100-core-metadata/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `data_quality.*` 覆盖 Part 4c，`imagery_gridded_metadata.*` 覆盖 Part 4b；
- 本刀作为完全独立的正交模块落地 **S-100 Part 4a（ISO 19115-1 S-100 Profile）核心元数据与 Compliancy Categories 1–4 合规审计**，收官 S-100 Part 4 元数据三部曲（Part 4a + 4b + 4c），**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/core_metadata.hpp`
  - `src/core/core_metadata.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_core_metadata.cpp` → CTest **`s100_core_metadata`**（原生）
  - `tests/test_viewer_core_metadata.cpp` → CTest **`viewer_core_metadata`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_core_metadata$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `imagery_gridded_metadata.*`、`gml_data_format.*`、`data_protection_permits.*`、`crs.*`、`data_quality.*`、`coverage.*`、`hdf5_product.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 135 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/core_metadata.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class CmIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class CmVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class CmDateType : std::uint8_t {
  Creation = 1,
  Publication = 2,
  Revision = 3,
  LastUpdate = 4
};

enum class CmResourceScope : std::uint8_t {
  Dataset = 1,
  Series = 2,
  Service = 3,
  NonGeographicDataset = 4,
  Software = 5,
  CollectionHardware = 6,
  CollectionSession = 7,
  Attribute = 8,
  Feature = 9,
  Other = 10
};

enum class CmCouplingType : std::uint8_t {
  Unspecified = 0,
  Loose = 1,
  Mixed = 2,
  Tight = 3
};

struct CmResponsibleParty {
  std::string role;                 // Required (e.g. owner, pointOfContact, custodian, originator, publisher)
  std::string organisation_name;
  std::string individual_name;
  std::string position_name;
  std::string party_identifier;
  std::string logo;                 // Note 5: logo alone is NOT sufficient
  std::string phone;                // Note 6: at least one of phone/address/online_resource/contact_instructions
  std::string address;
  std::string online_resource;
  std::string contact_instructions;
};

struct CmGeographicBoundingBox {
  bool has_west{false};
  double west{0.0};   // [-180, 180]
  bool has_east{false};
  double east{0.0};   // [-180, 180]
  bool has_south{false};
  double south{0.0};  // [-90, 90]
  bool has_north{false};
  double north{0.0};  // [-90, 90], south <= north
};

struct CmSpatialResolution {
  bool has_distance_m{false};
  double distance_m{0.0};            // Must be > 0 and finite when present
  bool has_equivalent_scale{false};
  std::int64_t equivalent_scale{0};  // Must be > 0 when present
};

struct CmDataIdentification {
  std::string title;                     // Required
  std::string reference_date;            // Required YYYY-MM-DD (distinct from metadata_date)
  CmDateType reference_date_type{CmDateType::Publication};
  std::string abstract_text;             // Required
  std::string dataset_language;          // Required for dataset/series (3-char ISO 639-2/T, e.g. eng)
  std::string dataset_character_set{"utf8"};
  std::vector<std::string> topic_categories; // 1..* for dataset/series; reject "extraTerrestrial"
  CmGeographicBoundingBox bounding_box;
  std::string geographic_description;
  CmSpatialResolution spatial_resolution;
};

struct CmServiceIdentification {
  std::string service_type;              // Required when resource_scope == Service
  std::string service_type_version;
  CmCouplingType coupling_type{CmCouplingType::Unspecified};
  std::vector<std::string> coupled_resources; // Required when coupling_type is Tight or Mixed
  std::string access_properties;
};

struct CmCompliancyCapabilities {
  int declared_category{0}; // 0 = undeclared; 1..4 = declared S-100 Compliancy Category
  // Category 1 (IHO S-100 object model compliant)
  bool has_feature_catalogue{false};
  bool compliant_spatial_model{false};
  // Category 2 (+ non-standard encoding)
  bool adheres_part11{false};
  bool has_part4_metadata{false};
  bool has_encoding_mapping{false};
  // Category 3 (+ standard Part 10 encoding)
  bool uses_part10_standard_encoding{false};
  // Category 4 (+ IMO harmonized display)
  bool has_portrayal_catalogue{false};
  bool has_cyber_security_scheme{false};
  bool has_test_material{false};
  bool uses_epsg_part6_crs{false};
  // Optional informational indicators for Category 4
  bool has_alerts_catalogue{false};
  bool compliant_interoperability_catalogue{false};
};

struct CmParentRecord {
  bool present{false};
  std::string metadata_identifier;
};

struct CoreMetadataSpec {
  std::string metadata_identifier;        // Required (§4a-5.7.1 / Table 4a-5)
  std::string metadata_date;              // Required YYYY-MM-DD
  CmDateType metadata_date_type{CmDateType::Creation};
  std::string metadata_language{"eng"};
  std::string metadata_character_set{"utf8"};
  CmResourceScope resource_scope{CmResourceScope::Dataset};
  std::string resource_scope_name;        // Required if resource_scope != Dataset (Table 4a-4 note i)
  bool part_of_series{false};
  std::string parent_metadata_id;         // Required if part_of_series == true (§4a-5.7.2)
  CmParentRecord parent_record;
  CmResponsibleParty contact;
  CmDataIdentification identification;
  CmServiceIdentification service;
  CmCompliancyCapabilities compliancy;
};

struct CmDiagnostic {
  std::string code; // MissingMetadataIdentifier, MissingOrInvalidMetadataDate,
                    // MissingResourceScopeName, MissingParentMetadata, ParentMetadataMismatch,
                    // MissingContactRole, InvalidContactIdentity, MissingContactInfo,
                    // MissingIdentificationField, MissingOrInvalidDatasetLanguage,
                    // MissingOrInvalidTopicCategory, MissingGeographicExtent,
                    // IncompleteOrInvalidBoundingBox, PreferBoundingBoxExtent,
                    // InvalidSpatialResolution, MissingServiceType, MissingCoupledResource,
                    // InvalidDeclaredCategory, CompliancyCategoryOverclaimed
  CmIssueSeverity severity{CmIssueSeverity::Invalid};
  std::string subject;
  std::string detail;
};

struct CoreMetadataReport {
  CmVerdict verdict{CmVerdict::Valid};
  std::string metadata_identifier;
  std::string metadata_date;
  CmResourceScope resource_scope{CmResourceScope::Dataset};
  std::string resource_scope_name;
  std::string title;
  std::string reference_date;
  int achieved_category{0}; // 0..4
  int declared_category{0}; // 0..4
  std::string achieved_category_label;
  std::vector<std::string> category4_notes;
  bool has_bounding_box{false};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<CmDiagnostic> diagnostics;
};

int evaluate_s100_compliancy_category(const CmCompliancyCapabilities& caps);
std::string_view s100_compliancy_category_label(int category);

CoreMetadataReport evaluate_s100_metadata(const CoreMetadataSpec& spec);

bool parse_s100_metadata_ini(std::string_view text,
                             CoreMetadataSpec* out,
                             std::string* error = nullptr);
bool load_s100_metadata_file(const std::filesystem::path& path,
                             CoreMetadataSpec* out,
                             std::string* error = nullptr);

std::string format_s100_metadata_text(const CoreMetadataReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 `S100_Metadata` 头与层级一致（§4a-5.4 / §4a-5.6 / §4a-5.7）
- `metadata_identifier` 必填（§4a-5.7.1 / Table 4a-5）→ 缺失记 `MissingMetadataIdentifier`（`Invalid`）。
- `metadata_date` 必填且须为合法日历 `YYYY-MM-DD` → 缺失/非法记 `MissingOrInvalidMetadataDate`（`Invalid`）。
- **Table 4a-4 Note `i`**：当 `resource_scope != Dataset` 时，`resource_scope_name` 必填 → 缺失记 `MissingResourceScopeName`（`Invalid`）。
- **§4a-5.7.2**：当 `part_of_series == true` 时，`parent_metadata_id` 必填 → 缺失记 `MissingParentMetadata`（`Invalid`）；若同时提供 `[parent_record]`，须满足 `parent_metadata_id == parent_record.metadata_identifier`，否则记 `ParentMetadataMismatch`（`Invalid`）。

### 3.2 `CI_Responsibility` 联系方约束（Table 4a-1 Notes 5 & 6）
- `contact.role` 必填 → 缺失记 `MissingContactRole`（`Invalid`）。
- **Note 5**：`organisation_name`、`individual_name`、`position_name`、`party_identifier` 至少一项非空（仅填 `logo` 视为不满足）→ 否则记 `InvalidContactIdentity`（`Invalid`）。
- **Note 6**：`phone`、`address`、`online_resource`、`contact_instructions` 至少一项非空 → 否则记 `MissingContactInfo`（`Invalid`）。

### 3.3 `MD_DataIdentification` 与 `SV_ServiceIdentification`（§4a-5.6 / §4a-5.7.3–4a-5.7.4 / §4a-5.8）
- `title`、`abstract_text`、`reference_date`（合法 `YYYY-MM-DD`）必填 → 缺失/非法记 `MissingIdentificationField`（`Invalid`）。
- 当 `resource_scope` 为 `Dataset` 或 `Series`：
  - `dataset_language` 必填且须为 3 位 ASCII 字母（ISO 639-2/T，如 `eng`）→ 否则记 `MissingOrInvalidDatasetLanguage`（`Invalid`）。
  - `topic_categories` 至少 1 项且禁止包含 `extraTerrestrial`（不区分大小写拦截）→ 否则记 `MissingOrInvalidTopicCategory`（`Invalid`）。
  - **地理范围（Table 4a-4 Notes `g`/`h` & §4a-5.7.3）**：
    - `bounding_box` 与 `geographic_description` 至少提供其一 → 均缺失记 `MissingGeographicExtent`（`Invalid`）。
    - **Note `h`**：若 `west`/`east`/`south`/`north` 任一存在，则四边必须全部存在且有限，满足 `west, east ∈ [-180, 180]`、`south, north ∈ [-90, 90]`、`south <= north` → 否则记 `IncompleteOrInvalidBoundingBox`（`Invalid`）。
    - **§4a-5.7.3 偏好**：仅提供 `geographic_description` 而无完整合法 `bounding_box` → 记 `PreferBoundingBoxExtent`（冻结为 **`Warning`**）。
  - **空间分辨率（Table 4a-4 Note `e`）**：若提供 `distance_m` 须有限且 `> 0`，若提供 `equivalent_scale` 须 `> 0` → 否则记 `InvalidSpatialResolution`（`Invalid`）。
- 当 `resource_scope == Service`（§4a-5.8 Table 4a-7）：
  - `service_type` 必填 → 缺失记 `MissingServiceType`（`Invalid`）。
  - 当 `coupling_type` 为 `Tight` 或 `Mixed` 时，`coupled_resources` 至少 1 项 → 缺失记 `MissingCoupledResource`（`Invalid`）。

### 3.4 S-100 Compliancy Categories 1–4 定级与总判（§4a-5.5.1–4a-5.5.4）
- 严格递增定级（返回 `0..4`）：
  - **Category 1**：`has_feature_catalogue && compliant_spatial_model`；
  - **Category 2**：Cat 1 && `adheres_part11 && has_part4_metadata && has_encoding_mapping`；
  - **Category 3**：Cat 2 && `uses_part10_standard_encoding`；
  - **Category 4**：Cat 3 && `has_portrayal_catalogue && has_cyber_security_scheme && has_test_material && uses_epsg_part6_crs`（可选 `has_alerts_catalogue` / `compliant_interoperability_catalogue` 记录至 `category4_notes` 供审阅，不阻断定级）。
- `declared_category < 0 || declared_category > 4` → 记 `InvalidDeclaredCategory`（`Invalid`）。
- `declared_category ∈ [1, 4]` 且 `declared_category > achieved_category` → 记 `CompliancyCategoryOverclaimed`（`Invalid`），`detail` 写明未满足的前置能力项。
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.5 轻量 UTF-8 INI 语法（零外部依赖）
- 仅接受 `[metadata]`、`[parent_record]`、`[contact]`、`[identification]`、`[bounding_box]`、`[spatial_resolution]`、`[service]`、`[compliancy]`；
- 缺失文件、非法枚举/数字/布尔值或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--s100-meta <file>`：加载并评估 Part 4a INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-s100-meta`：输出 `format_s100_metadata_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--s100-meta` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `S-100 Core Metadata (Part 4a)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+A`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **S100_Metadata & Compliancy Summary**：`metadataIdentifier`、Scope/Title/Dates、Achieved vs Declared Category（`0..4`）与 Overall Verdict；
  2. **Extent, Service, Compliancy & Diagnostics Table**：精简列宽展示核心元数据要素、能力定级与诊断项，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `S-100 Core Metadata (Part 4a)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_core_metadata`
覆盖：有效 Category 4 地理数据集、有效 `service`（`SV_ServiceIdentification` + `tight` 耦合）、`series` + `parentMetadata` 匹配与不匹配拦截、Note 5 仅填 `logo` 拒收、Note 6 缺失 `contactInfo` 拒收、Note `h` 残缺 BBox 拒收、§4a-5.7.3 仅填地理描述告警（`Warning`）、Note `i` 非 dataset 缺失 `resource_scope_name`、Category 1/2/3/4 递增定级与虚报拦截（`CompliancyCategoryOverclaimed`）、非法日期/空间分辨率/缺失必填 `metadataIdentifier` / `extraTerrestrial` 拦截、INI 合法/非法路径与 `format_s100_metadata_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_core_metadata`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_core_metadata$"`。
- CLI `--dump-s100-meta` 退码 `0`，非法/缺失 `--s100-meta` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_CORE_META_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `cm_default_off.png`（默认折叠基线）；
  2. `cm_day_panel.png`（Day 调色板展开面板）；
  3. `cm_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `cm_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
