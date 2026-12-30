# `IHO-S100-MAINTENANCE-PROCEDURES` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-MAINTENANCE-PROCEDURES`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 12 — *S-100 Maintenance Procedures***（`§12-1`–`§12-3.3` + 规范性 **Appendix 12-A: S-100 Maintenance – Change Proposal Form**；引用 IHO Resolution 2/2007；覆盖 Clarification / Revision / NewEdition 三级变更分类、严格 `major.minor.patch` 版本递进算术、变更清单必填、技术与商业评估及成员国审批治理、防绕过校验、累计修订汇入、向后兼容性与 Appendix 12-A 提案表必填校验）
- **基线提交**：`origin/main` = `1e9de50d42cc665037351d99a94b18d53b74ad32`（`IHO-S100-PORTRAYAL-REGISTER` 正式 Closed，CI `52655066439` 双绿：Ubuntu 153/153、Windows 148/148）
- **输入 BRIEF**：`/workspace/research/iho-s100-maintenance-procedures/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `register_management.*` / `concept_data_dictionary.*` / `portrayal_register.*` 覆盖 Part 2/2a/2b GI Registry 维护，`product_specifications.*` 覆盖 Part 11 产品规范维护章节；
- 本刀作为完全独立的正交模块落地 **S-100 Part 12 标准自身维护程序与 Appendix 12-A 变更提案校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不涉 GI Registry 维护、产品规范维护流程、Part 16a 及在线 IHO 秘书处提交）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/maintenance_procedures.hpp`
  - `src/core/maintenance_procedures.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_maintenance_procedures.cpp` → CTest **`s100_maintenance_procedures`**（原生）
  - `tests/test_viewer_maintenance_procedures.cpp` → CTest **`viewer_maintenance_procedures`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_maintenance_procedures$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `portrayal_register.*`、`concept_data_dictionary.*`、`register_management.*`、`product_specifications.*`、`product.hpp`、`conceptual_schema.*`、`imagery_gridded_data.*`、`gfm.*`、`spatial_schema.*`、`core_metadata.*`、`imagery_gridded_metadata.*`、`coverage.*`、`hdf5_product.*`、`feature_catalogue.*`、`portrayal_catalogue.*`、`portrayal_engine.*`、`data_quality.*`、`crs.*`、`gml_data_format.*`、`data_protection_permits.*`、`exchange_set.*`、`iso8211.*`、`nav_warning.*`、`online_data_exchange.*`、`language_packs.*`、`interoperability_catalogue.*`、`projected_data.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 153 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/maintenance_procedures.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class MpIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class MpVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §12-2.1 – §12-2.3 Three mutually exclusive change types
enum class MpChangeType : std::uint8_t {
  Clarification = 1,
  Revision = 2,
  NewEdition = 3
};

// §12-3 Semantic version major.minor.patch (non-negative integers)
struct MpVersion {
  int major{0};
  int minor{0};
  int patch{0};

  bool operator==(const MpVersion& o) const {
    return major == o.major && minor == o.minor && patch == o.patch;
  }
  bool operator!=(const MpVersion& o) const { return !(*this == o); }
};

// Appendix 12-A Location of change (1..* per proposal)
struct MpProposalLocation {
  std::string s100_version;     // Required valid M.m.p
  std::string part_no;          // Required non-empty
  std::string section_no;       // Required non-empty
  std::string proposal_summary; // Required non-empty
};

// Normative Appendix 12-A Change Proposal Form
struct MpChangeProposal {
  std::string proposal_id;      // Optional identifier; unique when non-empty
  std::string organization;     // Required non-empty
  std::string date;             // Required ISO 8601 YYYY-MM-DD
  std::string contact;          // Required non-empty
  std::string email;            // Required valid basic email syntax
  MpChangeType proposal_type{MpChangeType::Clarification};
  bool has_semantic_change{false};      // Anti-bypass (§12-2.1 / §12-2.2)
  bool introduces_new_constructs{false}; // Requires NewEdition (§12-2.3)
  std::vector<MpProposalLocation> locations; // Required 1..*
  std::string change_proposal;  // Required non-empty detailed text
  std::string justification;    // Required non-empty rationale & references
};

// §12-1 – §12-3 S-100 Maintenance Release Package
struct MpMaintenanceRelease {
  std::string release_title;
  std::string coordinating_body{"S-100WG"};
  std::string submission_email{"addt@iho.int"};
  std::string previous_version; // Required valid M.m.p
  std::string target_version;   // Required valid M.m.p matching transition rule
  MpChangeType change_type{MpChangeType::Clarification};

  // Governance flags (§12-1, §12-2)
  bool technically_assessed{false};
  bool commercially_assessed{false};
  bool subordinate_body_approved{false}; // Required for Clarification (§12-2.1)
  bool stakeholder_consulted{false};     // Required for Revision / NewEdition
  bool member_states_approved{false};    // Required for Revision / NewEdition
  bool evaluated_and_tested{false};      // Recommended for Revision / NewEdition (Warning if false)
  bool includes_cumulative_clarifications{false}; // Required for Revision / NewEdition
  bool includes_cumulative_revisions{false};      // Required for NewEdition
  bool backward_compatible{true};                 // Required (§12-1)
  bool has_semantic_change{false};                // Anti-bypass (§12-2.2)
  bool introduces_new_constructs{false};          // Requires NewEdition (§12-2.3)

  std::vector<std::string> change_list;       // Required 1..* (§12-3)
  std::vector<MpChangeProposal> proposals;    // 0..* Appendix 12-A forms
};

struct MpValidationIssue {
  MpIssueSeverity severity{MpIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct MaintenanceProceduresReport {
  MpVerdict verdict{MpVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  MpChangeType change_type{MpChangeType::Clarification};
  std::string previous_version;
  std::string target_version;
  std::string expected_target_version;
  int change_list_count{0};
  int proposal_count{0};
  int location_count{0};
  std::vector<MpValidationIssue> issues;
};

bool parse_mp_version(std::string_view text, MpVersion& out);
std::string format_mp_version(const MpVersion& v);
MpVersion expected_next_version(const MpVersion& prev, MpChangeType type);
bool is_valid_mp_iso_date(std::string_view date);
bool is_valid_mp_email(std::string_view email);

const char* mp_verdict_name(MpVerdict v);
const char* mp_change_type_name(MpChangeType t);

MaintenanceProceduresReport validate_maintenance_release(const MpMaintenanceRelease& rel);
bool parse_maintenance_release_ini(std::string_view text, MpMaintenanceRelease& out, std::string& error);
bool load_maintenance_release_file(const std::string& path, MpMaintenanceRelease& out, std::string& error);
std::string format_maintenance_procedures_summary(const MaintenanceProceduresReport& report);
```

---

## 3. 确定性校验规则与严重级别冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **语义版本格式与严格递进（`§12-3.1`–`§12-3.3`）**：
   - `previous_version` 与 `target_version` 均须解析为非负整数 `M.m.p`（无前导正负号、无多余段）→ 否则 `Invalid`（`InvalidVersionFormat`）；
   - `target_version` 须严格等于 `expected_next_version(prev, change_type)`：
     - `Clarification`：`(M, m, p + 1)`；
     - `Revision`：`(M, m + 1, 0)`；
     - `NewEdition`：`(M + 1, 0, 0)`；
     不匹配 → `Invalid`（`InvalidVersionTransition`）。
2. **变更清单必填（`§12-3`）**：`change_list` 为空或含空条 → `Invalid`（`MissingChangeList`）。
3. **技术与商业评估（`§12-2`）**：`!technically_assessed || !commercially_assessed` → `Invalid`（`MissingAssessment`）。
4. **向后兼容性（`§12-1`）**：`!backward_compatible` → `Invalid`（`BackwardCompatibilityBroken`）。
5. **分级审批治理（`§12-2.1`–`§12-2.3`）**：
   - `Clarification` 须 `subordinate_body_approved == true` → 否则 `Invalid`（`ClarificationApprovalMissing`）；
   - `Revision` 与 `NewEdition`（"significant change"）须同时满足 `stakeholder_consulted == true` 且 `member_states_approved == true` → 否则 `Invalid`（`SignificantChangeGovernanceMissing`）。
6. **累计修订汇入（`§12-2.2`–`§12-2.3`）**：
   - `Revision` 须 `includes_cumulative_clarifications == true`；
   - `NewEdition` 须同时满足 `includes_cumulative_clarifications == true` 且 `includes_cumulative_revisions == true`；
   否则 → `Invalid`（`CumulativeRollupMissing`）。
7. **防绕过与层级一致（`§12-2.1`–`§12-2.3`）**：
   - `Clarification` 发布或提案声明 `has_semantic_change == true` 或 `introduces_new_constructs == true` → `Invalid`（`AntiBypassViolation`）；
   - `Revision` 发布或提案声明 `introduces_new_constructs == true`（新概念/新功能/新数据类型须归类为 `NewEdition`）→ `Invalid`（`AntiBypassViolation`）；
   - 任意提案的 `proposal_type` 级别高于发布包的 `change_type`（`Clarification < Revision < NewEdition`）→ `Invalid`（`AntiBypassViolation`）。
8. **规范性 Appendix 12-A 提案表必填项**：
   - 每条提案须满足：`organization` 非空、`date` 为有效 `YYYY-MM-DD`、`contact` 非空、`email` 合法（含非空局部名、`@`、含 `.` 的域名且无空白）、`locations` 至少 1 项（每项须有合法 `s100_version` 及非空 `part_no`、`section_no`、`proposal_summary`）、`change_proposal` 非空、`justification` 非空；非空 `proposal_id` 不得重复 → 否则 `Invalid`（`InvalidProposalForm`）。

### 3.2 冻结的两类 `Warning` 规则
1. **`SignificantChangeNotEvaluated`（`Warning`）**：`Revision` 或 `NewEdition` 的 `evaluated_and_tested == false`（依据 `§12-2.2`/`§12-2.3`："should be evaluated and tested wherever practicable"）。
2. **`ProposalVersionMismatch`（`Warning`）**：当 `previous_version` 与提案位置 `s100_version` 均合法但二者不等时发出告警，提示核对提案所基于的基准版本。

---

## 4. UTF-8 INI 配置格式（`parse_maintenance_release_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 3 节：`[release]`（单节）、`[proposal]`（可重复）与 `[location]`（可重复，归属最近一个 `[proposal]`，亦可在 `[proposal]` 内用多行 `location = <s100_version>|<part_no>|<section_no>|<proposal_summary>` 简写）；
- `[release]` 内支持多行 `change = <description>` 填充 `change_list`；
- 枚举字面量：`Clarification` / `Revision` / `NewEdition`（大小写敏感）；布尔值：`true` / `false`；
- 未知节名、非法键值、孤立 `[location]` 或无效枚举/布尔字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--maintenance-spec <path>`：加载并校验指定 UTF-8 INI 文件；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-maintenance`：输出 `format_maintenance_procedures_summary` 至 `stdout` 并退出 `0`（若 `--maintenance-spec` 文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Maintenance Procedures (Part 12)`；
  - 快捷键：**`Ctrl+Alt+V`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_maintenance_procedures` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口同步放开 `-R "^viewer_maintenance_procedures$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_MAINTENANCE_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `mp_default_off.png`（默认折叠态，顶栏零增宽）
    2. `mp_day_panel.png`（Day 配色展开面板）
    3. `mp_dusk_panel.png`（Dusk 配色展开面板）
    4. `mp_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s100_maintenance_procedures` 覆盖 Clarification / Revision / NewEdition 三级版本递进、change list、评估与成员国审批、向后兼容性、防绕过校验、累计汇入、Appendix 12-A 提案表必填项、2 类冻结 `Warning`、INI 解析/导出与负例；
2. 离屏 `viewer_maintenance_procedures` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **155/155 Passed（0 失败）**，既有 153 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
