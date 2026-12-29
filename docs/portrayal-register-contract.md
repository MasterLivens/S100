# `IHO-S100-PORTRAYAL-REGISTER` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-PORTRAYAL-REGISTER`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 2b — *Portrayal Register***（ISO 19106:2004 Conformance Class 2 Profile：`§2b-1`–`§2b-4.2.41`；`S100_PR_ParameterType` 引用 Part 9 `§9-13.3.30`；覆盖全部 22 类图示注册项、注册表所有权/领域标识、`xmlID` 规则、视觉项与 Schema/图像类型配对、sRGB/CIE 色彩值与调色板/Token、字体、显示模式/查看组/显示平面/绘制优先级/上下文参数及告警组件校验）
- **基线提交**：`origin/main` = `3319711654853720270d4826927413bb48d7c47b`（`IHO-S100-CONCEPT-DATA-DICTIONARY` 正式 Closed，CI `52535507011` 双绿：Ubuntu 151/151、Windows 146/146）
- **输入 BRIEF**：`/workspace/research/iho-s100-portrayal-register/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `register_management.*` 覆盖 Part 2 通用注册表治理，`concept_data_dictionary.*` 覆盖 Part 2a 概念与数据字典注册表，`portrayal_catalogue.*` / `portrayal_engine.*` 覆盖 Part 9 图示目录加载与规则执行；
- 本刀作为完全独立的正交模块落地 **S-100 Part 2b 图示注册表（`S100_PR_*`）校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**。依据 `§2b-3.2`，Portrayal Register 仅登记构建 Portrayal Catalogue 所需的独立图示与告警组件，**不**定义图示规则、**不**将图示或告警绑定到要素、**不**改符号/线型渲染，也**不**涉及在线 GI Registry HTTP 同步。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/portrayal_register.hpp`
  - `src/core/portrayal_register.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_portrayal_register.cpp` → CTest **`s100_portrayal_register`**（原生）
  - `tests/test_viewer_portrayal_register.cpp` → CTest **`viewer_portrayal_register`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_portrayal_register$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/面填充绘制逻辑；
- **不得修改** `portrayal_catalogue.*`、`portrayal_engine.*`、`concept_data_dictionary.*`、`register_management.*`、`product.hpp`、`product_specifications.*`、`conceptual_schema.*`、`imagery_gridded_data.*`、`gfm.*`、`spatial_schema.*`、`core_metadata.*`、`imagery_gridded_metadata.*`、`coverage.*`、`hdf5_product.*`、`feature_catalogue.*`、`data_quality.*`、`crs.*`、`gml_data_format.*`、`data_protection_permits.*`、`exchange_set.*`、`iso8211.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 151 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/portrayal_register.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class PrIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class PrVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §2b-4.1 All 22 Portrayal Register item types
enum class PrItemType : std::uint8_t {
  Pixmap = 1,
  ColourValue = 2,
  ColourToken = 3,
  ColourPalette = 4,
  Symbol = 5,
  LineStyle = 6,
  AreaFill = 7,
  Font = 8,
  ViewingGroup = 9,
  ViewingGroupLayer = 10,
  DisplayMode = 11,
  DisplayPlane = 12,
  ContextParameter = 13,
  SymbolSchema = 14,
  LineStyleSchema = 15,
  AreaFillSchema = 16,
  PixmapSchema = 17,
  ColourProfileSchema = 18,
  DrawingPriority = 19,
  Alert = 20,
  AlertMessage = 21,
  AlertHighlight = 22
};

// §2b-4.2.36 S100_PR_FileType (3 literals)
enum class PrFileType : std::uint8_t {
  Docx = 1,
  Zip = 2,
  Xlsx = 3
};

// §2b-4.2.37 S100_PR_FontType (1 literal: ttf)
enum class PrFontType : std::uint8_t {
  Ttf = 1
};

// §2b-4.2.38 S100_PR_ImageType (3 literals)
enum class PrImageType : std::uint8_t {
  Jpg = 1,
  Png = 2,
  Tif = 3
};

// §2b-4.2.39 S100_PR_AlertPriorityType (4 literals)
enum class PrAlertPriorityType : std::uint8_t {
  Alarm = 1,
  Warning = 2,
  Caution = 3,
  Indication = 4
};

// §2b-4.2.40 S100_PR_ParameterType (= Part 9 §9-13.3.30, 5 literals)
enum class PrParameterType : std::uint8_t {
  Boolean = 1,
  Integer = 2,
  Double = 3,
  String = 4,
  Date = 5
};

// §2b-4.2.41 S100_PR_HighlightStyle (2 literals)
enum class PrHighlightStyle : std::uint8_t {
  AlarmHighlight = 1,
  CautionHighlight = 2
};

// §2b-4.2.35 S100_PR_NationalLanguageString
struct PrNationalLanguageString {
  std::string text;               // Required non-empty
  std::string language{"eng"};    // ISO 639-2/T 3-letter lowercase, default "eng"
};

// §2b-4.2.2 – §2b-4.2.6 Register identity
struct PrRegisterMeta {
  std::string name;
  std::string owner_short_name;   // Required (§2b-4.2.6)
  std::string owner_full_name;    // Required (§2b-4.2.6)
  std::string domain_name;        // Required (§2b-4.2.3)
  std::string domain_description; // Required (§2b-4.2.3)
  bool ecdis_intended{true};      // Controls §2b-4.2.17 ECDIS >=3 palette warning
};

// §2b-4.2.16 S100_PR_ItemSchema (5 concrete schema subtypes)
struct PrItemSchema {
  std::string xml_id;
  PrItemType schema_type{PrItemType::SymbolSchema};
  std::string xml_schema_ref;     // Required non-empty Blob ref
  std::string description;
};

// §2b-4.2.11 – §2b-4.2.15 S100_PR_VisualItem (Symbol / LineStyle / AreaFill / Pixmap)
struct PrVisualItem {
  std::string xml_id;
  PrItemType kind{PrItemType::Symbol};
  std::string item_schema_xml_id; // Required 1, must match schema subtype
  std::string item_detail_ref;
  std::string preview_image_ref;
  bool has_preview_type{false};
  PrImageType preview_type{PrImageType::Png};
  std::string engineering_image_ref;
  bool has_engineering_image_type{false};
  PrImageType engineering_image_type{PrImageType::Png};
  std::vector<std::string> colour_token_xml_ids;
  std::vector<std::string> symbol_xml_ids; // LineStyle / AreaFill dependency tracking
  std::string description;
};

// §2b-4.2.28 S100_PR_SRGBValue
struct PrSRGBValue {
  int red{0};   // [0, 255]
  int green{0}; // [0, 255]
  int blue{0};  // [0, 255]
};

// §2b-4.2.29 S100_PR_CIEValue
struct PrCIEValue {
  double x{0.0}; // [0.0, 1.0]
  double y{0.0}; // [0.0, 1.0]
  double L{0.0}; // >= 0.0 (cd/m^2)
};

// §2b-4.2.27 S100_PR_ColourValue (at least one of sRGB or cie required)
struct PrColourValue {
  std::string xml_id;
  bool has_srgb{false};
  PrSRGBValue srgb;
  bool has_cie{false};
  PrCIEValue cie;
  std::string description;
};

// §2b-4.2.18 S100_PR_ColourPalette
struct PrColourPalette {
  std::string xml_id;
  std::string description;
};

// §2b-4.2.19 S100_PR_PaletteItem
struct PrPaletteItem {
  std::string colour_value_xml_id;       // Required 1
  std::vector<std::string> palette_xml_ids; // Required 1..*
  double transparency{0.0};              // [0.0, 1.0], default 0.0
};

// §2b-4.2.17 S100_PR_ColourToken
struct PrColourToken {
  std::string xml_id;
  std::string token;                     // Required 1
  std::vector<PrPaletteItem> values;     // Required 1..*; <3 when ecdis_intended -> Warning
  std::string description;
};

// §2b-4.2.24 S100_PR_Font
struct PrFont {
  std::string xml_id;
  std::string font_file_ref;             // Required 1
  std::string font_type_raw{"ttf"};      // Must be "ttf" (§2b-4.2.37)
  std::string description;
};

// §2b-4.2.20 S100_PR_DisplayMode
struct PrDisplayMode {
  std::string xml_id;
  std::string description;
};

// §2b-4.2.21 S100_PR_ViewingGroupLayer
struct PrViewingGroupLayer {
  std::string xml_id;
  std::vector<std::string> display_mode_xml_ids;
  std::string description;
};

// §2b-4.2.22 S100_PR_ViewingGroup
struct PrViewingGroup {
  std::string xml_id;
  bool foundation_mode{false};
  std::vector<std::string> viewing_group_layer_xml_ids;
  std::string description;
};

// §2b-4.2.23 S100_PR_DisplayPlane
struct PrDisplayPlane {
  std::string xml_id;
  bool has_order{false};
  int order{0};
  std::string description;
};

// §2b-4.2.25 S100_PR_DrawingPriority
struct PrDrawingPriority {
  std::string xml_id;
  bool has_priority{false};
  int priority{0};
  std::string description;
};

// §2b-4.2.26 S100_PR_ContextParameter
struct PrContextParameter {
  std::string xml_id;
  PrParameterType parameter_type{PrParameterType::Boolean};
  bool has_default_value{false};
  std::string default_value;
  std::string description;
};

// §2b-4.2.33 S100_PR_AlertMessage
struct PrAlertMessage {
  std::string xml_id;
  std::vector<PrNationalLanguageString> texts; // 1..*, English ("eng") mandatory
  std::string icon_symbol_xml_id;              // 0..1 Symbol ref
};

// §2b-4.2.34 S100_PR_AlertHighlight
struct PrAlertHighlight {
  std::string xml_id;
  bool has_style{false};
  PrHighlightStyle style{PrHighlightStyle::CautionHighlight};
  bool optional_flag{false};
  std::vector<std::string> viewing_group_xml_ids; // Required 1..*
  std::string msg_xml_id;                         // 0..1 AlertMessage ref
};

// §2b-4.2.32 S100_PR_AlertPriority
struct PrAlertPriority {
  PrAlertPriorityType priority{PrAlertPriorityType::Caution};
  bool is_default{false};
  bool is_optional{false};
};

// §2b-4.2.31 S100_PR_AlertInfo
struct PrAlertInfo {
  std::vector<PrAlertPriority> priorities; // Required 1..*
  std::string msg_xml_id;                  // Required 1
  std::string highlight_xml_id;            // Optional 0..1
};

// §2b-4.2.30 S100_PR_Alert (at least one of route_monitor or route_plan required)
struct PrAlert {
  std::string xml_id;
  std::vector<PrAlertInfo> route_monitor;
  std::vector<PrAlertInfo> route_plan;
  std::string description;
};

struct PortrayalRegister {
  PrRegisterMeta meta;
  std::vector<PrItemSchema> schemas;
  std::vector<PrVisualItem> visual_items;
  std::vector<PrColourValue> colour_values;
  std::vector<PrColourPalette> colour_palettes;
  std::vector<PrColourToken> colour_tokens;
  std::vector<PrFont> fonts;
  std::vector<PrDisplayMode> display_modes;
  std::vector<PrViewingGroupLayer> viewing_group_layers;
  std::vector<PrViewingGroup> viewing_groups;
  std::vector<PrDisplayPlane> display_planes;
  std::vector<PrDrawingPriority> drawing_priorities;
  std::vector<PrContextParameter> context_parameters;
  std::vector<PrAlertMessage> alert_messages;
  std::vector<PrAlertHighlight> alert_highlights;
  std::vector<PrAlert> alerts;
};

struct PrValidationIssue {
  PrIssueSeverity severity{PrIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct PortrayalRegisterReport {
  PrVerdict verdict{PrVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  int total_items{0};
  int schema_count{0};
  int visual_item_count{0};
  int colour_value_count{0};
  int colour_palette_count{0};
  int colour_token_count{0};
  int font_count{0};
  int display_control_count{0}; // DisplayMode + ViewingGroupLayer + ViewingGroup + DisplayPlane + DrawingPriority + ContextParameter
  int alert_component_count{0}; // Alert + AlertMessage + AlertHighlight
  std::vector<PrValidationIssue> issues;
};

bool is_valid_portrayal_xml_id(std::string_view id);
PrHighlightStyle infer_highlight_style(PrAlertPriorityType priority);

const char* pr_verdict_name(PrVerdict v);
const char* pr_item_type_name(PrItemType t);
const char* pr_file_type_name(PrFileType t);
const char* pr_font_type_name(PrFontType t);
const char* pr_image_type_name(PrImageType t);
const char* pr_alert_priority_name(PrAlertPriorityType t);
const char* pr_parameter_type_name(PrParameterType t);
const char* pr_highlight_style_name(PrHighlightStyle s);

PortrayalRegisterReport validate_portrayal_register(const PortrayalRegister& reg);
bool parse_portrayal_register_ini(std::string_view text, PortrayalRegister& out, std::string& error);
bool load_portrayal_register_file(const std::string& path, PortrayalRegister& out, std::string& error);
std::string format_portrayal_register_summary(const PortrayalRegisterReport& report);
```

---

## 3. 确定性校验规则与严重级别冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **注册表身份（`§2b-4.2.2`–`§2b-4.2.6`）**：`meta.owner_short_name`、`meta.owner_full_name`、`meta.domain_name`、`meta.domain_description` 任一为空 → `Invalid`（`MissingRegisterMeta`）。
2. **`xmlID` 合法性与全局唯一（`§2b-4.2.10`）**：
   - `is_valid_portrayal_xml_id` 要求非空且满足 XML NCName 子集：`[A-Za-z_][A-Za-z0-9_.-]*`（不含空格与冒号）；非法 → `Invalid`（`InvalidXmlId`）。
   - 同一注册表内跨所有注册项出现重复 `xmlID` → `Invalid`（`DuplicateXmlId`）。
3. **ItemSchema（`§2b-4.2.16`）**：`schema_type` 必须是 5 个 Schema 类型之一（`SymbolSchema`/`LineStyleSchema`/`AreaFillSchema`/`PixmapSchema`/`ColourProfileSchema`），且 `xml_schema_ref` 非空；否则 → `Invalid`（`InvalidSchemaItem`）。
4. **VisualItem（`§2b-4.2.11`–`§2b-4.2.15`）**：
   - `kind` 必须是 `Symbol`/`LineStyle`/`AreaFill`/`Pixmap` 之一；
   - `item_schema_xml_id` 必填且须解析到**对应子类型**的 `PrItemSchema`（`Symbol`→`SymbolSchema`、`LineStyle`→`LineStyleSchema`、`AreaFill`→`AreaFillSchema`、`Pixmap`→`PixmapSchema`）→ 否则 `Invalid`（`VisualSchemaMismatch`）；
   - `preview_image_ref` 非空时 `has_preview_type` 必须为 `true`（反之有 `preview_type` 而无 `preview_image_ref` 亦报 `Invalid`）；`engineering_image_ref` 与 `has_engineering_image_type` 同理 → `Invalid`（`ImageTypePairingError`）；
   - `colour_token_xml_ids` 均须解析到已登记的 `PrColourToken` → 否则 `Invalid`（`UnresolvedColourToken`）；
   - `symbol_xml_ids` 仅允许用于 `LineStyle` 与 `AreaFill`，且均须解析到已登记的 `Symbol` → 否则 `Invalid`（`InvalidSymbolDependency`）。
5. **ColourValue（`§2b-4.2.27`–`§2b-4.2.29`）**：
   - `has_srgb` 与 `has_cie` 至少一个为 `true` → 否则 `Invalid`（`EmptyColourValue`）；
   - 若 `has_srgb`：`red`/`green`/`blue` 均须在 `[0, 255]` → 否则 `Invalid`（`SrgbOutOfRange`）；
   - 若 `has_cie`：`x`/`y` 须为有限实数且在 `[0.0, 1.0]`，`L` 须为有限实数且 `>= 0.0` → 否则 `Invalid`（`CieOutOfRange`）。
6. **ColourToken & PaletteItem（`§2b-4.2.17`–`§2b-4.2.19`）**：
   - `token` 非空且 `values` 非空 → 否则 `Invalid`（`InvalidColourToken`）；
   - 每个 `PrPaletteItem` 的 `colour_value_xml_id` 须解析到已登记 `PrColourValue`，`palette_xml_ids` 非空且均须解析到已登记 `PrColourPalette`，`transparency` 须为有限实数且在 `[0.0, 1.0]` → 否则 `Invalid`（`InvalidPaletteItem`）。
7. **Font（`§2b-4.2.24`, `§2b-4.2.37`）**：`font_file_ref` 非空且 `font_type_raw == "ttf"`（大小写敏感）→ 否则 `Invalid`（`InvalidFont`）。
8. **Display / ViewingGroup / Priority / ContextParameter（`§2b-4.2.20`–`§2b-4.2.26`）**：
   - `ViewingGroupLayer.display_mode_xml_ids` 须解析到 `PrDisplayMode`；`ViewingGroup.viewing_group_layer_xml_ids` 须解析到 `PrViewingGroupLayer` → 否则 `Invalid`（`UnresolvedDisplayRef`）；
   - `DisplayPlane` 必须提供 `has_order == true`，`DrawingPriority` 必须提供 `has_priority == true` → 否则 `Invalid`（`MissingOrderOrPriority`）；
   - `ContextParameter` 若 `has_default_value == true`，其值须与 `parameter_type` 兼容（`Boolean`: `"true"`/`"false"`；`Integer`: 十进制整数；`Double`: 有限实数；`Date`: `YYYY-MM-DD` 且月 `01..12` 日 `01..31`；`String`: 任意）→ 否则 `Invalid`（`InvalidContextDefault`）。
9. **Alert 组件（`§2b-4.2.30`–`§2b-4.2.35`）**：
   - `AlertMessage`：`texts` 非空；每条 `text` 非空且 `language` 为 3 位小写 ASCII 字母（ISO 639-2/T）；**必须至少包含一条 `language == "eng"` 的英文消息**；若 `icon_symbol_xml_id` 非空须解析到已登记 `Symbol` → 否则 `Invalid`（`InvalidAlertMessage`）。
   - `AlertHighlight`：`viewing_group_xml_ids` 至少 1 项且均解析到已登记 `ViewingGroup`；若 `msg_xml_id` 非空须解析到已登记 `AlertMessage` → 否则 `Invalid`（`InvalidAlertHighlight`）；当 `has_style == false` 时为合法，使用 `infer_highlight_style(priority)` 推导（`Alarm`→`AlarmHighlight`，其余→`CautionHighlight`）。
   - `Alert`：**`route_monitor` 与 `route_plan` 至少其一非空**；每条 `AlertInfo` 的 `priorities` 非空、`msg_xml_id` 必填且解析到已登记 `AlertMessage`、非空 `highlight_xml_id` 解析到已登记 `AlertHighlight` → 否则 `Invalid`（`InvalidAlert`）。

### 3.2 冻结的两类 `Warning` 规则
1. **`EcdisColourTokenTooFewPalettes`（`Warning`）**：`meta.ecdis_intended == true` 且 `ColourToken` 合法但 `1 <= values.size() < 3`（依据 `§2b-4.2.17` Remark：ECDIS 使用场景建议至少 3 套调色板值，如 Day/Dusk/Night）。
2. **`DuplicateDisplayPlaneOrder`（`Warning`）**：同一注册表内存在多个 `DisplayPlane` 具有相同 `order` 整数值（`§2b-4.2.23` 绘制顺序存在并列歧义）。

---

## 4. UTF-8 INI 配置格式（`parse_portrayal_register_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持可重复分节：`[register]`、`[schema]`、`[visual_item]`、`[colour_value]`、`[colour_palette]`、`[colour_token]`、`[font]`、`[display_mode]`、`[viewing_group_layer]`、`[viewing_group]`、`[display_plane]`、`[drawing_priority]`、`[context_parameter]`、`[alert_message]`、`[alert_highlight]`、`[alert]`；
- 逗号分隔列表字段（如 `colour_tokens`、`symbols`、`display_modes`、`viewing_group_layers`、`viewing_groups`）自动去空白；
- `[colour_token]` 支持多行 `value = <colour_value_xml_id>|<palette1,palette2>|<transparency>`；
- `[alert_message]` 支持多行 `text = <lang>|<message>`（省略 `|` 时默认 `eng`）；
- `[alert]` 支持多行 `route_monitor = <prio1,prio2>|<msg_xml_id>|<highlight_xml_id>` 与 `route_plan = <prio1,prio2>|<msg_xml_id>|<highlight_xml_id>`（`highlight_xml_id` 可为空）；
- 未知节名、非法键值或无效枚举字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--portrayal-reg <path>`：加载并校验指定 UTF-8 INI 文件，若无对应数据则按默认演示样本回退（当仅打开面板时）；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-portrayal-reg`：输出 `format_portrayal_register_summary` 至 `stdout` 并退出 `0`（若 `--portrayal-reg` 文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Portrayal Register (Part 2b)`；
  - 快捷键：**`Ctrl+Alt+B`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_portrayal_register` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口同步放开 `-R "^viewer_portrayal_register$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_PORTRAYAL_REG_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `pr_default_off.png`（默认折叠态，顶栏零增宽）
    2. `pr_day_panel.png`（Day 配色展开面板）
    3. `pr_dusk_panel.png`（Dusk 配色展开面板）
    4. `pr_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s100_portrayal_register` 覆盖全部 22 类注册项、6 组枚举 + `ParameterType`、`xmlID` 规则、视觉项 Schema/图像配对、sRGB/CIE 边界、ColourToken ECDIS `<3` Warning、Font `ttf`、DisplayPlane 重复顺序 Warning、ContextParameter 默认值类型校验、Alert `routeMonitor`/`routePlan` + 英文消息 + Highlight 推导、INI 解析/导出与负例；
2. 离屏 `viewer_portrayal_register` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **153/153 Passed（0 失败）**，既有 151 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
