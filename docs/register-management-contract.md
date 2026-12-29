# `IHO-S100-REGISTER-MANAGEMENT` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-REGISTER-MANAGEMENT`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 2 — *Management of Registers***（ISO 19135:2005 Level 2 Profile：`§2-2`、`§2-4`–`§2-8` 全部 9 个 `S100_RE_*` 类型与枚举、6 类 IHO GI Registry 注册表、`camelCase` 4 条硬规则、4 类提案语义与合法性校验、审批/撤回/申诉三要素、提交机构名录与治理时限 `<= 12 个月` / `<= 14 天`）
- **基线提交**：`origin/main` = `82d994e45dfd1abf94347ee2403b8feb90af0a0c`（`IHO-S100-PRODUCT-SPECIFICATIONS` 正式 Closed，CI #222 `52516393470` 双绿：Ubuntu 147/147、Windows 92/92 + 50 viewer = 142/142）
- **输入 BRIEF**：`/workspace/research/iho-s100-register-management/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 Part 1/3/4a/4b/4c/5/6/7/8/9/10a/10b/10c/11/14/15/16/17/18 模块均已闭环；
- 本刀作为完全独立的正交模块落地 **S-100 Part 2 通用注册表治理模型（`S100_RE_*`）与生命周期审计核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不涉在线 GI Registry 同步与 Part 2a/2b 领域特化扩展）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/register_management.hpp`
  - `src/core/register_management.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_register_management.cpp` → CTest **`s100_register_management`**（原生）
  - `tests/test_viewer_register_management.cpp` → CTest **`viewer_register_management`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_register_management$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `product.hpp`、`product_specifications.*`、`conceptual_schema.*`、`imagery_gridded_data.*`、`gfm.*`、`spatial_schema.*`、`core_metadata.*`、`imagery_gridded_metadata.*`、`coverage.*`、`hdf5_product.*`、`feature_catalogue.*`、`data_quality.*`、`crs.*`、`gml_data_format.*`、`data_protection_permits.*`、`exchange_set.*`、`iso8211.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 147 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/register_management.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class ReIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class ReVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §2-4.2.1 Six Registers in the IHO GI Registry
enum class ReRegisterKind : std::uint8_t {
  Concept = 1,
  DataDictionary = 2,
  Portrayal = 3,
  Metadata = 4,
  ProductSpecification = 5,
  ProducerCode = 6
};

// §2-8.4 S100_RE_ItemStatus (6 literals)
enum class ReItemStatus : std::uint8_t {
  Processing = 1,
  Valid = 2,
  Superseded = 3,
  NotValid = 4,
  Retired = 5,
  Clarified = 6
};

// §2-8.6 S100_RE_SimilarityToSource (6 literals)
enum class ReSimilarityToSource : std::uint8_t {
  Identical = 1,
  Restyled = 2,
  ContextAdded = 3,
  Generalization = 4,
  Specialization = 5,
  Unspecified = 6
};

// §2-8.9 S100_RE_ProposalType (4 literals)
enum class ReProposalType : std::uint8_t {
  Addition = 1,
  Clarification = 2,
  Supersession = 3,
  Retirement = 4
};

// §2-8.10 S100_RE_ProposalStatus (11 literals)
enum class ReProposalStatus : std::uint8_t {
  NotYetDetermined = 1,
  Transferred = 2,
  Retransferred = 3,
  Accepted = 4,
  Rejected = 5,
  Withdrawn = 6,
  Negotiation = 7,
  Appeal = 8,
  AppealTransferred = 9,
  AppealAccepted = 10,
  AppealRejected = 11
};

struct ReLocale {
  std::string language{"eng"};
  std::string country;
  std::string character_encoding{"utf8"};
};

// §2-5.6.1 / §2-7.2 Qualified Submitting Organization
struct ReSubmittingOrganization {
  std::string org_id;
  std::string name;
  std::string representative_name;    // Required >= 1 appointed representative
  std::string representative_contact; // Required contact info
  bool qualified{true};
};

// §2-8.5 S100_RE_ReferenceSource
struct ReReferenceSource {
  bool present{false};
  std::string reference_identifier;
  std::string source_document;        // Required when present
  ReSimilarityToSource similarity{ReSimilarityToSource::Unspecified};
};

// §2-8.7 S100_RE_Reference
struct ReReference {
  std::string reference_identifier;
  std::string source_document;        // Required
};

// §2-8.8 S100_RE_ManagementInfo + §2-6.1 / §2-7.1 Governance & Appeal fields
struct ReManagementInfo {
  ReProposalType proposal_type{ReProposalType::Addition};
  std::string submitting_organisation; // Required; must resolve to qualified SubmittingOrganization
  std::string proposed_change;         // Required
  std::string justification;           // Required
  std::string date_proposed;           // Required ISO 8601 YYYY-MM-DD
  std::string date_amended;            // Required ISO 8601 YYYY-MM-DD (>= date_proposed)
  std::string date_accepted;           // Required when proposal_status == Accepted / AppealAccepted
  ReProposalStatus proposal_status{ReProposalStatus::NotYetDetermined};
  std::vector<std::string> control_body_notes;
  // §2-5.7.2 Clarification modified fields (only definition, otherReferences, remarks allowed)
  std::vector<std::string> modified_fields;
  // §2-6.1 Legitimacy flags
  bool within_item_class{true};
  bool within_register_scope{true};
  bool duplicate_proposal{false};
  // §2-6(5) Cross-Register Manager coordination days (<= 14 days)
  bool has_coordination_days{false};
  int coordination_days{0};
  // §2-7.1.2 Appeal mandatory triad (when proposal_status is Appeal*)
  std::string appeal_situation;
  std::string appeal_justification;
  std::string appeal_impact;
};

// §2-8.3 S100_RE_RegisterItem
struct ReRegisterItem {
  int item_identifier{0};              // Required > 0, unique within Register
  std::string name;                    // Required
  std::string definition;              // Mandatory for Concept, DataDictionary, Portrayal, Metadata
  std::string remarks;
  ReItemStatus item_status{ReItemStatus::Valid};
  std::vector<std::string> aliases;
  std::string camel_case;              // Optional; 4 hard rules + Registry uniqueness when present
  bool is_concept{true};
  std::string definition_source;
  std::string reference_text;
  ReReferenceSource reference_source;
  std::vector<ReReference> references;
  std::vector<int> superseded_by_ids;  // Required >= 1 existing newer item_identifier when Superseded
  std::vector<ReManagementInfo> management_info; // Required 1..*
};

// §2-8.2 S100_RE_Register + §2-5.2 Governance
struct ReRegisterSpec {
  std::string name;                    // Required
  ReRegisterKind kind{ReRegisterKind::Concept};
  ReLocale operating_language;
  std::string content_summary;         // Required
  std::string uri;                     // Required valid URI
  std::string date_of_last_change;     // Required ISO 8601 YYYY-MM-DD
  bool has_periodic_report_months{false};
  int periodic_report_months{0};       // §2-5.2(5) <= 12 months
  std::vector<ReSubmittingOrganization> submitting_organizations;
  std::vector<ReRegisterItem> items;
};

struct ReDiagnostic {
  std::string code; // MissingRegisterField, InvalidDate, InvalidUri,
                    // InvalidSubmittingOrg, UnqualifiedSubmittingOrg,
                    // DuplicateItemIdentifier, MissingItemField, MissingMandatoryDefinition,
                    // InvalidCamelCase, DuplicateCamelCase, MissingManagementInfo,
                    // MissingReferenceSourceDocument, InvalidManagementField,
                    // InvalidDateOrder, MissingDateAccepted, IllegitimateProposal,
                    // InvalidClarificationScope, InvalidSupersessionReference,
                    // StatusConsistencyViolation, IncompleteAppeal,
                    // PeriodicReportIntervalExceeded, CoordinationDeadlineExceeded
  ReIssueSeverity severity{ReIssueSeverity::Invalid};
  std::string clause; // e.g. "2-5.2", "2-5.7.2", "2-6.1", "2-7.1.2", "2-8.2", "2-8.3", "2-8.8"
  std::string subject;
  std::string detail;
};

struct RegisterManagementReport {
  ReVerdict verdict{ReVerdict::Valid};
  std::string register_name;
  ReRegisterKind register_kind{ReRegisterKind::Concept};
  std::string date_of_last_change;
  std::size_t submitting_org_count{0};
  std::size_t item_count{0};
  std::size_t valid_item_count{0};
  std::size_t processing_item_count{0};
  std::size_t superseded_item_count{0};
  std::size_t retired_item_count{0};
  std::size_t clarified_item_count{0};
  std::size_t not_valid_item_count{0};
  std::size_t management_record_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<ReDiagnostic> diagnostics;
};

bool is_valid_register_camel_case(std::string_view value, bool is_concept = true);

RegisterManagementReport evaluate_register_management(const ReRegisterSpec& spec);

bool parse_register_management_ini(std::string_view text,
                                   ReRegisterSpec* out,
                                   std::string* error = nullptr);
bool load_register_management_file(const std::filesystem::path& path,
                                   ReRegisterSpec* out,
                                   std::string* error = nullptr);

std::string format_register_management_text(const RegisterManagementReport& report);
```

---

## 3. 核心规范规则（MUST）

### 3.1 `S100_RE_Register` 与提交机构名录（`§2-5.2`、`§2-5.6.1`、`§2-8.2`）
- `name`、`operating_language.language`、`content_summary`、`uri`（合法 URI）、`date_of_last_change`（合法 `YYYY-MM-DD`）必填 → 缺失/非法记 `MissingRegisterField` / `InvalidUri` / `InvalidDate`（`Invalid`）。
- 每个 `ReSubmittingOrganization` 须具备非空 `org_id`/`name`/`representative_name`/`representative_contact` → 缺失记 `InvalidSubmittingOrg`（`Invalid`）。
- `periodic_report_months > 12`（`§2-5.2(5)`）→ 记 `PeriodicReportIntervalExceeded`（冻结为 **`Warning`**）。

### 3.2 `S100_RE_RegisterItem` 与 `camelCase` 四规则（`§2-8.3`）
- `item_identifier > 0` 且在 Register 内唯一（重复/非正记 `DuplicateItemIdentifier` / `MissingItemField`，`Invalid`）；`name` 非空、`management_info` 至少 1 条（缺记 `MissingManagementInfo`，`Invalid`）。
- 当 `kind` 为 `Concept`、`DataDictionary`、`Portrayal` 或 `Metadata` 时，`definition` 必填 → 缺失记 `MissingMandatoryDefinition`（`Invalid`）。
- `camel_case` 非空时：
  - 仅允许 ASCII `A-Z`、`a-z`、`0-9`（无空格/下划线/标点），且 `is_concept == true` 时首字符必须为小写 `a-z` → 违反记 `InvalidCamelCase`（`Invalid`）；
  - 全 Register 内必须唯一 → 重复记 `DuplicateCamelCase`（`Invalid`）。
- `reference_source`（`present == true`）与每条 `references` 须有非空 `source_document` → 缺失记 `MissingReferenceSourceDocument`（`Invalid`）。
- 当 `item_status == Superseded`（`§2-5.7.3`）：`superseded_by_ids` 至少 1 项，且每项须指向 Register 内已存在且 `id != item_identifier`（不同且较新）的条目 → 违反记 `InvalidSupersessionReference`（`Invalid`）。

### 3.3 `S100_RE_ManagementInfo`、提案语义、审批与申诉（`§2-5.7`、`§2-6.1`、`§2-7.1`、`§2-8.8`）
- `submitting_organisation`、`proposed_change`、`justification`、`date_proposed`、`date_amended` 必填，日期合法且 `date_proposed <= date_amended` → 违反记 `InvalidManagementField` / `InvalidDate` / `InvalidDateOrder`（`Invalid`）。
- 若 `submitting_organizations` 名录非空，则 `submitting_organisation` 须命中名录中 `qualified == true` 的机构（按 `org_id` 或 `name` 匹配）→ 未命中或不合格记 `UnqualifiedSubmittingOrg`（`Invalid`）。
- `§2-6.1` 合法性：`!within_item_class || !within_register_scope || duplicate_proposal` → 记 `IllegitimateProposal`（`Invalid`）。
- `§2-5.7.2` `Clarification`：若 `modified_fields` 非空，所有字段仅允许属于 `{definition, otherReferences, remarks}`（不区分大小写），出现 `name`/`camelCase`/`portrayal` 等实质字段 → 记 `InvalidClarificationScope`（`Invalid`）。
- `§2-7.1` 状态一致：
  - `proposal_status` 为 `Accepted` 或 `AppealAccepted` 时，`date_accepted` 必填且合法且 `date_accepted >= date_proposed`（缺失记 `MissingDateAccepted`，`Invalid`）；
  - 若 `proposal_status == Accepted` 且最新管理记录为 `Addition`，而条目 `item_status == NotValid` 或 `Processing`；或 `proposal_status == Rejected` 且新增条目仍为 `Valid` → 记 `StatusConsistencyViolation`（`Invalid`）。
- `§2-7.1.2` `Appeal`：当 `proposal_status` 为 `Appeal`/`AppealTransferred`/`AppealAccepted`/`AppealRejected` 时，`appeal_situation`、`appeal_justification`、`appeal_impact` 三项必填 → 缺失记 `IncompleteAppeal`（`Invalid`）。
- `§2-6(5)` 跨 Register Manager 协调：`has_coordination_days && coordination_days > 14` → 记 `CoordinationDeadlineExceeded`（冻结为 **`Warning`**）。
- **确定性总判优先级**：`Invalid`（`invalid_issue_count > 0`）> `Warning`（`warning_issue_count > 0`）> `Valid`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- 仅接受 `[register]`、`[submitting_org.<id>]`、`[item.<id>]`、`[management.<item_id>.<seq>]`、`[reference.<item_id>.<seq>]`；
- 缺失文件、非法枚举/数字格式或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--register-spec <file>`：加载并评估 Part 2 INI；缺失参数、文件不可读或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-register`：输出 `format_register_management_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--register-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Register Management (Part 2)` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Alt+R`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Register, Status Breakdown & Verdict Summary**：Register Name/Kind/DateOfLastChange、Overall Verdict、6 态条目分布（Valid/Processing/Superseded/Retired/Clarified/NotValid）与提交机构计数；
  2. **Items, Proposals & Diagnostics Table**：精简列宽展示条目状态、`camelCase`/提案生命周期与诊断明细（含条款号），无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Register Management (Part 2)` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_register_management`
覆盖：完整合法 Concept / DataDictionary Register（含合格提交机构、有效 `addition`/`clarification`/`supersession`/`retirement` 生命周期、`camelCase` 合法与 `appealAccepted` 三要素）全绿 `Valid`；4 条 `camelCase` 硬规则与重名拦截、Concept/Portrayal 缺 `definition`、重复 `itemIdentifier`、非法日期/顺序/缺失 `dateAccepted`、不合格提交机构与 `§2-6.1` 合法性拒收、`Clarification` 改实质字段拦截、`Superseded` 缺替代引用拦截、`Appeal` 缺三要素拦截、`periodic_report_months > 12` 与 `coordination_days > 14` 触发 `Warning`、INI 合法/非法路径与 `format_register_management_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_register_management`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_register_management$"`。
- CLI `--dump-register` 退码 `0`，非法/缺失 `--register-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_REGISTER_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `re_default_off.png`（默认折叠基线）；
  2. `re_day_panel.png`（Day 调色板展开面板）；
  3. `re_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `re_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
