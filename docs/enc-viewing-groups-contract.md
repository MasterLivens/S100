# `IHO-S164-ENC-VIEWING-GROUPS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-ENC-VIEWING-GROUPS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.1 – Display of ENC Data**（`§3.1.1 DisplayBase`、`§3.1.2 DisplayStandard`、`§3.1.3 DisplayOther`、`§3.1.4 ViewingGroupsStd` & `UnclassifiedFeatures`、`§3.1.5 ViewingGroupsOther`、`§3.1.6 TextGrouping`，lines 2954–3658；援引 **IHO S-98 C-9.5.2–C-9.5.5 / C-7.2.10 / C-11.2**）
- **基线提交**：`origin/main` = `3cb51e91aec2ce9f386e7f98e6dbcb0f2899bae8`（`IHO-S164-DISPLAY-SETTINGS-EXTRAS` 正式 Closed，CI #252 `52931351647` 双绿：Ubuntu 203/203、Windows 198/198；S-164 §3.4 100% 闭环）
- **输入 BRIEF**：`/workspace/research/iho-s164-enc-display-viewing-groups/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，收官 S-164 第 3 章 Chart Display 100% 闭环；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `viewing_group_filter.*`、`display_priorities.*`、`display_settings_extras.*`、`date_dependent_display.*`、`mariner_selections.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/enc_viewing_groups.hpp`
  - `src/core/enc_viewing_groups.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_enc_viewing_groups.cpp` → CTest **`s164_enc_viewing_groups`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_enc_viewing_groups.cpp` → CTest **`viewer_enc_viewing_groups`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_enc_viewing_groups$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`viewing_group_filter.*`、`display_priorities.*`、`display_settings_extras.*`、`date_dependent_display.*`、`mariner_selections.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 203 项 CTest 零回归**（Ubuntu 203 / Windows 198），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/enc_viewing_groups.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class EvgIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class EvgVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class EvgDisplayCategory : std::uint8_t { DisplayBase = 1, Standard = 2, Other = 3 };

struct EvgCategoryCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // e.g. "Coastline", "BuoyCardinal", "SeabedArea"
  EvgDisplayCategory feature_category{EvgDisplayCategory::DisplayBase};
  EvgDisplayCategory active_category{EvgDisplayCategory::Standard};
  bool user_attempted_disable{false};// DisplayBase cannot be disabled by user
  bool observed_visible{true};
};

struct EvgViewingGroupCheck {
  std::string check_id;              // Unique non-empty ID
  std::string group_name;            // e.g. "StandardBuoys", "OtherSeabed", "Unclassified"
  EvgDisplayCategory group_category{EvgDisplayCategory::Standard};
  EvgDisplayCategory active_category{EvgDisplayCategory::Standard};
  bool hmi_control_present{true};    // Required true for Standard/Other groups
  bool group_toggle_on{true};
  bool is_unclassified{false};       // 101AA00UNCLASS.000 fallback to Other Display
  bool observed_visible{true};
};

struct EvgTextGroupCheck {
  std::string check_id;              // Unique non-empty ID
  std::string text_group_name;       // e.g. "BaseMandatoryText", "ImportantText", "OtherText"
  EvgDisplayCategory group_category{EvgDisplayCategory::Standard};
  EvgDisplayCategory active_category{EvgDisplayCategory::Standard};
  bool text_group_on{true};
  bool observed_visible{true};
};

struct EvgScenario {
  std::string scenario_name;
  std::vector<EvgCategoryCheck> category_checks;
  std::vector<EvgViewingGroupCheck> viewing_group_checks;
  std::vector<EvgTextGroupCheck> text_group_checks;
};

struct EvgValidationIssue {
  EvgIssueSeverity severity{EvgIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct EncViewingGroupsReport {
  EvgVerdict verdict{EvgVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int category_check_count{0};
  int viewing_group_check_count{0};
  int text_group_check_count{0};
  int unclassified_fallback_count{0};
  int base_disable_blocked_count{0};
  int group_suppressed_count{0};
  std::vector<EvgValidationIssue> issues;
};

const char* evg_verdict_name(EvgVerdict v);
const char* evg_category_name(EvgDisplayCategory c);
EvgScenario builtin_s164_enc_viewing_groups_scenario();
EncViewingGroupsReport evaluate_enc_viewing_groups(const EvgScenario& scenario);
bool parse_enc_viewing_groups_ini(std::string_view text, EvgScenario& out, std::string& error);
bool load_enc_viewing_groups_file(const std::string& path, EvgScenario& out, std::string& error);
std::string format_enc_viewing_groups_summary(const EncViewingGroupsReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `feature_name`/`group_name`/`text_group_name`。
2. **`DisplayBaseCannotBeHidden`**（§3.1.1）：`feature_category == DisplayBase && !observed_visible`，或 `group_category == DisplayBase && !observed_visible`（含 `DisplayBase` 必需文字组不可被关闭）。
3. **`DisplayCategoryVisibilityViolation`**（§3.1.2 / §3.1.3）：对于非 `DisplayBase` 要素，`expected_visible = (static_cast<int>(feature_category) <= static_cast<int>(active_category))`，若 `observed_visible != expected_visible` 判 `Invalid`。
4. **`ViewingGroupControlViolation`**（§3.1.4 / §3.1.5）：
   - 非 `DisplayBase` 且非 `is_unclassified` 的 Viewing Group 缺少 HMI 控件（`!hmi_control_present`）判 `Invalid`；
   - `is_unclassified == true` 时规范归属 `Other`：`expected_visible = (active_category == Other) && group_toggle_on`，若 `observed_visible != expected_visible`（在 `Other` 下漏显或泄露到 `DisplayBase`/`Standard`）判 `Invalid`；
   - 其余非 `DisplayBase` 组：`expected_visible = (static_cast<int>(group_category) <= static_cast<int>(active_category)) && group_toggle_on`，若 `observed_visible != expected_visible` 判 `Invalid`。
5. **`TextGroupingVisibilityViolation`**（§3.1.6）：
   - `group_category == DisplayBase` 时必须始终可见（`!observed_visible` 判 `Invalid`）；
   - 其余文字分组：`expected_visible = (static_cast<int>(group_category) <= static_cast<int>(active_category)) && text_group_on`，若 `observed_visible != expected_visible` 判 `Invalid`。

### 3.2 冻结的三类 `Warning` 规则
1. **`DisplayBaseDisableBlocked`（`Warning`）**：用户尝试关闭 `Display Base` 要素或组（`user_attempted_disable == true` 或 `DisplayBase` 组 `group_toggle_on == false`），系统合规拒绝隐藏并保持可见（§3.1.1）。
2. **`UnclassifiedFeatureInOther`（`Warning`）**：未分类要素（`101AA00UNCLASS.000`）正确兜底归入 `Other Display` 显示（§3.1.4）。
3. **`ViewingOrTextGroupSuppressed`（`Warning`）**：用户在当前激活显示类别下主动关闭了某个 Standard/Other Viewing Group 或 Text Group，要素/文字按预期隐藏（§3.1.4–§3.1.6）。

### 3.3 内置参考套件
`builtin_s164_enc_viewing_groups_scenario()` 覆盖 §3.1.1–§3.1.6 全部 6 个小节：
- `DisplayBase`（`101AA00DBASE.000` 尝试关闭被拒绝保持可见）、`DisplayStandard`（`101AA00STNDR.000` 在 Standard 显、Base 隐）、`DisplayOther`（`101AA00OTHER.000` 在 Other 显、Standard 隐）；
- `ViewingGroupsStd` / `ViewingGroupsOther` 开关开启与关闭、`UnclassifiedFeatures`（`101AA00UNCLASS.000` 在 Other 下兜底显示）；
- `TextGrouping`（Base 必需文字常显、`ImportantText` 与 `OtherText` 按显示类别及分组开关过滤）；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_enc_viewing_groups` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[category]`、`[viewing_group]`、`[text_group]`；
- 未知节名或非法枚举/布尔返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--enc-viewing-groups <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-enc-viewing-groups`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `ENC Viewing Groups (S-164 §3.1)`；快捷键 **`Ctrl+Shift+Alt+B`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_enc_viewing_groups$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_ENC_VIEWING_GROUPS_OUT_DIR`** 导出 4 张 `1280×800` PNG：`evg_default_off.png`、`evg_day_panel.png`、`evg_dusk_panel.png`、`evg_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_enc_viewing_groups` 覆盖 §3.1.1–§3.1.6 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_enc_viewing_groups` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **205/205 Passed**，既有 203 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
