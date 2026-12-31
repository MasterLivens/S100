# `IHO-S164-DISPLAY-SETTINGS-EXTRAS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-DISPLAY-SETTINGS-EXTRAS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.4.5–3.4.10**（`§3.4.5 ColourPalettes1`–`3`、`§3.4.6 AdditionalInformation1`–`3`、`§3.4.7 ScaleMinimum`、`§3.4.8 FullLightLines`、`§3.4.9 OtherLanguages`、`§3.4.10 LanguagePacks`，lines 4627–4948；援引 **IHO S-98 C-14.3 / C-12.8 / C-9.8 / C-12.10.2**）
- **基线提交**：`origin/main` = `bdd0354336c97caed6e8beb2bf17e76d5fe3805e`（`IHO-S164-DATE-DEPENDENT-DISPLAY` 正式 Closed，CI #251 `52923535234` 双绿：Ubuntu 201/201、Windows 196/196；S-164 §3.3 100% 闭环）
- **输入 BRIEF**：`/workspace/research/iho-s164-display-settings-extras/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，收官 S-164 §3.4 Display Settings 100% 闭环；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `safety_depth_shallow_labels.*`、`mariner_selections.*`、`date_dependent_display.*`、`display_priorities.*`、`language_selection.*`、`language_packs.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/display_settings_extras.hpp`
  - `src/core/display_settings_extras.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_display_settings_extras.cpp` → CTest **`s164_display_settings_extras`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_display_settings_extras.cpp` → CTest **`viewer_display_settings_extras`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_display_settings_extras$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`safety_depth_shallow_labels.*`、`mariner_selections.*`、`date_dependent_display.*`、`display_priorities.*`、`language_selection.*`、`language_packs.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 201 项 CTest 零回归**（Ubuntu 201 / Windows 196），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/display_settings_extras.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class DseIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class DseVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class DsePalette : std::uint8_t { Day = 1, Dusk = 2, Night = 3 };

struct DsePaletteCheck {
  std::string check_id;              // Unique non-empty ID
  DsePalette requested_palette{DsePalette::Day};
  DsePalette active_palette{DsePalette::Day};
  double measured_luma{220.0};       // [0, 255]; Night must be < 60.0
};

struct DseAdditionalInfoCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // Non-empty
  bool has_info{false};
  bool has_document{false};
  bool highlight_info_on{false};
  bool highlight_document_on{false};
  bool observed_info_symbol{false};
  bool observed_document_symbol{false};
};

struct DseScaleMinCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // Non-empty
  int display_scale_den{100000};     // > 0
  int scale_minimum_den{50000};      // > 0
  bool scale_min_enabled{true};
  bool observed_visible{false};
};

struct DseFullLightLinesCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // Non-empty
  bool full_light_lines_on{false};
  bool observed_full_length{false};
};

struct DseLanguageCheck {
  std::string check_id;              // Unique non-empty ID
  std::string subject_name;          // Feature or catalogue item
  std::string requested_lang{"fra"}; // ISO 639-2/T (3 lowercase ASCII letters)
  bool language_pack_installed{true};
  bool translation_available{true};
  std::string observed_lang{"fra"};  // Expected requested_lang if installed & available, else "eng"
  std::string observed_text;         // Must be non-empty
};

struct DseScenario {
  std::string scenario_name;
  std::vector<DsePaletteCheck> palette_checks;
  std::vector<DseAdditionalInfoCheck> info_checks;
  std::vector<DseScaleMinCheck> scale_min_checks;
  std::vector<DseFullLightLinesCheck> light_line_checks;
  std::vector<DseLanguageCheck> language_checks;
};

struct DseValidationIssue {
  DseIssueSeverity severity{DseIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DisplaySettingsExtrasReport {
  DseVerdict verdict{DseVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int palette_check_count{0};
  int info_check_count{0};
  int scale_min_check_count{0};
  int light_line_check_count{0};
  int language_check_count{0};
  int scale_min_disabled_count{0};
  int language_fallback_count{0};
  std::vector<DseValidationIssue> issues;
};

const char* dse_verdict_name(DseVerdict v);
const char* dse_palette_name(DsePalette p);
DseScenario builtin_s164_display_settings_extras_scenario();
DisplaySettingsExtrasReport evaluate_display_settings_extras(const DseScenario& scenario);
bool parse_display_settings_extras_ini(std::string_view text, DseScenario& out, std::string& error);
bool load_display_settings_extras_file(const std::string& path, DseScenario& out, std::string& error);
std::string format_display_settings_extras_summary(const DisplaySettingsExtrasReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：5 类检查数组均为空；空/重复 `check_id`；空 `feature_name`/`subject_name`；`measured_luma` 越界 `[0, 255]` 或 NaN；非正 `display_scale_den`/`scale_minimum_den`；非法 ISO 639-2/T 语言码（非 3 位小写 ASCII 字母）。
2. **`PaletteComplianceViolation`**（§3.4.5）：`active_palette != requested_palette`，或 `requested_palette == Night && measured_luma >= 60.0`，或同时提供 `Day` 与 `Dusk` / `Night` 检查时违背亮度递减（`dusk_luma >= day_luma - 20.0` 或 `night_luma >= dusk_luma`）。
3. **`AdditionalInfoHighlightViolation`**（§3.4.6）：`expected_info = has_info && highlight_info_on`、`expected_doc = has_document && highlight_document_on`，若 `observed_info_symbol != expected_info || observed_document_symbol != expected_doc` 判 `Invalid`。
4. **`ScaleMinimumVisibilityViolation`**（§3.4.7）：`expected_visible = !scale_min_enabled || (display_scale_den <= scale_minimum_den)`，若 `observed_visible != expected_visible` 判 `Invalid`。
5. **`FullLightLinesMismatch`**（§3.4.8）：`observed_full_length != full_light_lines_on`。
6. **`LanguageRenderingViolation`**（§3.4.9 / §3.4.10）：`observed_text.empty()`；或 `language_pack_installed && translation_available` 时 `observed_lang != requested_lang`（错误回退英文）；或缺失语言包/译文时 `observed_lang != "eng"`。

### 3.2 冻结的三类 `Warning` 规则
1. **`ScaleMinimumDisabled`（`Warning`）**：用户关闭 `Scale min` 上下文参数（`scale_min_enabled == false`），原受 `SCAMIN` 抑制要素恢复显示（§3.4.7）。
2. **`LanguageFallbackToEnglish`（`Warning`）**：目标语言包未安装或某要素缺少该语种译文，安全回退默认英文 `"eng"` 并输出非空文本（§3.4.9 / §3.4.10）。
3. **`FullLightLinesActive`（`Warning`）**：开启 `Full light lines` 绘制完整长度扇形灯弧线（§3.4.8）。

### 3.3 内置参考套件
`builtin_s164_display_settings_extras_scenario()` 覆盖 §3.4.5–§3.4.10 全部 6 项：
- `DAY`/`DUSK`/`NIGHT` 三色板亮度合规（`230.0 / 52.0 / 26.0`）；
- `AdditionalInformation1`–`3`（默认无符号、`Highlight info` 开启、`Highlight document` 开启）；
- `ScaleMinimum`（`1:100,000` 下 `scale_minimum = 50,000` 开启隐藏 + 关闭恢复显示）；
- `FullLightLines`（开启完整灯弧线 + 关闭截短灯弧线）；
- `OtherLanguages` / `LanguagePacks`（`"fra"` 已安装且有译文正确输出法文 + 缺失译文安全回退 `"eng"`）；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 6 类 `Invalid` 负例在 `s164_display_settings_extras` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[palette]`、`[info]`、`[scale_min]`、`[light_line]`、`[language]`；
- 未知节名或非法枚举/布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--display-settings-extras <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-display-settings-extras`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Display Settings (S-164 §3.4.5–§3.4.10)`；快捷键 **`Ctrl+Shift+Alt+A`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_display_settings_extras$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_DISPLAY_SETTINGS_EXTRAS_OUT_DIR`** 导出 4 张 `1280×800` PNG：`dse_default_off.png`、`dse_day_panel.png`、`dse_dusk_panel.png`、`dse_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_display_settings_extras` 覆盖 §3.4.5–§3.4.10 全部正例与 6 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_display_settings_extras` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **203/203 Passed**，既有 201 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
