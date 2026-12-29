# `IHO-S100-CONCEPTUAL-SCHEMA` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-CONCEPTUAL-SCHEMA`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 1 — *Conceptual Schema Language***（`§1-4` S-100 UML Profile：`§1-4.3` Classes、`§1-4.4` Attributes、`§1-4.5` Basic data types（Table 1-2 原始类型、ISO 8601 `Date`/`Time`/`DateTime`、`S100_TruncatedDate`、`UnlimitedInteger`、`S100_Multiplicity`、`S100_NumericRange` 8 类区间闭包、`S100_UnitOfMeasure`/`Measure`、`S100_IndeterminateDate`、`S100_TM_Instant`/`Period`）、`§1-4.6` Predefined derived types（Table 1-4 `URI`/`URL`/`URN` 与 RFC 8089 `file:` 支持文件映射）、`§1-4.7`–`§1-4.10` Enumerations / Codelists / Associations / Stereotypes）
- **基线提交**：`origin/main` = `30110787a0a571e6bb7a628dc4f07c655045588b`（`IHO-S100-IMAGERY-GRIDDED-DATA` 正式 Closed，CI #220 `52501341353` 双绿：Ubuntu 143/143、Windows 90/90 + 48 viewer = 138/138）
- **输入 BRIEF**：`/workspace/research/iho-s100-conceptual-schema/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `gfm.*`（Part 3）、`spatial_schema.*`（Part 7）、`imagery_gridded_data.*`（Part 8）、`core_metadata.*`/`imagery_gridded_metadata.*`/`data_quality.*`（Part 4a/4b/4c）均已闭环；
- 本刀作为完全独立的正交模块落地 **S-100 Part 1 概念模式语言、基础/派生数据类型校验与 UML Profile 建模约束核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/conceptual_schema.hpp`
  - `src/core/conceptual_schema.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_conceptual_schema.cpp` → CTest **`s100_conceptual_schema`**（原生）
  - `tests/test_viewer_conceptual_schema.cpp` → CTest **`viewer_conceptual_schema`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_conceptual_schema$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `imagery_gridded_data.*`、`gfm.*`、`spatial_schema.*`、`core_metadata.*`、`imagery_gridded_metadata.*`、`coverage.*`、`hdf5_product.*`、`feature_catalogue.*`、`data_quality.*`、`crs.*`、`gml_data_format.*`、`data_protection_permits.*`、`exchange_set.*`、`iso8211.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 143 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/conceptual_schema.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class CslIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class CslVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class CslPrimitiveType : std::uint8_t {
  Integer = 1,
  PositiveInteger = 2,
  NonNegativeInteger = 3,
  Real = 4,
  Boolean = 5,
  CharacterString = 6,
  Date = 7,
  Time = 8,
  DateTime = 9,
  TruncatedDate = 10
};

enum class CslDerivedType : std::uint8_t {
  Uri = 1,
  Url = 2,
  Urn = 3,
  SupportFileUri = 4
};

// Table 1-3 S100_IntervalType (8 closures)
enum class CslIntervalType : std::uint8_t {
  OpenInterval = 1,      // (l, u)
  GeLtInterval = 2,      // [l, u)
  GtLeInterval = 3,      // (l, u]
  ClosedInterval = 4,    // [l, u]
  GtSemiInterval = 5,    // (l, +inf)
  GeSemiInterval = 6,    // [l, +inf)
  LtSemiInterval = 7,    // (-inf, u)
  LeSemiInterval = 8     // (-inf, u]
};

enum class CslIndeterminatePosition : std::uint8_t {
  Unspecified = 0,
  Before = 1,
  After = 2
};

enum class CslStereotype : std::uint8_t {
  None = 0,
  Interface = 1,
  Type = 2,
  Enumeration = 3,
  MetaClass = 4,
  DataType = 5,
  Codelist = 6
};

enum class CslVisibility : std::uint8_t {
  Public = 1,     // '+'
  Protected = 2,  // '#'
  Private = 3,    // '-'
  Derived = 4     // '/'
};

enum class CslCodelistType : std::uint8_t {
  Unspecified = 0,
  OpenEnumeration = 1,
  ClosedDictionary = 2,
  OpenDictionary = 3
};

enum class CslAssociationKind : std::uint8_t {
  Association = 1,
  Aggregation = 2,
  Composition = 3
};

struct CslMultiplicity {
  int lower{0};
  bool infinite_upper{false};
  int upper{1};
};

struct CslNumericRange {
  std::string id;
  CslIntervalType closure{CslIntervalType::ClosedInterval};
  bool has_lower{false};
  double lower{0.0};
  bool has_upper{false};
  double upper{0.0};
};

struct CslUnitOfMeasure {
  std::string name;       // Required
  std::string definition; // Optional
  std::string symbol;     // Optional
};

struct CslMeasure {
  std::string id;
  std::string kind;       // "Measure" | "Length" | "Angle"
  double value{0.0};
  CslUnitOfMeasure uom;
};

struct CslIndeterminateDate {
  std::string id;
  CslIndeterminatePosition position{CslIndeterminatePosition::Unspecified};
  std::string value;      // Must be valid S100_TruncatedDate
};

struct CslTmInstant {
  std::string id;
  std::string date;       // Optional S100_TruncatedDate
  std::string time;       // Optional Time
  std::string date_time;  // Optional DateTime
};

struct CslTmPeriod {
  std::string id;
  CslIntervalType closure{CslIntervalType::ClosedInterval};
  bool has_begin{false};
  CslTmInstant begin;
  bool has_end{false};
  CslTmInstant end;
};

struct CslValueSample {
  std::string id;
  bool is_derived{false};
  CslPrimitiveType primitive_type{CslPrimitiveType::CharacterString};
  CslDerivedType derived_type{CslDerivedType::Uri};
  std::string literal;
};

struct CslAttributeDef {
  std::string name;
  std::string type_name;  // Required (no default type in S-100 UML Profile)
  CslVisibility visibility{CslVisibility::Public};
  bool is_derived{false};
  bool is_read_only{false};
  bool is_ordered{false};
  std::string initial_value;
  CslMultiplicity multiplicity;
};

struct CslClassDef {
  std::string name;
  CslStereotype stereotype{CslStereotype::Type};
  std::vector<std::string> super_classes;
  bool has_operations{false};
  std::vector<CslAttributeDef> attributes;
  // For <<Enumeration>> / <<Codelist>>:
  std::vector<std::string> literals;
  CslCodelistType codelist_type{CslCodelistType::Unspecified};
  std::string codelist_uri;
};

struct CslAssociationEnd {
  std::string class_name;
  std::string role_name;
  CslMultiplicity multiplicity;
  bool is_container{false};
};

struct CslAssociationDef {
  std::string name;
  CslAssociationKind kind{CslAssociationKind::Association};
  bool has_direction{false};
  std::vector<CslAssociationEnd> ends; // Typically 2; >2 triggers NaryAssociationWarning
};

struct ConceptualSchemaSpec {
  std::string package_name;
  std::string version;
  std::vector<CslValueSample> value_samples;
  std::vector<CslNumericRange> ranges;
  std::vector<CslMeasure> measures;
  std::vector<CslIndeterminateDate> indeterminate_dates;
  std::vector<CslTmInstant> instants;
  std::vector<CslTmPeriod> periods;
  std::vector<CslClassDef> classes;
  std::vector<CslAssociationDef> associations;
};

struct CslDiagnostic {
  std::string code; // MissingPackageIdentity, InvalidPrimitiveLiteral, InvalidDerivedLiteral,
                    // InvalidNumericRange, InvalidMeasure, InvalidIndeterminateDate,
                    // InvalidTmInstant, InvalidTmPeriod, ClassHasOperations,
                    // MultipleInheritanceWarning, NonPublicAttributeWarning,
                    // MissingAttributeType, DuplicateAttributeName, ReadOnlyMissingInitialValue,
                    // OrderedMultiplicityInvalid, InvalidMultiplicity,
                    // InvalidEnumerationLiterals, InvalidCodelistProfile,
                    // InvalidAssociationProfile, NaryAssociationWarning
  CslIssueSeverity severity{CslIssueSeverity::Invalid};
  std::string clause; // e.g. "1-4.3", "1-4.4", "1-4.5.2", "1-4.5.3.4", "1-4.6", "1-4.8", "1-4.9"
  std::string subject;
  std::string detail;
};

struct ConceptualSchemaReport {
  CslVerdict verdict{CslVerdict::Valid};
  std::string package_name;
  std::string version;
  std::size_t sample_count{0};
  std::size_t range_count{0};
  std::size_t measure_count{0};
  std::size_t temporal_count{0};
  std::size_t class_count{0};
  std::size_t association_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<CslDiagnostic> diagnostics;
};

bool validate_csl_primitive(CslPrimitiveType type,
                            std::string_view value,
                            std::string* reason = nullptr);
bool validate_csl_derived(CslDerivedType type,
                          std::string_view value,
                          std::string* reason = nullptr);
bool resolve_support_file_uri(std::string_view file_uri,
                              std::string* out_relative_path);
bool interval_contains(const CslNumericRange& range, double x);

ConceptualSchemaReport evaluate_conceptual_schema(const ConceptualSchemaSpec& spec);

bool parse_conceptual_schema_ini(std::string_view text,
                                 ConceptualSchemaSpec* out,
                                 std::string* error = nullptr);
bool load_conceptual_schema_file(const std::filesystem::path& path,
                                 ConceptualSchemaSpec* out,
                                 std::string* error = nullptr);

std::string format_conceptual_schema_text(const ConceptualSchemaReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 原始类型与派生类型（`§1-4.5.2` Table 1-2、`§1-4.6` Table 1-4）
- `Integer` / `PositiveInteger`（`> 0`） / `NonNegativeInteger`（`>= 0`） / `Real`（含科学计数法，有限） / `Boolean`（严格 `true`/`false`） / `CharacterString`。
- `Date`：ISO 8601 `YYYYMMDD` 或 `YYYY-MM-DD`，严格校验公历月天数与闰年（`20240229` 合法，`20250229`/`20241301` 拒绝）。
- `Time`：`HHMMSS[Z|±HHMM]` 或 `HH:MM:SS[Z|±HH:MM]`（`00..23`、`00..59`、`00..59` 及合法时区偏移）。
- `DateTime`：`Date + 'T' + Time`（基本格式与扩展格式不得混用）。
- `S100_TruncatedDate`：8 字符 `YYYYMMDD`（缺省位以 `-` 替代，至少保留 1 个非缺省分量，拒绝全 `--------`；已有分量须满足公历天数，`----0229` 允许，`----0230` 拒绝）；亦兼容标准 XML 截断形式（`--MM-DD`、`YYYY-MM`、`YYYY`）。
- `URI`（RFC 3986）/ `URL`（`http`/`https`/`ftp`/`file`）/ `URN`（RFC 2141 `urn:<NID>:<NSS>`）/ `SupportFileUri`（RFC 8089 `file:/<name>`，`resolve_support_file_uri` 映射为 `SUPPORT_FILES/<name>` 并拒绝 `..` 路径穿越）。

### 3.2 复杂基础类型（`§1-4.5.3`）
- `CslMultiplicity`：`lower >= 0` 且（非 `infinite_upper` 时）`upper >= lower` → 违反记 `InvalidMultiplicity`（`Invalid`）。
- `S100_NumericRange`（Table 1-3）：
  - 除 `LtSemiInterval`/`LeSemiInterval` 外 `has_lower` 必填；除 `GtSemiInterval`/`GeSemiInterval` 外 `has_upper` 必填；
  - 有界区间须有限且 `lower <= upper`；当 `lower == upper` 时 `closure` 必须为 `ClosedInterval` → 违反记 `InvalidNumericRange`（`Invalid`）；
  - `interval_contains` 精确实现 8 类区间闭包端点判定。
- `S100_Measure`/`Length`/`Angle`：`value` 有限且 `uom.name` 非空 → 违反记 `InvalidMeasure`（`Invalid`）。
- `S100_IndeterminateDate`：`position` 须为 `Before`/`After` 且 `value` 通过 `TruncatedDate` 校验 → 违反记 `InvalidIndeterminateDate`（`Invalid`）。
- `S100_TM_Instant`：`date`/`time`/`date_time` 至少填一项且各已填项合法 → 违反记 `InvalidTmInstant`（`Invalid`）。
- `S100_TM_Period`：`begin`/`end` 存在性与 `closure` 一致且已填时刻合法；单点时段（`begin == end`）须为 `ClosedInterval` → 违反记 `InvalidTmPeriod`（`Invalid`）。

### 3.3 S-100 UML Profile 建模约束（`§1-4.3`、`§1-4.4`、`§1-4.7`–`§1-4.10`）
- `package_name` 非空（否则 `MissingPackageIdentity`，`Invalid`）。
- Class：`has_operations == true` → `ClassHasOperations`（`Warning`）；`super_classes.size() > 1` → `MultipleInheritanceWarning`（`Warning`）。
- Attribute：
  - `type_name` 为空 → `MissingAttributeType`（`Invalid`）；
  - 可见性为 `Protected`/`Private` → `NonPublicAttributeWarning`（`Warning`）；
  - 非派生属性在类及其超类上下文中重名 → `DuplicateAttributeName`（`Invalid`）；
  - `is_read_only && initial_value.empty()` → `ReadOnlyMissingInitialValue`（`Invalid`）；
  - `is_ordered && !multiplicity.infinite_upper && multiplicity.upper <= 1` → `OrderedMultiplicityInvalid`（`Invalid`）。
- `<<Enumeration>>`：至少 1 个非空且类内唯一的字面量 → 否则 `InvalidEnumerationLiterals`（`Invalid`）。
- `<<Codelist>>`：`codelist_type` 必须为三类之一；`OpenEnumeration` 须列出非空唯一字面量；`ClosedDictionary`/`OpenDictionary` 不列字面量且须提供合法 `codelist_uri` → 否则 `InvalidCodelistProfile`（`Invalid`）。
- Association：至少 2 端，两端多重性合法，至少一端有角色名或关联具名且 `has_direction == true`；`Composition` 容器端上界不得超过 `1`（非无限且 `upper <= 1`）→ 否则 `InvalidAssociationProfile`（`Invalid`）；`ends.size() > 2` → `NaryAssociationWarning`（`Warning`）。
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- 仅接受 `[schema]`、`[sample.<id>]`、`[range.<id>]`、`[measure.<id>]`、`[indeterminate_date.<id>]`、`[instant.<id>]`、`[period.<id>]`、`[class.<name>]`、`[attribute.<class>.<name>]`、`[association.<name>]`；
- 缺失文件、非法枚举/数字格式或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--conceptual-schema <file>`：加载并评估 Part 1 INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-conceptual-schema`：输出 `format_conceptual_schema_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--conceptual-schema` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Conceptual Schema (Part 1)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+C`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Package, Types & Verdict Summary**：Package/Version、Overall Verdict、Samples/Ranges/Measures/Temporals/Classes/Associations 计数；
  2. **Types, UML Profile & Diagnostics Table**：精简列宽展示值域校验、区间/时段与 UML 诊断项（含条款号），无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Conceptual Schema (Part 1)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_conceptual_schema`
覆盖：Table 1-2 全量原始类型正反例（含闰年 `20240229`/`20250229`、`Time` 时区、`S100_TruncatedDate` `----1217`/`1950----`/`----0229` vs `--------`/`----0230`）、Table 1-3 全部 8 种 `S100_IntervalType` 边界与 `interval_contains` 端点求值及单值区间校验、`S100_IndeterminateDate`/`S100_TM_Instant`/`S100_TM_Period`/`S100_Measure`、Table 1-4 `URI`/`URL`/`URN` 与 `file:/CABLES01.TXT` 映射、UML Profile 规则（缺类型/`readOnly` 无初值/`ordered` 用于 `0..1`/重名属性/`composition` 上界 `>1`/`<<Codelist>>` 字典缺 URI 均 `Invalid`，多继承/非 public 可见性/操作/N 元关联给 `Warning`）、INI 合法/非法路径与 `format_conceptual_schema_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_conceptual_schema`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_conceptual_schema$"`。
- CLI `--dump-conceptual-schema` 退码 `0`，非法/缺失 `--conceptual-schema` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_CONCEPTUAL_SCHEMA_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `csl_default_off.png`（默认折叠基线）；
  2. `csl_day_panel.png`（Day 调色板展开面板）；
  3. `csl_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `csl_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
