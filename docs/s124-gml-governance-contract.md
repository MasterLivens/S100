# `IHO-S124-GML-GOVERNANCE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S124-GML-GOVERNANCE`
- **规范依据**：**IHO S-124 Edition 2.0.0（2025-03-28，基于 S-100 Ed. 5.2.0）** *Navigational Warnings Product Specification*（§4.3.2 / §4.3.3 / Table 9-1 / §9.1.2 / §9.1.3）、**IHO S-124 Annex A DCEG Edition 2.0.0**、**IHO S-100 Edition 5.2.0 Part 10b GML**
- **基线提交**：`origin/main` = `fd81dc7f5c6dcd9fbdcf1032f906f8f47f3e5193`（`IHO-S111-DCF-VALIDATION` 正式 Closed，CI `53086614851` 双绿：Ubuntu 221/221、Windows 216/216）
- **输入 BRIEF**：`/workspace/research/iho-s124-ed2-gml-governance/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，路线 1 第 3 刀；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `nav_warning.*`、`navwarn_manager.*`、`docs/s124-contract.md`、`s111_dcf_validation.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/s124_gml_governance.hpp`
  - `src/core/s124_gml_governance.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_s124_gml_governance.cpp` → CTest **`s124_gml_governance`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_s124_gml_governance.cpp` → CTest **`viewer_s124_gml_governance`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_s124_gml_governance$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`nav_warning.*`、`navwarn_manager.*`、`docs/s124-contract.md`、`s111_dcf_validation.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 221 项 CTest 零回归**（Ubuntu 221 / Windows 216），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/s124_gml_governance.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class S2gIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S2gVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class S2gDatasetType : std::uint8_t {
  NewWarning = 1,
  Cancellation = 2,
  ReIssue = 3,
  InForceBulletin = 4,
  TextOnlyNoPosition = 5
};
enum class S2gWarningType : std::uint8_t {
  Navarea = 1,
  SubArea = 2,
  Coastal = 3,
  Local = 4,
  InForceBulletin = 5
};
enum class S2gGeometryKind : std::uint8_t {
  Point = 1,
  MultiPoint = 2,
  Curve = 3,
  CompositeCurve = 4,
  Surface = 5,
  MultiSurface = 6,
  AreaAffected = 7
};
enum class S2gReferenceCategory : std::uint8_t {
  Cancellation = 1,
  InForce = 2,
  Supplementary = 3
};

struct S2gDatasetPreambleCheck {
  std::string check_id;
  std::string dataset_id;
  S2gDatasetType dataset_type{S2gDatasetType::NewWarning};
  int preamble_count{1};                  // Must be exactly 1 (§9.1.2)
  std::string agency_responsible;         // Non-empty
  std::string name_of_series;             // Non-empty
  std::string warning_identifier;         // Non-empty
  int warning_number{1};                  // > 0
  int year{2025};                         // >= 1900 && <= 2100
  S2gWarningType warning_type{S2gWarningType::Navarea};
  std::string navwarn_type_general;       // Non-empty for warning datasets
  std::string navwarn_type_details;       // Must be compatible with general when non-empty
  std::string publication_time;           // YYYY-MM-DDTHH:MM:SSZ
  std::string fixed_date_start;           // Optional YYYYMMDD
  std::string fixed_date_end;             // Optional YYYYMMDD (>= start when both set)
  std::string cancellation_date;          // Required YYYYMMDD for Cancellation
  bool has_text_placement{false};         // Forbidden (Invalid) for InForceBulletin
  bool cancels_previous_bulletin{true};   // Required true for InForceBulletin
  bool text_body_non_empty{true};         // Required true for TextOnlyNoPosition
};

struct S2gGeometryCheck {
  std::string check_id;
  std::string dataset_id;
  S2gGeometryKind kind{S2gGeometryKind::Point};
  int vertex_count{1};                    // Point/MultiPoint >= 1; Curve/CompositeCurve >= 2; Surface/MultiSurface/AreaAffected >= 4
  double min_lat{-10.0};                  // [-90, 90]
  double max_lat{10.0};                   // >= min_lat, [-90, 90]
  double min_lon{-10.0};                  // [-180, 180]
  double max_lon{10.0};                   // >= min_lon, [-180, 180]
  bool ring_closed{true};                 // Required true for Surface/MultiSurface/AreaAffected
  bool non_degenerate{true};              // Required true (non-zero length/area)
  bool has_interior_hole{false};
  bool crosses_antimeridian_unsplit{false}; // If true => Invalid (must be split into E/W parts)
  bool antimeridian_split_clean{false};   // Informational: split cleanly into E/W parts
};

struct S2gMultilingualRefCheck {
  std::string check_id;
  std::string dataset_id;
  std::string source_warning_id;
  S2gWarningType warning_type{S2gWarningType::Navarea};
  std::vector<std::string> language_codes;// ISO 639-2/3 3-letter lowercase codes (e.g. "eng", "fra", "zho")
  bool all_texts_non_empty{true};
  bool has_reference{false};
  S2gReferenceCategory reference_category{S2gReferenceCategory::Cancellation};
  std::string target_warning_id;
  bool target_exists_in_collection{true};
};

struct S2gScenario {
  std::string scenario_name;
  std::vector<S2gDatasetPreambleCheck> preamble_checks;
  std::vector<S2gGeometryCheck> geometry_checks;
  std::vector<S2gMultilingualRefCheck> multilingual_ref_checks;
};

struct S2gValidationIssue {
  S2gIssueSeverity severity{S2gIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S124GmlGovernanceReport {
  S2gVerdict verdict{S2gVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int preamble_check_count{0};
  int geometry_check_count{0};
  int multilingual_ref_check_count{0};
  int missing_english_navarea_count{0};
  int dangling_reference_count{0};
  int antimeridian_split_count{0};
  std::vector<S2gValidationIssue> issues;
};

const char* s2g_verdict_name(S2gVerdict v);
const char* s2g_dataset_type_name(S2gDatasetType t);
const char* s2g_warning_type_name(S2gWarningType w);
const char* s2g_geometry_kind_name(S2gGeometryKind g);
const char* s2g_reference_category_name(S2gReferenceCategory c);
S2gScenario builtin_s124_gml_governance_scenario();
S124GmlGovernanceReport evaluate_s124_gml_governance(const S2gScenario& scenario);
bool parse_s124_gml_governance_ini(std::string_view text, S2gScenario& out, std::string& error);
bool load_s124_gml_governance_file(const std::string& path, S2gScenario& out, std::string& error);
std::string format_s124_gml_governance_summary(const S124GmlGovernanceReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `dataset_id`。
2. **`PreambleCardinalityOrSeriesViolation`**（§9.1.2 / §9.1.3 / §4.3.2–§4.3.3）：
   - `preamble_count != 1`；
   - `agency_responsible.empty() || name_of_series.empty() || warning_identifier.empty() || warning_number <= 0 || year < 1900 || year > 2100 || publication_time.empty()`；
   - `fixed_date_start` 与 `fixed_date_end` 均非空时 `fixed_date_start > fixed_date_end`；
   - `InForceBulletin`：`has_text_placement == true` 或 `!cancels_previous_bulletin`；
   - `Cancellation`：`cancellation_date.empty()`；
   - `TextOnlyNoPosition`：`!text_body_non_empty`；
   - 非 `InForceBulletin` / `Cancellation` 时 `navwarn_type_general.empty()`。
3. **`GmlGeometryOrAntimeridianViolation`**（Part 10b / DCEG）：
   - WGS-84 越界（`min_lat < -90.0 || max_lat > 90.0 || min_lat > max_lat || min_lon < -180.0 || max_lon > 180.0 || min_lon > max_lon`）；
   - 点数不足（`Point`/`MultiPoint` `< 1`；`Curve`/`CompositeCurve` `< 2`；`Surface`/`MultiSurface`/`AreaAffected` `< 4`）；
   - 面要素未闭合（`!ring_closed`）或退化（`!non_degenerate`）；
   - `crosses_antimeridian_unsplit == true`（跨 180° 经线未拆分）。
4. **`MultilingualTextViolation`**：
   - `language_codes.empty()`、任一语种码非 3 位小写字母（ISO 639-2/3）、或 `!all_texts_non_empty`。
5. **`SelfReferenceCancellationViolation`**：
   - `has_reference == true` 且（`target_warning_id.empty()` 或 `reference_category == Cancellation && target_warning_id == source_warning_id`）。

### 3.2 冻结的三类 `Warning` 规则
1. **`NavareaMissingEnglishText`（`Warning`）**：`warning_type == Navarea` 且 `language_codes` 中不含 `"eng"`。
2. **`DanglingReferenceTarget`（`Warning`）**：`has_reference == true` 且 `!target_exists_in_collection`（目标警告在当前集合中未命中/悬空）。
3. **`AntimeridianGeometrySplitNotice`（`Warning`）**：跨 180° 反子午线几何已合规拆分为东西两份合法几何（`antimeridian_split_clean == true`）。

### 3.3 内置参考套件
`builtin_s124_gml_governance_scenario()` 覆盖 S-124 Ed. 2.0.0 全场景：
- 全部 5 类数据集（`NewWarning`、`Cancellation`、`ReIssue`、`InForceBulletin`、`TextOnlyNoPosition`）；
- `Point`、`Curve`、`Surface`（含内洞）、`MultiSurface`、`AreaAffected` 及 180° 反子午线合规拆分提示；
- 多语种电文（`eng`+`fra`/`zho`）、NAVAREA 缺 `eng` 告警与悬空取消引用告警；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s124_gml_governance` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[preamble]`、`[geometry]`、`[multilingual_ref]`；逗号分隔 `language_codes` 自动去首尾空白；
- 未知节名或非法枚举/布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--s124-gml-governance <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-s124-gml-governance`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `S-124 Ed.2 GML & Refs (DCEG)`；快捷键 **`Ctrl+Shift+Alt+K`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_s124_gml_governance$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_S124_GML_GOVERNANCE_OUT_DIR`** 导出 4 张 `1280×800` PNG：`s2g_default_off.png`、`s2g_day_panel.png`、`s2g_dusk_panel.png`、`s2g_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s124_gml_governance` 覆盖全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_s124_gml_governance` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **223/223 Passed**，既有 221 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
