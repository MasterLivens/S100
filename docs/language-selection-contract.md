# `IHO-S100-LANGUAGE-SELECTION` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-LANGUAGE-SELECTION`
- **规范依据**：IHO S-98 Ed 2.0.0 §10.2（*Common text and information attributes*：`PreferredLanguage`、`NationalLanguage`、`featureName` `name`/`language`/`nameUsage` 1/2/3 与 `information/text` 多语言解析），与 §18 Dual-Fuel 保持语言分域一致
- **基线提交**：`origin/main` = `0e0f6aee472786c0a7c95d45b1653f5c51bae82f`（`IHO-S100-DUAL-FUEL` 正式 Closed，CI #195 `51336300056` 双绿：Ubuntu 95/95、Windows 90/90）
- **输入 BRIEF**：`/workspace/research/iho-s100-language-selection/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零 ICU 依赖）：
  - `include/s100/language_selection.hpp`
  - `src/core/language_selection.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_language_selection.cpp` → CTest **`s100_language_selection`**（原生）
  - `tests/test_viewer_language_selection.cpp` → CTest **`viewer_language_selection`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_language_selection$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** 全局 `mm_to_px`、符号/线型绘制、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`include/s100/host_adapter.hpp`、`src/core/host_adapter.cpp`、`include/s100/context_parameters.hpp`、`include/s100/dual_fuel.hpp`、`include/s100/dataset_overlaps.hpp`、`include/s100/projected_data.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 95 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不修改现有 Lua portrayal 引擎的实时文本重绘管线；
- 不引入 ICU 或第三方本地化库。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/language_selection.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零 ICU 依赖：

```cpp
struct LanguageSettings {
  std::vector<std::string> preferred_languages;  // Ordered normalized ISO 639-2/T codes (S-100 only)
  bool national_language{false};                 // Boolean (S-57 ENC only per S-98 §10.2)
};

struct FeatureNameEntry {
  std::string name;      // UTF-8 string
  std::string language;  // ISO 639-2/T lowercase (may be empty)
  int name_usage{1};     // 1 = default display, 2 = alternate display, 3 = not for chart display (pick-only)
};

struct InformationTextEntry {
  std::string language;  // ISO 639-2/T lowercase (may be empty)
  std::string text;      // UTF-8 string
  std::string headline;  // Optional UTF-8 headline
};

struct MultilingualFeature {
  std::string id;
  std::string product;        // Normalized uppercase, e.g. "S-101", "S-124", "S-57"
  std::string feature_class;  // e.g. "IslandGroup", "LightAllAround", "NavigationalWarning"
  std::vector<FeatureNameEntry> feature_names;
  std::vector<InformationTextEntry> information;
  // Optional S-57 fields (used only when product == "S-57")
  std::string s57_default_name;
  std::string s57_national_name;
};

enum class NameMatchSource : std::uint8_t {
  PreferredMatch = 1,           // S-100 matched PreferredLanguage
  DefaultUsage1 = 2,            // S-100 fallback to nameUsage == 1
  FallbackFirstDisplayable = 3, // S-100 fallback to first displayable (usage != 3) non-empty name
  S57National = 4,              // S-57 NationalLanguage == true & s57_national_name non-empty
  S57Default = 5,               // S-57 default Latin name
  SuppressedOrEmpty = 6         // All names are nameUsage == 3 or empty (chart display suppressed)
};

struct ResolvedFeatureName {
  NameMatchSource source{NameMatchSource::SuppressedOrEmpty};
  std::string display_name;                // Empty when SuppressedOrEmpty
  std::string matched_language;            // Language code of display_name (if any)
  int matched_preference_index{-1};        // 0-based index in preferred_languages, or -1
  std::vector<std::string> pick_only_names;// Preserved nameUsage == 3 names for Pick report
  std::size_t alternate_count{0};          // Other displayable names not chosen
};

enum class InfoMatchSource : std::uint8_t {
  None = 0,
  PreferredMatch = 1,
  FallbackEnglish = 2,
  FallbackFirstNonEmpty = 3
};

struct ResolvedInformationText {
  InfoMatchSource source{InfoMatchSource::None};
  std::string language;
  std::string text;
  std::string headline;
  int matched_preference_index{-1};
};

struct MultilingualFeatureAssessment {
  std::string feature_id;
  std::string product;
  std::string feature_class;
  bool is_s57{false};
  ResolvedFeatureName resolved_name;
  ResolvedInformationText resolved_info;
};

struct LanguageSelectionScenario {
  LanguageSettings settings;
  std::vector<MultilingualFeature> features;
};

struct LanguageSelectionReport {
  LanguageSettings normalized_settings;
  std::vector<MultilingualFeatureAssessment> assessments;
  std::size_t preferred_match_count{0};
  std::size_t default_usage1_count{0};
  std::size_t fallback_count{0};
  std::size_t s57_national_count{0};
  std::size_t s57_default_count{0};
  std::size_t suppressed_count{0};
  std::size_t info_preferred_match_count{0};
};

// Normalizes ordered language codes (trim, ASCII lowercase, deduplicate preserving first occurrence, drop empties).
std::vector<std::string> normalize_language_list(const std::vector<std::string>& raw);
std::vector<std::string> parse_preferred_languages_csv(const std::string& csv);

// Resolves S-98 §10.2 featureName & information/text deterministically.
ResolvedFeatureName resolve_feature_name(const MultilingualFeature& feature,
                                         const LanguageSettings& settings);
ResolvedInformationText resolve_information_text(const std::vector<InformationTextEntry>& entries,
                                                 const std::vector<std::string>& preferred_languages);

// Full scenario evaluation.
LanguageSelectionReport evaluate_language_selection(const LanguageSelectionScenario& scenario);

// Zero-dependency UTF-8 INI scenario parser.
bool parse_language_spec_text(const std::string& text,
                              LanguageSelectionScenario* out,
                              std::string* error = nullptr);
bool load_language_spec_file(const std::filesystem::path& path,
                             LanguageSelectionScenario* out,
                             std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-language and CTest assertions.
std::string format_language_selection_text(const LanguageSelectionReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 语言列表规范化与产品域隔离（S-98 §10.2）
1. `normalize_language_list`：对每个元素去除首尾 ASCII 空白、ASCII 转小写、丢弃空串、按**首次出现顺序**去重；`parse_preferred_languages_csv` 按 `,` / `;` 分隔后再调用 `normalize_language_list`（空串 `""` 返回空列表）。
2. **产品域隔离**：
   - `product == "S-57"`（大小写归一化）：**仅受 `NationalLanguage` 控制，忽略 `PreferredLanguage`**；若 `national_language == true` 且 `s57_national_name` 非空 → `S57National`，否则若 `s57_default_name` 非空 → `S57Default`（均空则 `SuppressedOrEmpty`）。
   - 其他所有产品（`S-101`、`S-102`、`S-104`、`S-111`、`S-124` 等 S-100 产品）：**仅受 `PreferredLanguage` 控制，忽略 `NationalLanguage`**。

### 3.2 S-100 `featureName` 确定性裁决算法（S-98 §10.2）
1. 遍历 `feature.feature_names`：
   - 若 `name` 为空 → 忽略；
   - 若 `name_usage == 3` → **严禁用于图面显示**，但原样保留至 `pick_only_names`；
   - 若 `name_usage == 1 || name_usage == 2` → 加入可显示候选集合（保持原始顺序）。
2. 若 `normalized_preferred_languages` 非空，按索引 `p = 0 .. N-1` 依次在可显示候选中寻找首个 `language == pref[p]` 的条目 → 命中则返回 `PreferredMatch`（记录 `matched_preference_index = p`、`matched_language = pref[p]`）。
3. 若未命中或 `preferred_languages` 为空，在可显示候选中寻找首个 `name_usage == 1` 的条目 → 返回 `DefaultUsage1`。
4. 若仍无 `name_usage == 1`，回退至可显示候选的首条 → 返回 `FallbackFirstDisplayable`。
5. 若可显示候选为空 → 返回 `SuppressedOrEmpty`（`display_name` 为空，`pick_only_names` 仍完整保留）。
6. 须原生通过 S-98 §10.2 `IslandGroup` 标准算例（保留完整 UTF-8）：
   - `fin`: `Turvesaaret` (`1`), `smn`: `Lavŋesuolluuh` (`2`), `sms`: `Lâu'ŋŋsuõllu` (`2`)；
   - `[sms, smn]` → `Lâu'ŋŋsuõllu`；`[smn, sms]` → `Lavŋesuolluuh`；`[]` 或 `[fra]` → `Turvesaaret`。

### 3.3 `information/text` 多语言解析
- 过滤 `text` 为空的条目；
- 按 `normalized_preferred_languages` 优先级查找首个 `language` 精确匹配 → `PreferredMatch`；
- 未命中时查找首个 `language == "eng"` → `FallbackEnglish`；
- 仍未命中时取首条非空文本 → `FallbackFirstNonEmpty`；无任何有效文本 → `None`。

### 3.4 轻量 UTF-8 INI 场景语法（零外部依赖）
- 忽略空行与 `#` / `;` 注释行（注意值内部的 `;` 或 UTF-8 字符不得破坏；仅行首空白后为 `#` / `;` 时视作注释）；
- `[config]`（可选）：`preferred_languages = sms, smn`、`national_language = true|false`；
- `[feature]`（至少 1 个）：
  - 必填：`id`、`product`；可选：`class`、`s57_default_name`、`s57_national_name`；
  - 可重复键 `name = <lang>|<usage>|<utf8_name>`（如 `name = sms|2|Lâu'ŋŋsuõllu`；`<usage>` 必须为 `1`/`2`/`3`）；
  - 可重复键 `info = <lang>|<utf8_headline>|<utf8_text>`（`<utf8_headline>` 可为空）。
- 文件缺失、未知节名、非法 `usage`、缺少必填键、或有效 `[feature]` 数为 0 时返回 `false` 并填充 `error`。

### 3.5 确定性文本报告（`format_language_selection_text`）
包含清晰分段：
1. 摘要头：`PreferredLanguage`, `NationalLanguage (S-57 only)`, `Features`, `Counts (PREF_MATCH, USAGE1, FALLBACK, S57_NAT, S57_DEF, SUPPRESSED, INFO_PREF)`；
2. 逐要素明细：`ID | Product | Class | Display Name | Source | Language | Pick-Only | Info`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--language-spec <file>`：加载多语言场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--preferred-languages <csv>`：可选覆盖场景中的 `PreferredLanguage` 列表（支持空串 `""` 清空偏好；缺失参数值写 `stderr` 并以退码 **`2`** 退出）。
- `--dump-language`：将 `format_language_selection_text(...)` 输出至 `stdout` 并以退码 **`0`** 退出（若 `--language-spec` 非法仍以退码 `2` 退出）。

### 4.2 右侧默认折叠 `Language & Text` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+N`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Language Settings & Summary**：`PreferredLanguage` 有序列表、`NationalLanguage` 开关（标明 S-57 only）、要素总数及 `PREF_MATCH` / `USAGE1` / `S57_NAT` / `FALLBACK` / `SUPP` 计数；
  2. **Resolved Feature Names & Info Table**：要素 ID、产品、解析显示名（完整 UTF-8）、命中来源标签（`PREF_MATCH` / `USAGE1` / `FALLBACK` / `S57_NAT` / `S57_DEF` / `SUPP`）、语言代码。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#195 一次双绿经验）
- `Language & Text` 面板及其**全部子控件**（`QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_language_selection`
覆盖：
1. S-98 §10.2 `IslandGroup` 标准算例（`[sms, smn]` → `Lâu'ŋŋsuõllu`、`[smn, sms]` → `Lavŋesuolluuh`、未命中/空列表 → `Turvesaaret`）；
2. `nameUsage = 3` 图面屏蔽与 `pick_only_names` 保留、无 `nameUsage = 1` 时的 `FallbackFirstDisplayable`；
3. 语言列表规范化（trim、小写、去重保序）与完整 UTF-8 多语种（萨米语变音符号、中文等）；
4. `information/text` 按 `PreferredLanguage` 匹配、`eng` 回退与首条非空回退；
5. S-57 `NationalLanguage` 开/关裁决且严格忽略 `PreferredLanguage`；
6. 合法/非法 INI 解析错误路径与 `format_language_selection_text` 确定性文本断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_language_selection`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_language_selection$"`。
- CLI `--dump-language`（含 `--preferred-languages` 覆盖验证）退码 `0`，非法/缺失 `--language-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_LANGUAGE_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `lang_default_off.png`：默认折叠基线（零回归）；
  2. `lang_day_panel.png`：Day 调色板展开 `Language & Text` 面板；
  3. `lang_dusk_panel.png`：Dusk 调色板展开 `Language & Text` 面板；
  4. `lang_night_panel.png`：Night 调色板展开 `Language & Text` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
