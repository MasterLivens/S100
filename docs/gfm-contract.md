# `IHO-S100-GFM` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-GFM`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 3 — *General Feature Model and Rules for Application Schema***（`§3-1`–`§3-10.1`，基于 ISO 19109：应用模式标识、`S100_GF_NamedType`、单继承无环与同元类约束、`S100_GF_InformationType` 专题属性基数、简单/复合属性与 `S100_GF_SpatialAttributeType`/`S100_GF_MaskReference`、要素关联与信息关联、`§3-6.7` 三类 Codelist 及规范 `"other: [something]"` 编码（Table 3-17/3-18）、`§3-10`/`§3-10.1` MRN URN ABNF 与 Ed. 5.2.0 `interoperabilityIdentifier` 共标识校验）
- **基线提交**：`origin/main` = `7bddf7b428de694f29b6e3cefa35ecae7f8f1328`（`IHO-S100-SPATIAL-SCHEMA` 正式 Closed，CI #218 `52486757966` 双绿：Ubuntu 139/139、Windows 88/88 + 46 viewer = 134/134）
- **输入 BRIEF**：`/workspace/research/iho-s100-gfm/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `feature_catalogue.*` 仅负责 Part 5 XML 目录解析，`spatial_schema.*` 覆盖 Part 7 空间模式；
- 本刀作为完全独立的正交模块落地 **S-100 Part 3 通用要素模型（GFM）与应用模式规则静态元模型校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/gfm.hpp`
  - `src/core/gfm.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_gfm.cpp` → CTest **`s100_gfm`**（原生）
  - `tests/test_viewer_gfm.cpp` → CTest **`viewer_gfm`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_gfm$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `feature_catalogue.*`、`spatial_schema.*`、`core_metadata.*`、`imagery_gridded_metadata.*`、`gml_data_format.*`、`data_protection_permits.*`、`crs.*`、`data_quality.*`、`coverage.*`、`hdf5_product.*`、`iso8211.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 139 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/gfm.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class GfmIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class GfmVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class GfmAttributeKind : std::uint8_t {
  Simple = 1,
  Complex = 2,
  Spatial = 3
};

enum class GfmMaskIndicator : std::uint8_t {
  Unspecified = 0,
  Truncated = 1,
  Suppressed = 2,
  InvalidValue = 3
};

enum class GfmAssociationKind : std::uint8_t {
  FeatureAssociation = 1,
  InformationAssociation = 2
};

enum class GfmCodelistType : std::uint8_t {
  OpenEnumeration = 1,
  ClosedDictionary = 2,
  OpenDictionary = 3
};

struct GfmMultiplicity {
  int lower{0};
  bool unbounded{false};
  int upper{1};
};

struct GfmMaskReference {
  std::string spatial_ref;
  GfmMaskIndicator mask_indicator{GfmMaskIndicator::Unspecified};
  std::string raw_indicator;
};

struct GfmSpatialAttribute {
  std::string geometry_ref;                   // Required (GM_Object)
  std::vector<std::string> component_refs;    // Valid constituent spatialRef targets
  bool has_scale_minimum{false};
  std::int64_t scale_minimum{0};              // > 0
  bool has_scale_maximum{false};
  std::int64_t scale_maximum{0};              // > 0; scale_minimum >= scale_maximum when both present
  std::vector<GfmMaskReference> mask_references;
};

struct GfmAttributeDef {
  std::string name;
  std::string definition;
  GfmAttributeKind kind{GfmAttributeKind::Simple};
  std::string value_type;                     // e.g. text, integer, real, boolean, URN, codelist:<name>
  std::string codelist_name;
  GfmMultiplicity multiplicity;
  std::vector<std::string> sub_attributes;    // For Complex: >= 1, acyclic
  GfmSpatialAttribute spatial;                // For Spatial
};

struct GfmCodelistDef {
  std::string name;
  GfmCodelistType type{GfmCodelistType::OpenEnumeration};
  std::string uri;                            // Required (http:// | https:// | urn:) for closed/open dictionary
  std::vector<std::string> values;
};

struct GfmNamedTypeDef {
  std::string name;
  std::string definition;
  bool is_abstract{false};
  std::string super_type;                     // 0..1, same metaclass, acyclic
  std::vector<std::string> attributes;
  bool co_identified{false};                  // §3-10.1 requires interoperabilityIdentifier (URN)
};

struct GfmAssociationDef {
  std::string name;
  std::string definition;
  GfmAssociationKind kind{GfmAssociationKind::FeatureAssociation};
  std::string source_type;
  std::string source_role;
  GfmMultiplicity source_multiplicity;
  std::string target_type;
  std::string target_role;
  GfmMultiplicity target_multiplicity;
  std::vector<std::string> attributes;
};

struct GfmConstraintDef {
  std::string name;
  std::string target_type;                    // Must resolve to FeatureType or InformationType
  std::string description;                    // Required non-empty
};

struct GfmInstanceSample {
  std::string id;
  std::string type_name;                      // Must exist and !is_abstract
  bool co_identified{false};
  std::string interoperability_identifier;    // Valid MRN URN when co_identified or non-empty
  std::vector<std::pair<std::string, std::string>> codelist_values; // (codelist_name, value)
};

struct GfmSchemaSpec {
  std::string schema_name;                    // Required (§3-6.2.3)
  std::string version;                        // Required (§3-6.2.3)
  std::string namespace_prefix;
  bool co_identified{false};
  std::vector<GfmAttributeDef> attributes;
  std::vector<GfmCodelistDef> codelists;
  std::vector<GfmNamedTypeDef> feature_types;
  std::vector<GfmNamedTypeDef> info_types;
  std::vector<GfmAssociationDef> associations;
  std::vector<GfmConstraintDef> constraints;
  std::vector<GfmInstanceSample> instances;
};

struct GfmDiagnostic {
  std::string code; // MissingSchemaIdentity, DuplicateNamedType, MissingDefinition,
                    // InvalidInheritance, InvalidInformationType, InvalidAttributeReference,
                    // InvalidComplexAttribute, InvalidMultiplicity, InvalidSpatialAttribute,
                    // InvalidMaskReference, SpatialAttributePartialImplWarning,
                    // InvalidAssociation, InvalidCodelistDefinition, InvalidCodelistValue,
                    // InvalidConstraint, AbstractTypeInstantiated, InvalidMrnUrn,
                    // MissingInteroperabilityIdentifier
  GfmIssueSeverity severity{GfmIssueSeverity::Invalid};
  std::string clause;  // e.g. "3-5.2.4", "3-5.3.5", "3-6.7", "3-10", "3-10.1"
  std::string subject;
  std::string detail;
};

struct GfmReport {
  GfmVerdict verdict{GfmVerdict::Valid};
  std::string schema_name;
  std::string version;
  std::size_t feature_type_count{0};
  std::size_t info_type_count{0};
  std::size_t attribute_count{0};
  std::size_t codelist_count{0};
  std::size_t association_count{0};
  std::size_t constraint_count{0};
  std::size_t instance_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<GfmDiagnostic> diagnostics;
};

bool is_valid_gfm_other_encoding(std::string_view value);
bool is_valid_mrn_urn(std::string_view value);

GfmReport evaluate_gfm_schema(const GfmSchemaSpec& spec);

bool parse_gfm_ini(std::string_view text,
                   GfmSchemaSpec* out,
                   std::string* error = nullptr);
bool load_gfm_file(const std::filesystem::path& path,
                   GfmSchemaSpec* out,
                   std::string* error = nullptr);

std::string format_gfm_text(const GfmReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 应用模式标识、命名类型与单继承（`§3-5.2.4`–`§3-5.2.15`、`§3-5.4.2`、`§3-6.2.3`）
- `schema_name` 与 `version` 必填非空 → 缺失记 `MissingSchemaIdentity`（`Invalid`）。
- 所有 `FeatureType`、`InformationType`、`Association`、`Attribute`、`Codelist` 名称在各自作用域内非空唯一，且 `FeatureType` 与 `InformationType` 在同一命名空间内不得重名 → 重复/为空记 `DuplicateNamedType`（`Invalid`）；类型 `definition` 必填非空 → 缺失记 `MissingDefinition`（`Invalid`）。
- 单继承 `super_type`（`0..1`）：必须指向已注册的同元类父类型（`FeatureType → FeatureType`、`InformationType → InformationType`）且继承图严格无环 → 违反记 `InvalidInheritance`（`Invalid`）。
- `S100_GF_InformationType`（`§3-5.2.12` Table 3-8）：仅允许携带专题属性（简单/复合）且含继承后有效专题属性数 `>= 1`；若无专题属性或挂载空间属性 → 记 `InvalidInformationType`（`Invalid`）。

### 3.2 属性、复合属性与空间属性掩膜（`§3-5.3.2`–`§3-5.3.5`）
- 所有属性引用必须解析到已注册 `GfmAttributeDef`（否则 `InvalidAttributeReference`）；基数 `lower >= 0` 且（非无上限时）`lower <= upper`（否则 `InvalidMultiplicity`）。
- `Complex` 属性：`sub_attributes` 非空（`>= 1`）且嵌套组合严格无环 → 违反记 `InvalidComplexAttribute`（`Invalid`）。
- `Spatial` 属性（`§3-5.3.5`）：
  - `geometry_ref` 非空；可选 `scale_minimum`/`scale_maximum` 须 `> 0`，同时提供时须满足 `scale_minimum >= scale_maximum` → 违反记 `InvalidSpatialAttribute`（`Invalid`）。
  - `mask_references`：`spatial_ref` 必须命中同一空间属性的 `component_refs`（或 `geometry_ref`），`mask_indicator` 仅允许 `Truncated`（1）或 `Suppressed`（2）→ 违反记 `InvalidMaskReference`（`Invalid`）。
  - **Ed. 5.2.0 `§3-5.3.5` Note 告警**：使用显式 `Spatial` 属性时，输出 `SpatialAttributePartialImplWarning`（冻结为 **`Warning`**）。

### 3.3 要素关联、信息关联与约束（`§3-5.2.13`–`§3-5.2.15`）
- `FeatureAssociation`：源端与目标端均须为已注册 `FeatureType`，两端角色名非空；
- `InformationAssociation`：源端可为 `FeatureType` 或 `InformationType`，**目标端必须为已注册 `InformationType`**，两端角色名非空；违反记 `InvalidAssociation`（`Invalid`）；角色基数非法记 `InvalidMultiplicity`（`Invalid`）。
- `S100_GF_Constraint`：`target_type` 须解析到已注册 `FeatureType`/`InformationType` 且 `description` 非空 → 违反记 `InvalidConstraint`（`Invalid`）。

### 3.4 Codelist 规则与 `"other: [something]"` 规范编码（`§3-6.7` Tables 3-17 & 3-18）
- `ClosedDictionary` 与 `OpenDictionary` 必须具备合法非空 `uri`（前缀 `http://`、`https://` 或 `urn:`，不区分大小写）→ 违反记 `InvalidCodelistDefinition`（`Invalid`）。
- 实例取值校验：
  - 命中 `codelist.values` 中已知码值 → 合法；
  - `ClosedDictionary` 禁止 `"other: ..."` 扩展值，非已知码值一律记 `InvalidCodelistValue`（`Invalid`）；
  - `OpenEnumeration` / `OpenDictionary` 的扩展值必须通过 `is_valid_gfm_other_encoding`：精确前缀 `"other: "`，后接严格匹配 `[A-Za-z0-9]+( [A-Za-z0-9]+)*` 的 ASCII 字母数字串（单空格分隔，拒绝非 ASCII 如 `ß`、连续双空格、连字符、逗号等）→ 违反记 `InvalidCodelistValue`（`Invalid`）。

### 3.5 实例、MRN URN 与 Ed. 5.2.0 `interoperabilityIdentifier`（`§3-10`、`§3-10.1`）
- `GfmInstanceSample.type_name` 须指向已注册且 `!is_abstract` 的类型 → 否则记 `AbstractTypeInstantiated`（`Invalid`）。
- `is_valid_mrn_urn`（大小写不敏感）：`<URN> ::= "urn:mrn:" <OID> ":" <OSNID> ":" <OSNS>`，其中 `<OID>` 为 `1*(ALPHA / DIGIT)`，`<OSNID>` 为 `1*(ALPHA / DIGIT / "-")`，`<OSNS>` 为非空 RFC 2141 合法 URN 字符（不含空白与非法字符）。
- 当模式、类型或实例启用 `co_identified == true` 时：对应类型（含继承）必须定义名为 `interoperabilityIdentifier` 且 `value_type == "URN"` 的属性，且其实例 `interoperability_identifier` 须非空并通过 `is_valid_mrn_urn` → 缺失/类型错误记 `MissingInteroperabilityIdentifier`（`Invalid`），格式非法记 `InvalidMrnUrn`（`Invalid`）。
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.6 轻量 UTF-8 INI 语法（零外部依赖）
- 仅接受 `[schema]`、`[attribute.<name>]`、`[codelist.<name>]`、`[feature_type.<name>]`、`[info_type.<name>]`、`[association.<name>]`、`[constraint.<name>]`、`[instance.<id>]`；
- 缺失文件、非法枚举/数字/基数格式或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--gfm-schema <file>`：加载并评估 Part 3 INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-gfm`：输出 `format_gfm_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--gfm-schema` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `General Feature Model (Part 3)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+F`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **GFM Schema & Verdict Summary**：Schema/Version、Overall Verdict、FeatureType / InfoType / Attribute / Codelist / Association / Constraint / Instance 计数；
  2. **Types, Rules & Diagnostics Table**：精简列宽展示元模型要素与诊断项（含条款号），无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `General Feature Model (Part 3)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_gfm`
覆盖：合法应用模式 + 单继承 + `InformationType` 专题属性 + `FeatureAssociation`/`InformationAssociation`、重复命名/缺失定义/抽象类实例化拒收、继承环与跨元类继承拒收、复合属性循环组合拒收、`S100_GF_SpatialAttributeType` 比例尺与 `maskReference`（合法 + 外部图元/非法指示符拒收 + `§3-5.3.5` Note `Warning`）、三类 Codelist 与 Table 3-18 全部正反例（`"other: loxodromic"`、`"other: German Shipping Regulations"`、`"other: 287"` 合法；非 ASCII `ß`/双空格/缺前缀/逗号连字符拒收）、MRN URN ABNF 正反例与 Ed. 5.2.0 `interoperabilityIdentifier` 共标识校验、INI 合法/非法路径与 `format_gfm_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_gfm`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_gfm$"`。
- CLI `--dump-gfm` 退码 `0`，非法/缺失 `--gfm-schema` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_GFM_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `gfm_default_off.png`（默认折叠基线）；
  2. `gfm_day_panel.png`（Day 调色板展开面板）；
  3. `gfm_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `gfm_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
