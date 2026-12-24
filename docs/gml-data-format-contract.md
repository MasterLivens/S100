# `IHO-S100-GML-DATA-FORMAT` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-GML-DATA-FORMAT`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 10b — *GML Data Format***（§10b-8 至 §10b-15 及 Appendix 10b-B：命名空间无关 `Dataset` 根与成员解析、`DatasetIdentificationInformation` 13 项头字段与 Base/Update 编号一致性、`gml:Envelope` CRS 继承与 OGC URI 校验、Inline/By-Reference 几何与 `scaleMinimum`/`scaleMaximum`/`maskReference`、曲线插值与 Compliance Level 1/2 判定、§10b-10.2 不支持 GML 构造拒收、`gml:id` 唯一性与内部 `#id` 引用解析、`xlink:role`/`arcrole` 与 GML 3.3 中间关联类检测）
- **基线提交**：`origin/main` = `fe6be7fb17744dbcbb86ab84f6d67b71d51db597`（`IHO-S100-DATA-PROTECTION-PERMITS` 正式 Closed，CI #214 `51565516620` 双绿：Ubuntu 131/131、Windows 126/126）
- **输入 BRIEF**：`/workspace/research/iho-s100-gml-data-format/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 与既有 `nav_warning.*` 的正交边界
- 既有 `nav_warning.*` 仅解析 S-124 航行警告的特定子集；
- 本刀落地产品无关的 **S-100 Part 10b 通用 GML 解析与合规审计底座**（服务 S-122/S-123/S-124/S-127/S-128/S-129/S-131 等全部 GML 产品），**严禁改动 `nav_warning.*`**；可复用 `s100_core` 已链接的树内 `pugixml`，**零 Qt、零新增第三方库、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零网络 I/O、零新增外部依赖）：
  - `include/s100/gml_data_format.hpp`
  - `src/core/gml_data_format.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_gml_data_format.cpp` → CTest **`s100_gml_data_format`**（原生）
  - `tests/test_viewer_gml_data_format.cpp` → CTest **`viewer_gml_data_format`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_gml_data_format$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `nav_warning.*`、`data_protection_permits.*`、`crs.*`、`data_quality.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 131 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/gml_data_format.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零网络 I/O：

```cpp
enum class GmlIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class GmlVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class GmlMemberKind : std::uint8_t {
  Feature = 1,
  Information = 2,
  Spatial = 3
};

struct GmlDatasetIdentification {
  bool present{false};
  std::string encoding_specification;         // Expected "S-100 Part 10b"
  std::string encoding_specification_edition; // e.g. "1.0"
  std::string product_identifier;             // e.g. "S-122", "S-127"
  std::string product_edition;
  std::string application_profile;            // "1" (base) or "2" (update)
  std::string dataset_file_identifier;        // No '/' or '\'
  std::string dataset_title;
  std::string dataset_reference_date;         // YYYY-MM-DD
  std::string dataset_language;               // 3-char ISO 639-2/T
  std::string dataset_abstract;               // Optional
  std::vector<std::string> topic_categories;  // 1..*, "extraTerrestrial" forbidden
  std::string dataset_purpose;                // "Base" or "Update"
  bool has_update_number{false};
  int update_number{0};
};

struct GmlEnvelope {
  bool present{false};
  std::string srs_name;
  int srs_dimension{0};
  std::string lower_corner;
  std::string upper_corner;
};

struct GmlAssociationSummary {
  std::string property_name;
  std::string href;
  std::string role;
  std::string arcrole;
  bool is_internal_ref{false};
  bool resolved{false};
  bool has_intermediate_class{false};
  std::string intermediate_class_name;
  std::string intermediate_gml_id;
};

struct GmlMemberSummary {
  GmlMemberKind kind{GmlMemberKind::Feature};
  std::string local_name;
  std::string gml_id;
  std::size_t simple_attribute_count{0};
  std::size_t complex_attribute_count{0};
  std::size_t inline_geometry_count{0};
  std::size_t ref_geometry_count{0};
  std::size_t masked_geometry_count{0};
  std::size_t scaled_geometry_count{0};
  std::string effective_srs_name;
  std::vector<std::string> geometry_types;
  std::vector<std::string> interpolations;
  std::vector<GmlAssociationSummary> associations;
};

struct GmlDiagnostic {
  std::string code; // XmlParseError, InvalidRootElement, ReservedElementName,
                    // MissingDatasetIdentification, MissingHeaderField, InvalidFileIdentifier,
                    // InvalidReferenceDate, InvalidLanguageCode, ProhibitedTopicCategory,
                    // UpdateMetadataMismatch, MissingSrsName, NonStandardSrsUri,
                    // DuplicateGmlId, UnresolvedReference, MissingAssociationRole,
                    // UnsupportedGmlConstruct, MissingUpdateGmlId
  GmlIssueSeverity severity{GmlIssueSeverity::Invalid};
  std::string subject;
  std::string detail;
};

struct GmlDatasetReport {
  GmlVerdict verdict{GmlVerdict::Valid};
  int compliance_level{1}; // 1 or 2 (§10b-10.3 Table 10b-2)
  std::string root_local_name;
  GmlDatasetIdentification identification;
  GmlEnvelope envelope;
  std::size_t feature_count{0};
  std::size_t information_count{0};
  std::size_t spatial_count{0};
  std::size_t association_count{0};
  std::size_t intermediate_association_class_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<GmlMemberSummary> members;
  std::vector<GmlDiagnostic> diagnostics;
};

GmlDatasetReport parse_and_validate_gml_dataset(std::string_view xml_text);
bool load_and_validate_gml_dataset(const std::filesystem::path& path,
                                   GmlDatasetReport* out,
                                   std::string* io_error = nullptr);

std::string format_gml_dataset_text(const GmlDatasetReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 根结构、命名空间无关与保留名（§10b-8.3、§10b-9、§10b-10）
- 匹配任何 XML 标签/属性时剥离命名空间前缀（`prefix:localName` → `localName`）；
- XML 解析失败记 `XmlParseError`（`Invalid`）；根本地名非 `Dataset` 记 `InvalidRootElement`（`Invalid`）；
- 成员要素/信息对象本地名不得为 `geometry` 或 `Dataset`（违反记 `ReservedElementName`，`Invalid`）。

### 3.2 `DatasetIdentificationInformation` 13 项头字段与 Base/Update 一致性（§10b-11.5、§10b-11.6.1 Table 10b-4）
- 必填块缺失记 `MissingDatasetIdentification`（`Invalid`）；
- 逐项核验 12 项必填字段（`datasetAbstract` 可选）：`encodingSpecification` 应为 `"S-100 Part 10b"`、`datasetFileIdentifier` 不得含 `/` 或 `\`（`InvalidFileIdentifier`）、`datasetReferenceDate` 须为 `YYYY-MM-DD`（`InvalidReferenceDate`）、`datasetLanguage` 须为 3 字母 ISO 639-2/T（`InvalidLanguageCode`）、`datasetTopicCategory` 至少 1 项且严禁 `"extraTerrestrial"`（`ProhibitedTopicCategory`）；
- Base/Update 一致性：`datasetPurpose == "Base"` 且 `applicationProfile == "1"` 须 `updateNumber == 0`；`datasetPurpose == "Update"` 且 `applicationProfile == "2"` 须 `updateNumber >= 1`；矛盾或未知值记 `UpdateMetadataMismatch`（`Invalid`）。

### 3.3 CRS 继承、几何/插值、Compliance Level 1/2 与不支持构造拒收（§10b-10.1–§10b-10.3、§10b-11.7）
- 每个空间对象/内联几何继承自身 `srsName` 或外层 `Envelope/@srsName`；均缺失记 `MissingSrsName`（`Invalid`）；非 `http(s)://www.opengis.net/def/crs/...` OGC URI 记 `NonStandardSrsUri`（`Warning`）；
- 支持 Inline 与 By-Reference（`xlink:href="#id"`）几何（同时存在时 Inline 优先），解析 `scaleMinimum`、`scaleMaximum` 与 `maskReference`；
- Compliance Level：默认 `1`；出现 S-100 扩展 `ArcByCenterPoint` / `CircleByCenterPoint`（非 `gml:` 前缀）或 Level 2 曲线插值（`circularArcCenterPointWithRadius`、`circularArc3Points`、`elliptical`、`conic`、`polynomialSpline`）时提升为 `2`；
- 拒收 §10b-10.2 不支持构造：原生 `gml:CircleByCenterPoint`、`gml:ArcByCenterPoint`，时间原语（`TimeInstant`/`TimePeriod`/`TimePosition`），拓扑（`TopoComplex`/`TopoPoint`/`TopoCurve`/`TopoSurface`），覆盖（`RectifiedGridCoverage`/`GridCoverage`/`MultiPointCoverage`）→ 记 `UnsupportedGmlConstruct`（`Invalid`）。

### 3.4 成员分类、`gml:id` 唯一性、关联与 Update 规则（§10b-8.4、§10b-11.5）
- 全集 `gml:id` 唯一，重复记 `DuplicateGmlId`（`Invalid`）；内部 `#id` 引用无法命中 `gml:id` 索引记 `UnresolvedReference`（`Invalid`）；
- 要素/信息关联缺失 `xlink:role` 与 `xlink:arcrole` 二者记 `MissingAssociationRole`（`Warning`）；识别 GML 3.3 中间关联类元素并计数；
- `datasetPurpose == "Update"` 时每个 Feature/Information 必须具有非空 `gml:id`（缺失记 `MissingUpdateGmlId`，`Invalid`）；
- **总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--gml-dataset <file>`：加载并评估 Part 10b GML 文件；缺失参数或文件不可读时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-gml`：输出 `format_gml_dataset_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效可读 `--gml-dataset` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `GML Dataset (Part 10b)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+G`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Dataset Identification & Verdict Summary**：Product/Edition、Purpose/Update#、Compliance Level (1/2)、Overall Verdict、Feature/Info/Spatial/Assoc 计数与 Envelope SRS；
  2. **Members & Diagnostics Table**：精简列宽展示成员类型、`gml:id`、几何/关联摘要及诊断条目，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `GML Dataset (Part 10b)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_gml_data_format`
覆盖：有效 Base（如 S-122/S-127）与有效 Update GML、Level 1 vs Level 2 合规等级、CRS 继承与非 OGC URI 告警、Inline vs By-Reference 几何与 `scaleMinimum`/`maskReference`、GML 3.3 中间关联类与缺失 `role`/`arcrole` 告警、`DuplicateGmlId`、`UnresolvedReference`、`UnsupportedGmlConstruct`、`UpdateMetadataMismatch`、`MissingUpdateGmlId`、`ProhibitedTopicCategory`、`ReservedElementName`、畸形 XML，以及 `format_gml_dataset_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_gml_data_format`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_gml_data_format$"`。
- CLI `--dump-gml` 退码 `0`，缺失/不可读 `--gml-dataset` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_GML_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `gml_default_off.png`（默认折叠基线）；
  2. `gml_day_panel.png`（Day 调色板展开面板）；
  3. `gml_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `gml_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
