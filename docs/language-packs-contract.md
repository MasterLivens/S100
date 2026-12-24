# `IHO-S100-LANGUAGE-PACKS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-LANGUAGE-PACKS`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 18 — *Language Packs***（§18-1 至 §18-6，命名空间 `S100_LA` / `http://www.iho.int/s100/la/5.0`：语言包元数据与 ISO 639-2/T 三字母目标语言码校验、Exchange Set `(resource_id, language)` 唯一性冲突检出、源 XML 资源标识与版本断言匹配、翻译生命周期状态 `New`/`Modified`/`Deleted`/`Translated`、唯一 XPath 节点替换与源文漂移保护、多语覆盖率与安全回退源语言治理）
- **基线提交**：`origin/main` = `5a75ceba4f867dab423982d6bafd8f6556654d88`（`IHO-S100-INTEROP-CATALOGUE` 正式 Closed，CI #209 `51540990989` 双绿：Ubuntu 121/121、Windows 116/116）
- **输入 BRIEF**：`/workspace/research/iho-s100-language-packs/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 与既有 `language_selection.*` 的正交边界
- 既有 `language_selection.*` 覆盖 **S-98 §10.2** 数据集要素文本（English vs National Language）的显示选择；
- 本刀覆盖 **S-100 Part 18** XML 语言包（`TranslationPackageType`）对 S-100 框架 XML 支撑资源（Feature Catalogue、Portrayal Catalogue、Interoperability Catalogue 等）的翻译治理。两者完全正交，**严禁改动 `language_selection.*`**。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/language_packs.hpp`
  - `src/core/language_packs.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套，防止 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_language_packs.cpp` → CTest **`s100_language_packs`**（原生）
  - `tests/test_viewer_language_packs.cpp` → CTest **`viewer_language_packs`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_language_packs$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `language_selection.*`、`interoperability_catalogue.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*`、`pick_governance.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 121 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/language_packs.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class LpItemStatus : std::uint8_t {
  Translated = 1, // Default when status is omitted (§18-6.1)
  New = 2,
  Modified = 3,
  Deleted = 4
};

enum class LpItemDisposition : std::uint8_t {
  Applied = 1,
  SourceFallback = 2,        // No translation item for node, or requested == source language
  SkippedNew = 3,
  SkippedModified = 4,
  SkippedDeleted = 5,
  OriginalTextDrift = 6,
  EmptyTranslation = 7,
  PathNotFound = 8,
  AmbiguousPath = 9,
  ResourceMismatch = 10,
  DuplicatePackRejected = 11
};

enum class LpVerdict : std::uint8_t {
  Pass = 1,
  PartialFallback = 2,
  FallbackToSource = 3,
  ConflictDetected = 4
};

struct LpSourceNode {
  std::string path;
  std::string text;
};

struct LpSourceResource {
  std::string resource_id;
  std::string source_language{"eng"};
  std::vector<LpSourceNode> nodes;
};

struct LpResourceIdentification {
  std::string path;
  std::string expected_value;
};

struct LpTranslationItem {
  std::string path;
  std::string original;
  LpItemStatus status{LpItemStatus::Translated};
  bool has_status{false};
  std::string translation;
};

struct LpSourceFile {
  std::string resource_id;
  std::vector<LpResourceIdentification> identifications;
  std::vector<LpTranslationItem> items;
};

struct LpResponsibleParty {
  std::string name;
  std::string role;
};

struct LpTranslationPackage {
  std::string package_id;
  std::string language;       // ISO 639-2/T 3 ASCII letters, normalized lowercase
  std::string issue_date;     // Required non-empty ISO date
  std::string issue_time;     // Optional
  std::vector<LpResponsibleParty> parties;
  std::vector<LpSourceFile> source_files;
};

struct LpResolvedNode {
  std::string resource_id;
  std::string path;
  std::string source_text;
  std::string final_text;
  std::string package_id;
  LpItemDisposition disposition{LpItemDisposition::SourceFallback};
  std::string detail;
};

struct LpAuditEntry {
  std::string resource_id;
  std::string package_id;
  std::string path;
  LpItemDisposition disposition{LpItemDisposition::PathNotFound};
  std::string detail;
};

struct LanguagePacksSpec {
  std::string requested_language{"eng"};
  std::string fallback_language{"eng"};
  std::vector<LpSourceResource> resources;
  std::vector<LpTranslationPackage> packages;
};

struct LanguagePacksReport {
  std::string requested_language;
  std::string fallback_language;
  LpVerdict verdict{LpVerdict::Pass};
  std::size_t total_source_nodes{0};
  std::size_t applied_count{0};
  std::size_t fallback_count{0};
  std::size_t drift_count{0};
  std::size_t skipped_status_count{0};
  std::size_t unresolved_path_count{0};
  std::size_t duplicate_pack_conflicts{0};
  std::size_t resource_mismatch_count{0};
  double coverage_pct{0.0};
  std::vector<LpResolvedNode> resolved_nodes; // Sorted by (resource_id ASC, path ASC)
  std::vector<LpAuditEntry> audit_entries;    // Sorted by (resource_id ASC, path ASC, package_id ASC)
};

bool is_valid_iso639_2t(std::string_view code);

LanguagePacksReport evaluate_language_packs(const LanguagePacksSpec& spec);

bool parse_language_packs_ini(std::string_view text,
                              LanguagePacksSpec* out,
                              std::string* error = nullptr);
bool load_language_packs_spec(const std::filesystem::path& path,
                              LanguagePacksSpec* out,
                              std::string* error = nullptr);

std::string format_language_packs_text(const LanguagePacksReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 ISO 639-2/T 语言码与 Exchange Set 唯一性（§18-4.1、§18-5.2）
- `is_valid_iso639_2t(code)` 校验严格 3 位 ASCII 字母（`[A-Za-z]{3}`），内部规范化为小写（如 `"ZHO"` → `"zho"`）。
- 同一 Exchange Set 中针对同一 `(resource_id, normalized_language)` 存在 `>= 2` 份 `SourceFile` 时：必须显式记为 **`DuplicatePackRejected`** 冲突（`duplicate_pack_conflicts++`），**严禁静默覆盖**，该资源所有节点安全回退源语言（`SourceFallback`）并记录审阅条目。

### 3.2 源 XML 资源标识与版本断言（§18-4.3–§18-4.4、§18-6.1）
- 应用某份 `LpSourceFile` 前，必须验证其全部 `identifications`：每条 `(path, expected_value)` 在对应 `LpSourceResource.nodes` 中必须**唯一命中 1 个节点**且 `node.text == expected_value`。
- 任一断言 0 命中、`>= 2` 命中或值不等 → 整份 `SourceFile` 判 **`ResourceMismatch`**（`resource_mismatch_count++`），严禁套用任何译文，该资源全部节点回退源语言并记录审阅条目。

### 3.3 翻译条目生命周期、唯一 XPath 约束与源文漂移保护（§18-4.5–§18-4.6、§18-6.1）
- 命中 `0` 个源节点 → `PathNotFound`（`unresolved_path_count++`，记入 `audit_entries`）；
- 命中 `>= 2` 个源节点 → `AmbiguousPath`（`unresolved_path_count++`，拒绝替换，保留源文并记入 `audit_entries`）；
- 唯一命中 1 个源节点时：
  - `New` → `SkippedNew`（`skipped_status_count++`，保留源文）；
  - `Modified` → `SkippedModified`（`skipped_status_count++`，保留源文）；
  - `Deleted` → `SkippedDeleted`（`skipped_status_count++`，不修改源文）；
  - `Translated`（含省略 `has_status == false`）：
    - 若 `!item.original.empty() && item.original != node.text` → `OriginalTextDrift`（`drift_count++`，拒绝过时译文，保留源文）；
    - 若 `item.translation` 为空或纯空白 → `EmptyTranslation`（保留源文，`fallback_count++`）；
    - 否则 → `Applied`（`final_text = item.translation`，`applied_count++`）。

### 3.4 覆盖率、确定性排序与总体裁决（§18-5.3）
- `coverage_pct = (total_source_nodes == 0) ? 100.0 : (100.0 * static_cast<double>(applied_count) / static_cast<double>(total_source_nodes))`。
- `resolved_nodes` 严格按 `(resource_id ASC, path ASC)` 排序；`audit_entries` 严格按 `(resource_id ASC, path ASC, package_id ASC)` 排序。
- **确定性 `LpVerdict` 优先级**：
  1. `ConflictDetected`：`duplicate_pack_conflicts > 0 || resource_mismatch_count > 0`；
  2. `FallbackToSource`：无冲突/失配，且 `applied_count == 0`（如 `requested_language == source_language` 或无匹配语言包）；
  3. `PartialFallback`：`applied_count > 0` 且存在未替换/跳过/漂移/未解析节点（`applied_count < total_source_nodes || unresolved_path_count > 0 || drift_count > 0 || skipped_status_count > 0`）；
  4. `Pass`：无冲突/失配且全部源节点已替换且无漂移/未解析/跳过异常。

### 3.5 轻量 UTF-8 INI 语法（零外部依赖）
- `[request]`（必填）：`requested_language`（合法 ISO 639-2/T）、可选 `fallback_language`（默认 `eng`）；
- `[resource.<id>]`（至少 1 节）：`resource_id`、`source_language`（默认 `eng`）；
- `[node.<id>]`：归属 `resource`（引用 `resource_id`）、`path`、`text`；
- `[package.<id>]`：`package_id`、`language`（合法 ISO 639-2/T）、`issue_date`（必填非空）、可选 `issue_time`、`party`（可选 `name|role`）；
- `[source_file.<id>]`：`package`（引用 `package_id`）、`resource_id`；
- `[ident.<id>]`：`source_file`（引用 `source_file` 节 id）、`path`、`expected_value`；
- `[item.<id>]`：`source_file`、`path`、可选 `original`、可选 `status`（`translated`/`new`/`modified`/`deleted`）、`translation`。
- 缺失文件、非法 ISO 639-2/T 语言码、缺失必填字段、无效枚举、悬空引用或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--langpack-spec <file>`：加载并评估语言包 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-langpack`：输出 `format_language_packs_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--langpack-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Language Packs` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+G`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Language Pack Summary**：Target/Fallback Language、Overall Verdict、Applied/Fallback/Drift/Skipped/Unresolved/Conflict 计数与 Coverage %；
  2. **Translations & Audit Table**：精简列宽展示资源标识、路径、最终文本与处置状态，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Language Packs` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_language_packs`
覆盖：ISO 639-2/T 校验、单包正常替换与覆盖率、`ResourceIdentification` 版本匹配/失配拦截、Exchange Set 重复 `(resource_id, language)` 冲突拦截、`New`/`Modified`/`Deleted` 状态跳过、`original` 源文漂移拦截、空译文回退、0 命中 `PathNotFound` 与多命中 `AmbiguousPath` 拦截、目标语言等于源语言直通、INI 合法/非法路径与 `format_language_packs_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_language_packs`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_language_packs$"`。
- CLI `--dump-langpack` 退码 `0`，非法/缺失 `--langpack-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_LANGPACK_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `lp_default_off.png`（默认折叠基线）；
  2. `lp_day_panel.png`（Day 调色板展开面板）；
  3. `lp_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `lp_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
