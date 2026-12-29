# `IHO-S100-CONCEPT-DATA-DICTIONARY` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-CONCEPT-DATA-DICTIONARY`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 2a — *Concept and Data Dictionary Registers***（ISO 19126:2008 Conformance Class 2 Profile：`§2a-1`–`§2a-4.2`，覆盖 Concept Register `S100_Concept` 与 Data Dictionary Register `S100_CD_Feature`、`S100_CD_Information`、`S100_CD_SimpleAttribute`、`S100_CD_ComplexAttribute`、`S100_CD_AttributeUsage`、`S100_CD_AttributeConstraints`、`S100_CD_EnumeratedValue` 及全部 3 个枚举 `S100_CD_FeatureUseType`、`S100_CD_QuantitySpecification`、`S100_CD_AttributeValueType`）
- **基线提交**：`origin/main` = `37c8bc584678bab8007b533884fcf1d1b694cad5`（`IHO-S100-REGISTER-MANAGEMENT` 正式 Closed，CI #223 `52525854946` 双绿：Ubuntu 149/149、Windows 93/93 + 51 viewer = 144/144）
- **输入 BRIEF**：`/workspace/research/iho-s100-concept-data-dictionary/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `register_management.*` 覆盖 Part 2 通用注册表治理，`feature_catalogue.*` 覆盖 Part 5 XML 要素目录；
- 本刀作为完全独立的正交模块落地 **S-100 Part 2a 概念注册表与数据字典注册表（`S100_Concept` / `S100_CD_*`）校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不涉 Part 2b Portrayal Register 与在线 GI Registry 同步）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/concept_data_dictionary.hpp`
  - `src/core/concept_data_dictionary.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_concept_data_dictionary.cpp` → CTest **`s100_concept_data_dictionary`**（原生）
  - `tests/test_viewer_concept_data_dictionary.cpp` → CTest **`viewer_concept_data_dictionary`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_concept_data_dictionary$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `register_management.*`、`product.hpp`、`product_specifications.*`、`conceptual_schema.*`、`imagery_gridded_data.*`、`gfm.*`、`spatial_schema.*`、`core_metadata.*`、`imagery_gridded_metadata.*`、`coverage.*`、`hdf5_product.*`、`feature_catalogue.*`、`data_quality.*`、`crs.*`、`gml_data_format.*`、`data_protection_permits.*`、`exchange_set.*`、`iso8211.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 149 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/concept_data_dictionary.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class CdIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class CdVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §2a-4.2.5 S100_CD_FeatureUseType (4 literals)
enum class CdFeatureUseType : std::uint8_t {
  Geographic = 1,
  Meta = 2,
  Cartographic = 3,
  Theme = 4
};

// §2a-4.2.8 S100_CD_QuantitySpecification (16 literals)
enum class CdQuantitySpecification : std::uint8_t {
  None = 0,
  AngularVelocity = 1,
  Area = 2,
  Density = 3,
  Duration = 4,
  Frequency = 5,
  Length = 6,
  Mass = 7,
  PlaneAngle = 8,
  Power = 9,
  Pressure = 10,
  Salinity = 11,
  Speed = 12,
  Temperature = 13,
  Volume = 14,
  Weight = 15,
  OtherQuantity = 16
};

// §2a-4.2.9 S100_CD_AttributeValueType (13 literals)
enum class CdAttributeValueType : std::uint8_t {
  Boolean = 1,
  Enumeration = 2,
  Integer = 3,
  Real = 4,
  Text = 5,
  Date = 6,
  Time = 7,
  DateTime = 8,
  Uri = 9,
  Url = 10,
  Urn = 11,
  S100CodeList = 12,
  S100TruncatedDate = 13
};

// §2a-4.2.15 S100_Concept (stateless concept in Concept Register)
struct CdConcept {
  int item_identifier{0}; // Required > 0, unique in Concept Register
  std::string name;       // Required
  std::string definition; // Required
  std::string camel_case; // Required, valid camelCase, unique
  std::string item_status{"valid"};
  std::string remarks;
};

// §2a-4.2.10 S100_CD_AttributeConstraints
struct CdAttributeConstraints {
  bool has_string_length{false};
  int string_length{0};             // > 0, valid only for Text
  std::string text_pattern;         // non-empty valid only for Text
  bool has_range{false};
  bool has_range_lower{false};
  double range_lower{0.0};
  bool has_range_upper{false};
  double range_upper{0.0};
  std::string range_closure{"closedInterval"}; // valid only for Integer / Real
  bool has_precision{false};
  int precision{0};                 // >= 0, valid only for Real
};

// §2a-4.2.7 S100_CD_SimpleAttribute
struct CdSimpleAttribute {
  int item_identifier{0};
  std::string name;
  std::string definition;
  std::string camel_case;           // Mandatory (NOTE §2a-4.2.6)
  int concept_reference{0};         // Must resolve to CdConcept
  CdAttributeValueType value_type{CdAttributeValueType::Text};
  CdQuantitySpecification quantity_spec{CdQuantitySpecification::None};
  CdAttributeConstraints constraints;
  std::string dictionary_reference; // S100_RE_Reference namespace URI (for S100_CodeList XOR)
};

// §2a-4.2.12 S100_CD_AttributeUsage
struct CdAttributeUsage {
  std::string sub_attribute_camel_case; // Must resolve to SimpleAttribute or ComplexAttribute
  int lower{0};                         // >= 0
  bool unbounded{false};
  int upper{1};                         // >= lower when !unbounded
  bool sequential{false};               // Applicable only when unbounded || upper > 1
};

// §2a-4.2.11 S100_CD_ComplexAttribute
struct CdComplexAttribute {
  int item_identifier{0};
  std::string name;
  std::string definition;
  std::string camel_case;           // Mandatory (NOTE §2a-4.2.6)
  int concept_reference{0};         // Must resolve to CdConcept
  std::vector<CdAttributeUsage> sub_attributes; // 1..*, unique, acyclic
};

// §2a-4.2.13 S100_CD_EnumeratedValue
struct CdEnumeratedValue {
  int item_identifier{0};
  std::string name;
  std::string definition;
  int numeric_code{0};              // Required PositiveInteger (> 0), unique per attribute
  std::string associated_attribute; // camelCase of SimpleAttribute (Enumeration or S100_CodeList)
  int concept_reference{0};         // Must resolve to CdConcept
};

// §2a-4.2.4 S100_CD_Feature
struct CdFeature {
  int item_identifier{0};
  std::string name;
  std::string definition;
  std::string camel_case;           // Mandatory (NOTE §2a-4.2.4)
  CdFeatureUseType feature_use_type{CdFeatureUseType::Geographic};
  std::vector<std::string> distinctions; // Other CdFeature camelCase (no self-ref)
  int concept_reference{0};         // Must resolve to CdConcept
};

// §2a-4.2.14 S100_CD_Information
struct CdInformation {
  int item_identifier{0};
  std::string name;
  std::string definition;
  std::string camel_case;           // Mandatory (NOTE §2a-4.2.14)
  std::vector<std::string> distinctions; // Other CdInformation camelCase (no self-ref)
  int concept_reference{0};         // Must resolve to CdConcept
};

struct ConceptDataDictionarySpec {
  std::string register_name;
  std::string version;
  std::vector<CdConcept> concepts;
  std::vector<CdFeature> features;
  std::vector<CdInformation> informations;
  std::vector<CdSimpleAttribute> simple_attributes;
  std::vector<CdComplexAttribute> complex_attributes;
  std::vector<CdEnumeratedValue> enumerated_values;
};

struct CdDiagnostic {
  std::string code; // MissingRegisterIdentity, DuplicateConceptId, InvalidConceptField,
                    // InvalidCamelCase, DuplicateCamelCase, UnresolvedConceptReference,
                    // DuplicateConceptRegistration, InvalidDistinctionReference,
                    // CodeListXorViolation, EmptyEnumerationDomain,
                    // ConstraintValueTypeMismatch, InvalidAttributeConstraint,
                    // InvalidComplexAttribute, CyclicComplexAttribute,
                    // InvalidMultiplicity, SequentialNotApplicable,
                    // InvalidEnumeratedValue, DuplicateEnumeratedNumericCode
  CdIssueSeverity severity{CdIssueSeverity::Invalid};
  std::string clause; // e.g. "2a-3.4", "2a-4.2.4", "2a-4.2.7", "2a-4.2.10", "2a-4.2.11", "2a-4.2.12", "2a-4.2.13"
  std::string subject;
  std::string detail;
};

struct ConceptDataDictionaryReport {
  CdVerdict verdict{CdVerdict::Valid};
  std::string register_name;
  std::string version;
  std::size_t concept_count{0};
  std::size_t feature_count{0};
  std::size_t information_count{0};
  std::size_t simple_attribute_count{0};
  std::size_t complex_attribute_count{0};
  std::size_t enumerated_value_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<CdDiagnostic> diagnostics;
};

ConceptDataDictionaryReport evaluate_concept_data_dictionary(const ConceptDataDictionarySpec& spec);

bool parse_concept_data_dictionary_ini(std::string_view text,
                                       ConceptDataDictionarySpec* out,
                                       std::string* error = nullptr);
bool load_concept_data_dictionary_file(const std::filesystem::path& path,
                                       ConceptDataDictionarySpec* out,
                                       std::string* error = nullptr);

std::string format_concept_data_dictionary_text(const ConceptDataDictionaryReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 Concept Register 与单类型唯一注册（`§2a-3.3`、`§2a-3.4`）
- `register_name` 非空（否则 `MissingRegisterIdentity`，`Invalid`）。
- 每个 `CdConcept` 须具正整数唯一 `item_identifier`、非空 `name`/`definition` 与合法唯一 `camel_case`（ASCII 字母数字且小写开头）→ 违反记 `DuplicateConceptId` / `InvalidConceptField` / `InvalidCamelCase` / `DuplicateCamelCase`（`Invalid`）。
- 所有 Data Dictionary 条目的 `concept_reference` 必须命中已注册 `CdConcept`（否则 `UnresolvedConceptReference`，`Invalid`）。
- **单类型唯一注册（`§2a-3.4`）**：同一 `concept_reference` 在每种 Data Dictionary 类型（Feature / Attribute / EnumeratedValue / Information / Codelist）下最多注册 1 次 → 重复记 `DuplicateConceptRegistration`（`Invalid`）。

### 3.2 `S100_CD_Feature`、`S100_CD_Information` 与 `S100_CD_SimpleAttribute`（`§2a-4.2.4`–`§2a-4.2.14`）
- Feature / Information / SimpleAttribute / ComplexAttribute 的 `camel_case` 必填、合法且在 Data Dictionary 内唯一。
- `distinctions`：必须解析到同类已注册条目且禁止自引用 → 否则记 `InvalidDistinctionReference`（`Invalid`）。
- **`S100_CodeList` 异或规则（`§2a-4.2.7`）**：当 `value_type == S100CodeList` 时，**恰好满足其一**：（1）`dictionary_reference` 非空；或（2）至少关联 1 个 `CdEnumeratedValue`。两者皆有或皆无 → 记 `CodeListXorViolation`（`Invalid`）。
- 当 `value_type == Enumeration` 且无关联 `CdEnumeratedValue` → 记 `EmptyEnumerationDomain`（冻结为 **`Warning`**）。
- **`S100_CD_AttributeConstraints` 与 `valueType` 一致性（`§2a-4.2.10`）**：
  - `has_string_length` / `!text_pattern.empty()` 仅限 `Text`（且 `string_length > 0`）；
  - `has_range` 仅限 `Integer` 或 `Real`（有界时 `range_lower <= range_upper`，单值区间须为 `closedInterval`）；
  - `has_precision` 仅限 `Real`（且 `precision >= 0`）→ 错配记 `ConstraintValueTypeMismatch`（`Invalid`），值非法记 `InvalidAttributeConstraint`（`Invalid`）。

### 3.3 `S100_CD_ComplexAttribute`、`AttributeUsage` 与 `EnumeratedValue`（`§2a-4.2.11`–`§2a-4.2.13`）
- `ComplexAttribute`：`sub_attributes` 非空（`1..*`）、无重复子属性绑定、全部解析到已注册 Simple/ComplexAttribute、组合图严格无环 → 违反记 `InvalidComplexAttribute` / `CyclicComplexAttribute`（`Invalid`）。
- `AttributeUsage`：`lower >= 0` 且（非无上限时）`upper >= lower`（否则 `InvalidMultiplicity`，`Invalid`）；若 `sequential == true` 但 `!unbounded && upper <= 1` → 记 `SequentialNotApplicable`（冻结为 **`Warning`**）。
- `EnumeratedValue`：`numeric_code > 0`、在所属 `associated_attribute` 内唯一，且 `associated_attribute` 必须指向 `value_type` 为 `Enumeration` 或 `S100CodeList` 的 `CdSimpleAttribute` → 违反记 `InvalidEnumeratedValue` / `DuplicateEnumeratedNumericCode`（`Invalid`）。
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- 仅接受 `[register]`、`[concept.<id>]`、`[feature.<camelCase>]`、`[information.<camelCase>]`、`[simple_attribute.<camelCase>]`、`[complex_attribute.<camelCase>]`、`[enumerated_value.<id>]`；
- 缺失文件、非法枚举/数字格式或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--concept-dd <file>`：加载并评估 Part 2a INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-concept-dd`：输出 `format_concept_data_dictionary_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--concept-dd` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Concept & Data Dictionary (Part 2a)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+K`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Concept & Data Dictionary Summary**：Register/Version、Overall Verdict、Concepts / Features / Informations / SimpleAttributes / ComplexAttributes / EnumeratedValues 计数；
  2. **Dictionary Entries & Diagnostics Table**：精简列宽展示条目类型/值域与诊断明细（含条款号），无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Concept & Data Dictionary (Part 2a)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_concept_data_dictionary`
覆盖：完整合法 Concept + Data Dictionary Register（Feature / Information / SimpleAttribute（含 `enumeration` 与两种 `S100_CodeList`）/ ComplexAttribute / EnumeratedValue 全绿 `Valid`）；`camelCase` 校验与唯一性、悬空 `conceptReference`、单类型重复注册（`§2a-3.4`）、自引用/悬空 `distinction`、`S100_CodeList` 异或违反（双填/双空）、约束与 `valueType` 错配（如 `stringLength` 用在 `integer`、`precision` 用在 `text`）、`ComplexAttribute` 循环组合与重复子属性、`EnumeratedValue` 非正/重复 `numericCode` 或挂在 `text` 属性上、`EmptyEnumerationDomain` 与 `SequentialNotApplicable` 两类 `Warning`、INI 合法/非法路径与 `format_concept_data_dictionary_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_concept_data_dictionary`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_concept_data_dictionary$"`。
- CLI `--dump-concept-dd` 退码 `0`，非法/缺失 `--concept-dd` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_CONCEPT_DD_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `cd_default_off.png`（默认折叠基线）；
  2. `cd_day_panel.png`（Day 调色板展开面板）；
  3. `cd_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `cd_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
