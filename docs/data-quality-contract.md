# `IHO-S100-DATA-QUALITY` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-DATA-QUALITY`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 4c — *Metadata – Data Quality***（§4c-1 至 §4c-3.2、Appendix 4c-A UML、Appendix 4c-B Normative Data Dictionary ISO Lines 78–107、Appendix 4c-C Hydrographic Quality Metadata 15 类水文质量子类，及引用的 ISO 19113 / 19114 / 19115 / 19138：`DQ_DataQuality`、`DQ_Scope`、`LI_Lineage` / `LI_ProcessStep` / `LI_Source`、`DQ_Element`、`DQ_ConformanceResult` / `DQ_QuantitativeResult`、§4c-3.1 度量一致性冲突检测、§4c-3.2 层级链与环路检测）
- **基线提交**：`origin/main` = `862fe957c2855d94ad168750b0088574ed18d4d9`（`IHO-S100-ONLINE-EXCHANGE` 正式 Closed，CI #211 `51550767454` 双绿：Ubuntu 125/125、Windows 120/120）
- **输入 BRIEF**：`/workspace/research/iho-s100-data-quality/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/data_quality.hpp`
  - `src/core/data_quality.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_data_quality.cpp` → CTest **`s100_data_quality`**（原生）
  - `tests/test_viewer_data_quality.cpp` → CTest **`viewer_data_quality`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_data_quality$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*`、`pick_governance.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 125 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/data_quality.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class DqScopeLevel : std::uint8_t {
  Dataset = 1,
  Series = 2,
  Feature = 3,
  FeatureType = 4,
  Attribute = 5,
  AttributeType = 6,
  Tile = 7,
  Model = 8
};

enum class DqCategory : std::uint8_t {
  Completeness = 1,
  LogicalConsistency = 2,
  PositionalAccuracy = 3,
  TemporalAccuracy = 4,
  ThematicAccuracy = 5
};

// All 15 Appendix 4c-C hydrographic quality metadata subclasses
enum class DqElementType : std::uint8_t {
  CompletenessCommission = 1,
  CompletenessOmission = 2,
  ConceptualConsistency = 3,              // accepts DQ_ConceptualConsistancy alias
  DomainConsistency = 4,                  // accepts DQ_DomainConsistancy alias
  FormatConsistency = 5,                  // accepts DQ_FormatConsistancy alias
  TopologicalConsistency = 6,
  AbsoluteExternalPositionalAccuracy = 7,
  RelativeInternalPositionalAccuracy = 8,
  GriddedDataPositionalAccuracy = 9,
  AccuracyOfATimeMeasurement = 10,
  TemporalConsistency = 11,               // accepts DQ_TemporalConsistancy alias
  TemporalValidity = 12,
  ThematicClassificationCorrectness = 13,
  NonQuantitativeAttributeAccuracy = 14,
  QuantitativeAttributeAccuracy = 15
};

enum class DqEvaluationMethodType : std::uint8_t {
  Unspecified = 0,
  DirectInternal = 1,
  DirectExternal = 2,
  Indirect = 3
};

enum class DqThresholdOp : std::uint8_t {
  None = 0,
  LessEqual = 1,    // <=
  Less = 2,         // <
  GreaterEqual = 3, // >=
  Greater = 4       // >
};

enum class DqResultKind : std::uint8_t {
  Conformance = 1,
  Quantitative = 2
};

enum class DqIssueSeverity : std::uint8_t {
  Invalid = 1,        // Structural / cardinality / conditional-mandatory violation
  NonConformant = 2,  // pass == false, quantitative threshold breach, or §4c-3.1 conflict
  Warning = 3         // Non-blocking advisory (e.g. MissingLevelDescription)
};

enum class DqVerdict : std::uint8_t {
  Conformant = 1,
  Warning = 2,
  NonConformant = 3,
  Invalid = 4
};

struct DqScope {
  DqScopeLevel level{DqScopeLevel::Dataset};
  std::string level_description; // Conditionally expected when level != Dataset && level != Series
  std::string extent;            // Optional
};

struct DqProcessStep {
  std::string step_id;
  std::string description; // M [1]
  std::string rationale;
  std::string date_time;   // Optional ISO-8601
  std::string processor;
  std::string source_ref;
};

struct DqSource {
  std::string source_id;
  std::string description;      // C: required if source_extent empty
  std::string source_extent;    // C: required if description empty
  int scale_denominator{0};     // Optional; if > 0 must be positive (negative => Invalid)
  bool has_scale_denominator{false};
  std::string reference_system;
  std::string citation;
  std::string source_step_ref;
};

struct DqLineage {
  std::string statement; // C [0..1]
  std::vector<DqProcessStep> process_steps;
  std::vector<DqSource> sources;
};

struct DqResult {
  DqResultKind kind{DqResultKind::Conformance};
  // Conformance fields:
  std::string specification;
  std::string explanation;
  bool pass{true};
  // Quantitative fields:
  std::string value_type;
  std::string value_unit;
  std::vector<double> values;
  std::string error_statistic; // e.g. RMSE, LE90, CE90, CE95, 1Sigma, 2Sigma, 3Sigma
  DqThresholdOp threshold_op{DqThresholdOp::None};
  double threshold{0.0};
};

struct DqElement {
  std::string element_id;
  DqElementType type{DqElementType::CompletenessCommission};
  std::string name_of_measure;
  std::string measure_identification; // IHO_DqMeasure
  std::string measure_description;
  DqEvaluationMethodType evaluation_method_type{DqEvaluationMethodType::Unspecified};
  std::string evaluation_method_description;
  std::string evaluation_procedure;
  std::string date_time;
  std::vector<DqResult> results;      // M [1..2]
};

struct DqRecord {
  std::string record_id;
  std::string parent_id; // Optional §4c-3.2 hierarchy link
  DqScope scope;
  bool has_lineage{false};
  DqLineage lineage;
  std::vector<DqElement> elements;
};

struct DqAuditIssue {
  std::string record_id;
  std::string element_id;
  std::string code; // MissingReportAndLineage, InvalidHierarchyLink, EmptyLineage,
                    // MissingLineageStatement, MissingProcessStepDescription, InvalidDateTime,
                    // IncompleteSource, InvalidScaleDenominator, MissingResult,
                    // ResultCountExceeded, IncompleteConformanceResult, InvalidQuantitativeResult,
                    // NonConformant, QuantitativeThresholdBreach, InconsistentQualityMeasure,
                    // MissingLevelDescription
  DqIssueSeverity severity{DqIssueSeverity::Invalid};
  std::string detail;
};

struct DqElementSummary {
  std::string record_id;
  std::string element_id;
  DqCategory category{DqCategory::Completeness};
  DqElementType type{DqElementType::CompletenessCommission};
  std::string measure_label;
  DqVerdict status{DqVerdict::Conformant};
  std::string result_summary;
};

struct DataQualitySpec {
  std::vector<DqRecord> records;
};

struct DataQualityReport {
  DqVerdict verdict{DqVerdict::Conformant};
  std::size_t total_records{0};
  std::size_t total_elements{0};
  std::size_t lineage_count{0};
  std::size_t conformant_element_count{0};
  std::size_t non_conformant_element_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t non_conformant_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<DqAuditIssue> issues;
  std::vector<DqElementSummary> element_summaries;
};

DqCategory dq_category_of(DqElementType type);
bool parse_dq_element_type(std::string_view name, DqElementType* out);
bool is_valid_iso8601_datetime(std::string_view text);

DataQualityReport evaluate_data_quality(const DataQualitySpec& spec);

bool parse_data_quality_ini(std::string_view text,
                            DataQualitySpec* out,
                            std::string* error = nullptr);
bool load_data_quality_spec(const std::filesystem::path& path,
                            DataQualitySpec* out,
                            std::string* error = nullptr);

std::string format_data_quality_text(const DataQualityReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 `DQ_DataQuality`、`DQ_Scope` 与 §4c-3.2 层级链（ISO Lines 78–81）
- 每条记录必须至少提供 `report`（`elements` 非空）或 `lineage`（`has_lineage == true`）之一，否则记 `Invalid` 违规 `MissingReportAndLineage`；
- `scope.level` 非 `Dataset` 且非 `Series` 时若 `level_description` 为空 → 记非阻断 `Warning`（`MissingLevelDescription`）；
- `parent_id` 非空时必须指向已存在的其他 `record_id` 且不得形成自环或有向环，否则记 `Invalid`（`InvalidHierarchyLink`）。

### 3.2 `LI_Lineage` / `LI_ProcessStep` / `LI_Source`（ISO Lines 82–98）
- `has_lineage == true`：
  - `statement`、`process_steps`、`sources` 三者皆空 → `Invalid`（`EmptyLineage`）；
  - 当 `scope.level` 为 `Dataset` 或 `Series` 且 `statement` 为空（即使存在 `process_steps`/`sources`）→ 按 Line 83 记 `Invalid`（`MissingLineageStatement`）；
  - 每条 `DqProcessStep`：`description` 为空 → `Invalid`（`MissingProcessStepDescription`）；若提供了 `date_time` 但不符合 ISO-8601 → `Invalid`（`InvalidDateTime`）；
  - 每条 `DqSource`：`description` 与 `source_extent` 皆空 → `Invalid`（`IncompleteSource`）；若 `has_scale_denominator && scale_denominator <= 0` → `Invalid`（`InvalidScaleDenominator`）。

### 3.3 `DQ_Element`、15 类子类与 `DQ_Result` `[1..2]` 基数（ISO Lines 99–107 & Appendix 4c-C）
- `parse_dq_element_type` 支持全部 15 类标准类名，并兼容 Part 4c 原文 `DQ_ConceptualConsistancy`、`DQ_DomainConsistancy`、`DQ_FormatConsistancy`、`DQ_TemporalConsistancy` 拼写别名；
- `results.empty()` → `Invalid`（`MissingResult`）；`results.size() > 2` → `Invalid`（`ResultCountExceeded`）；
- `DQ_ConformanceResult`：`specification` 或 `explanation` 为空 → `Invalid`（`IncompleteConformanceResult`）；`pass == false` → `NonConformant`（`NonConformant`）；
- `DQ_QuantitativeResult`：`value_type` 或 `value_unit` 为空、或 `values` 为空或含 NaN/Inf → `Invalid`（`InvalidQuantitativeResult`）；若设置了 `threshold_op != None` 且任一 `v` 不满足 `v <op> threshold` → `NonConformant`（`QuantitativeThresholdBreach`）。

### 3.4 §4c-3.1 度量一致性冲突检测与总判优先级
- 同一 `DQ_Element` 同时包含 `DQ_ConformanceResult` 与带阈值的 `DQ_QuantitativeResult` 时：若 `conformance.pass == true` 但定量值违反阈值，或 `conformance.pass == false` 但定量值全部满足阈值 → 记 `NonConformant`（`InconsistentQualityMeasure`）；
- 同一 `DQ_Record` 内出现相同非空 `measure_identification` 且其中一个合规另一个不合规 → 记 `NonConformant`（`InconsistentQualityMeasure`）；
- **确定性 `DqVerdict` 优先级**：`Invalid`（`invalid_issue_count > 0`）> `NonConformant`（`non_conformant_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Conformant`。

### 3.5 轻量 UTF-8 INI 语法（零外部依赖）
- `[record.<id>]`（至少 1 节）：`parent_id`、`scope_level`、`level_description`、`extent`、`has_lineage`、`lineage_statement`；
- `[step.<id>]`、`[source.<id>]`、`[element.<id>]`、`[result.<id>]`；
- 缺失文件、非法枚举/数字、悬空引用或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--dq-spec <file>`：加载并评估 Part 4c INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-dq`：输出 `format_data_quality_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--dq-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Data Quality Metadata` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+J`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Quality & Lineage Summary**：Overall Verdict、Records/Scope、Lineage 计数、Conformant/NonConformant/Invalid/Warning 计数；
  2. **Quality Elements & Results Table**：精简列宽展示质量类别/子类、度量/评估方式、定量值或合规结论与状态，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Data Quality Metadata` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_data_quality`
覆盖：`DQ_DataQuality` 必填与条件规则、`DQ_Scope` `MissingLevelDescription` 告警、`LI_Lineage`/`LI_ProcessStep`/`LI_Source` 条件规则、全部 15 类水文质量子类及 `Consistancy` 拼写别名、`DQ_Result` `[1..2]` 基数校验、§4c-3.1 度量一致性冲突检测、§4c-3.2 层级链与环路检测、总判优先级、INI 合法/非法路径与 `format_data_quality_text` 断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_data_quality`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_data_quality$"`。
- CLI `--dump-dq` 退码 `0`，非法/缺失 `--dq-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_DQ_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `dq_default_off.png`（默认折叠基线）；
  2. `dq_day_panel.png`（Day 调色板展开面板）；
  3. `dq_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `dq_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
