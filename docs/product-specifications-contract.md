# `IHO-S100-PRODUCT-SPECIFICATIONS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-PRODUCT-SPECIFICATIONS`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 11 — *Product Specifications***（`§11-3`–`§11-16`、Tables 11-1～11-13、`S100_CompliancyCategory` 4 级合规枚举及 Ed. 5.2.0 新增 `Appendix 11-E` 持久对象标识与 `interoperabilityIdentifier` 指南）
- **基线提交**：`origin/main` = `16829a655521ca1e9eb61ff7b9dc73b3ba964559`（`IHO-S100-CONCEPTUAL-SCHEMA` 正式 Closed，CI #221 `52509613065` 双绿：Ubuntu 145/145、Windows 91/91 + 49 viewer = 140/140）
- **输入 BRIEF**：`/workspace/research/iho-s100-product-specifications/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `product.hpp`、`conceptual_schema.*`、`gfm.*`、`core_metadata.*`、`data_quality.*`、`crs.*`、`spatial_schema.*`、`imagery_gridded_data.*` 均已闭环；
- 本刀作为完全独立的正交模块落地 **S-100 Part 11 产品规范（ISO 19131 S-100 Profile）结构完备性、多 Scope 一致性与合规审计核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/product_specifications.hpp`
  - `src/core/product_specifications.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_product_specifications.cpp` → CTest **`s100_product_specifications`**（原生）
  - `tests/test_viewer_product_specifications.cpp` → CTest **`viewer_product_specifications`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_product_specifications$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `product.hpp`、`conceptual_schema.*`、`imagery_gridded_data.*`、`gfm.*`、`spatial_schema.*`、`core_metadata.*`、`imagery_gridded_metadata.*`、`coverage.*`、`hdf5_product.*`、`feature_catalogue.*`、`data_quality.*`、`crs.*`、`gml_data_format.*`、`data_protection_permits.*`、`exchange_set.*`、`iso8211.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 145 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/product_specifications.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class PsIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class PsVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class PsCompliancyCategory : std::uint8_t {
  Unspecified = 0,
  Category1 = 1,
  Category2 = 2,
  Category3 = 3,
  Category4 = 4,
  Unknown = 5
};

enum class PsContentKind : std::uint8_t {
  Feature = 1,
  Coverage = 2,
  Imagery = 3
};

enum class PsObjectIdStrategy : std::uint8_t {
  Unspecified = 0,
  Mrn = 1,
  NamespaceLocalId = 2
};

enum class PsGmlGeometryEncoding : std::uint8_t {
  Unspecified = 0,
  Inline = 1,
  Reference = 2,
  Either = 3
};

struct PsOverview {
  bool present{false};
  std::string title;            // Required (Table 11-1)
  std::string abstract_text;    // Required
  std::string content;          // Required
  std::string spatial_extent;   // Required
  std::string specific_purpose; // Required
  std::vector<std::string> acronyms;
  std::string temporal_extent;
};

struct PsMetadata {
  std::string title;            // Required (Table 11-2)
  std::string version;          // Required
  std::string date;             // Required ISO 8601 YYYY-MM-DD
  std::vector<std::string> languages; // Required 1..*
  std::string contact;          // Required
  std::string identifier;       // Required persistent unique ID (e.g. INT.IHO.S-101.2.0.0)
  std::string maintenance;      // Required
  std::string classification;
  std::string url;              // Optional; must be valid http/https/ftp URL when provided
  PsCompliancyCategory compliancy_category{PsCompliancyCategory::Unspecified};
  bool is_navigation_product{false};
};

struct PsScope {
  std::string scope_id;         // Required, unique within specification (§11-5)
  std::string level;
  std::string level_name;
  std::string level_description;
  std::string coverage;
  std::string extent;
};

struct PsIdentification {
  bool present{false};
  std::string scope_id;         // Optional; must resolve if non-empty
  std::string title;            // Required (Table 11-4)
  std::string abstract_text;    // Required
  std::string geographic_description; // Required
  std::string spatial_resolution;     // Required
  std::string purpose;          // Required
  std::vector<std::string> languages; // Required 1..* (ISO 639-2 3-letter or "not applicable")
  std::string alternate_title;
  std::vector<std::string> topic_categories;
  std::string classification;
  std::string spatial_representation_type;
  std::vector<std::string> points_of_contact;
  std::string use_limitation;
};

struct PsCoverageEntry {
  std::string coverage_id;      // Required, unique within scope (Table 11-6)
  std::string description;      // Required
  std::string coverage_type;    // Required
  std::string specification;    // Required
};

struct PsContentStructure {
  std::string scope_id;         // Must resolve to PsScope
  PsContentKind kind{PsContentKind::Feature};
  // Feature-based (§11-7.1, Table 11-5):
  std::string application_schema;
  std::string feature_catalogue;
  bool has_machine_readable_fc{true};
  bool has_human_readable_fc{true};
  // Coverage/Imagery-based (§11-7.2, Table 11-6):
  std::vector<PsCoverageEntry> coverages;
  // Reference Systems (§11-7.3, Table 11-7):
  std::vector<std::string> spatial_reference_systems; // >= 1
  // Object Identifiers (§11-7.4 & Appendix 11-E):
  PsObjectIdStrategy object_id_strategy{PsObjectIdStrategy::Unspecified};
  std::string object_id_construction_rule; // Required when NamespaceLocalId
  bool uses_interoperability_identifier{false};
};

struct PsDataQuality {
  std::string scope_id;         // Must resolve to PsScope
  std::string overview;         // Purpose / lineage summary
  std::string completeness;     // Non-empty or "not applicable"
  std::string logical_consistency;
  std::string positional_accuracy;
  std::string temporal_accuracy;
  std::string thematic_accuracy;
};

struct PsDataCapture {
  bool present{false};
  std::string scope_id;
  std::string data_source;      // Required (§11-9)
  std::string production_process; // Required
  std::string reference_url;    // Optional; valid URL when provided
};

struct PsMaintenance {
  bool present{false};
  std::string scope_id;
  std::string update_frequency; // Required when section present (§11-10)
  std::string data_source;      // Required when section present
  std::string production_process; // Required when section present
};

struct PsPortrayal {
  bool present{false};
  std::string scope_id;
  std::string portrayal_library_citation; // Part 9 citation
};

struct PsEncoding {
  std::string scope_id;         // Must resolve to PsScope
  std::vector<std::string> format_names; // >= 1 (e.g. ISO/IEC 8211, GML, HDF5)
  std::string character_set;    // Required (e.g. utf8)
  PsGmlGeometryEncoding gml_geometry_encoding{PsGmlGeometryEncoding::Unspecified};
  std::string gml_schema_namespace;
};

struct PsDelivery {
  bool present{false};
  std::string scope_id;
  double transfer_size_mb{0.0}; // Must be > 0 when present (§11-13)
  std::string medium_name;      // Required when present
  std::string other_delivery_info; // Required when present
};

struct PsMetadataSignature {
  bool present{false};
  std::string scope_id;
  bool conforms_part4_metadata{true};
  bool uses_part17_exchange{true};
  std::string signature_scheme{"S100p15"}; // Non-Part15 triggers Warning (§11-16)
};

struct PsAdditionalInfo {
  bool present{false};
  std::string summary;
};

struct ProductSpecificationSpec {
  PsOverview overview;
  PsMetadata metadata;
  std::vector<PsScope> scopes;
  PsIdentification identification;
  std::vector<PsContentStructure> contents;
  std::vector<PsDataQuality> qualities;
  PsDataCapture data_capture;
  PsMaintenance maintenance;
  PsPortrayal portrayal;
  std::vector<PsEncoding> encodings;
  PsDelivery delivery;
  PsMetadataSignature metadata_signature;
  PsAdditionalInfo additional_info;
};

struct PsSectionStatus {
  std::string code;     // "a".."m"
  std::string clause;   // "11-4".."11-15"
  std::string title;
  bool mandatory{true};
  bool present{false};
};

struct PsDiagnostic {
  std::string code; // MissingMandatorySection, MissingOverviewField, MissingMetadataField,
                    // InvalidMetadataDate, InvalidUrl, InvalidCompliancyCategory,
                    // MissingScope, DuplicateScopeId, UnresolvedScopeRef,
                    // MissingIdentificationField, InvalidIdentificationLanguage,
                    // InvalidContentStructure, DuplicateCoverageId, FeatureCatalogueFormWarning,
                    // MissingSpatialReferenceSystem, MissingObjectIdConstructionRule,
                    // IncompleteDataQuality, MissingDataCaptureField, MissingMaintenanceField,
                    // MissingNavigationPortrayalWarning, InvalidEncoding,
                    // GmlEncodingConstraintWarning, InvalidDeliveryMedium,
                    // NonPart15SignatureWarning
  PsIssueSeverity severity{PsIssueSeverity::Invalid};
  std::string clause; // e.g. "11-3", "11-4", "11-5", "11-7.4", "11-8", "11-12.1", "11-16"
  std::string subject;
  std::string detail;
};

struct ProductSpecificationReport {
  PsVerdict verdict{PsVerdict::Valid};
  std::string identifier;
  std::string title;
  std::string version;
  PsCompliancyCategory compliancy_category{PsCompliancyCategory::Unspecified};
  std::size_t scope_count{0};
  std::size_t mandatory_sections_present{0};
  std::size_t mandatory_sections_total{10};
  std::size_t optional_sections_present{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<PsSectionStatus> sections; // Fixed 13 entries (a..j mandatory, k..m optional)
  std::vector<PsDiagnostic> diagnostics;
};

ProductSpecificationReport evaluate_product_specification(const ProductSpecificationSpec& spec);

bool parse_product_specification_ini(std::string_view text,
                                     ProductSpecificationSpec* out,
                                     std::string* error = nullptr);
bool load_product_specification_file(const std::filesystem::path& path,
                                     ProductSpecificationSpec* out,
                                     std::string* error = nullptr);

std::string format_product_specification_text(const ProductSpecificationReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 13 节结构完备性（`§11-3`）
- 报告固定输出 `a`–`j`（10 项必选：Overview、Specification scopes、Data product identification、Data content and structure、Reference systems、Data quality、Data capture / DCEG、Data product format、Data product delivery、Metadata）及 `k`–`m`（3 项可选：Data Maintenance、Portrayal、Additional Information）；
- 缺失任一必选章节（`a`–`j`）记 `MissingMandatorySection`（`Invalid`）。

### 3.2 Overview、元数据、Scopes 与产品识别（`§11-4`–`§11-6`）
- `PsOverview`：`title`/`abstract_text`/`content`/`spatial_extent`/`specific_purpose` 必填 → 缺失记 `MissingOverviewField`（`Invalid`）。
- `PsMetadata`：`title`/`version`/`date`（合法 `YYYY-MM-DD`）/`languages`（`>=1`）/`contact`/`identifier`/`maintenance` 必填；`url` 若非空须为合法 URL；`compliancy_category == Unknown` 判 `InvalidCompliancyCategory`（`Invalid`）。
- `PsScope`：至少 1 个 scope，`scope_id` 非空且唯一（空/缺记 `MissingScope`，重复记 `DuplicateScopeId`）；所有章节引用的非空 `scope_id` 须命中已定义 scope（否则 `UnresolvedScopeRef`，`Invalid`）。
- `PsIdentification`：`title`/`abstract_text`/`geographic_description`/`spatial_resolution`/`purpose`/`languages`（`>=1`，每项为 3 字母 ISO 639-2 码或 `"not applicable"`）必填 → 否则 `MissingIdentificationField` / `InvalidIdentificationLanguage`（`Invalid`）。

### 3.3 内容结构、CRS、对象标识、质量与编码/交付/签名（`§11-7`–`§11-16`）
- `Feature` 类型：`application_schema` 与 `feature_catalogue` 必填（缺失记 `InvalidContentStructure`，`Invalid`）；若仅提供机读或人读其一（`!has_machine_readable_fc || !has_human_readable_fc`），记 `FeatureCatalogueFormWarning`（冻结为 **`Warning`**）。
- `Coverage`/`Imagery` 类型：至少 1 条 `PsCoverageEntry`，每条 `coverage_id`（scope 内唯一）、`description`/`coverage_type`/`specification` 必填（否则 `InvalidContentStructure` / `DuplicateCoverageId`，`Invalid`）。
- `spatial_reference_systems` 每个内容分区至少 1 项非空（缺失记 `MissingSpatialReferenceSystem`，`Invalid`）。
- `object_id_strategy == NamespaceLocalId` 且 `object_id_construction_rule.empty()` → `MissingObjectIdConstructionRule`（`Invalid`）。
- `PsDataQuality`：5 项质量要素（`completeness`/`logical_consistency`/`positional_accuracy`/`temporal_accuracy`/`thematic_accuracy`）须全部非空（允许 `"not applicable"`），漏列记 `IncompleteDataQuality`（`Invalid`）。
- `PsDataCapture` / `PsMaintenance`：必填字段缺失记 `MissingDataCaptureField` / `MissingMaintenanceField`（`Invalid`）；URL 非法记 `InvalidUrl`（`Invalid`）。
- `PsPortrayal`：当 `metadata.is_navigation_product || metadata.compliancy_category == Category4` 且未提供非空 `portrayal_library_citation` → `MissingNavigationPortrayalWarning`（冻结为 **`Warning`**）。
- `PsEncoding`：`format_names` 非空且 `character_set` 非空（否则 `InvalidEncoding`，`Invalid`）；若 `format_names` 含 `GML`（不区分大小写）而缺 `gml_geometry_encoding` 或 `gml_schema_namespace` → `GmlEncodingConstraintWarning`（冻结为 **`Warning`**）。
- `PsDelivery`：启用时 `transfer_size_mb > 0`（有限）且 `medium_name`/`other_delivery_info` 非空 → 否则 `InvalidDeliveryMedium`（`Invalid`）。
- `PsMetadataSignature`：若 `signature_scheme` 非空且非 `S100p15` / `Part15`（不区分大小写）→ `NonPart15SignatureWarning`（冻结为 **`Warning`**）。
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- 仅接受 `[overview]`、`[metadata]`、`[scope.<id>]`、`[identification]`、`[content.<scope>]`、`[coverage.<scope>.<id>]`、`[quality.<scope>]`、`[data_capture]`、`[maintenance]`、`[portrayal]`、`[encoding.<scope>]`、`[delivery]`、`[metadata_signature]`、`[additional_info]`；
- 缺失文件、非法枚举/数字格式或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--product-spec <file>`：加载并评估 Part 11 INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-product-spec`：输出 `format_product_specification_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--product-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Product Specifications (Part 11)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+D`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Product Spec, Category & Section Summary**：Identifier/Title/Version、Compliancy Category、Mandatory 10/10 & Optional 计数与 Overall Verdict；
  2. **Sections, Scopes & Diagnostics Table**：精简列宽展示 13 节状态、Scope/编码/质量摘要与诊断明细（含条款号），无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Product Specifications (Part 11)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_product_specifications`
覆盖：完整 S-101（要素型、`category4`、ISO 8211 + Part 9 图示）、S-102（覆盖型、HDF5）及混合多 Scope 产品规范全绿 `Valid`；缺失必选章节（a–j）、Table 11-1/11-2/11-4 必填字段、非法 `compliancyCategory`/日期/URL、重复 `scopeIdentification` 与悬空 `scope_id`、要素型缺 `applicationSchema`/`featureCatalogue`、覆盖型重复 `coverageID`、CRS 为空、`namespace+localId` 缺构造规则、质量 5 要素漏列、编码缺 `formatName`/`characterSet`、`transferSize <= 0`；3 类 `Warning`（航海/`category4` 缺图示库、GML 缺 `§11-12.1` 约束、非 Part 15 签名方案）；INI 合法/非法路径与 `format_product_specification_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_product_specifications`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_product_specifications$"`。
- CLI `--dump-product-spec` 退码 `0`，非法/缺失 `--product-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_PRODUCT_SPEC_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `ps_default_off.png`（默认折叠基线）；
  2. `ps_day_panel.png`（Day 调色板展开面板）；
  3. `ps_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `ps_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
