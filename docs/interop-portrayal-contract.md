# `IHO-S164-INTEROP-PORTRAYAL` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-INTEROP-PORTRAYAL`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.7 – Portrayal of multiple datasets under Interoperability**（`§3.7.1 CorruptInteroperabilityCatalogue`、`§3.7.2 UpdatedInteroperabilityCatalogue`、`§3.7.3 InteroperabilityCataloguePortrayal`，lines 4974–5073；援引 **IHO S-100 Part 9** 与 **S-98 Annex C C-7.2.9**）
- **基线提交**：`origin/main` = `bb33bb4d7a8baf683961e66bb80f8e19c0f5a837`（`IHO-S164-NAV-HAZARDS-BASIC` 正式 Closed，CI #247 `52897107716` 双绿：Ubuntu 193/193、Windows 188/188；S-164 第 4、5、6、7 章 100% 闭环）
- **输入 BRIEF**：`/workspace/research/iho-s164-interoperability-catalogue/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `interoperability_catalogue.*`（`IHO-S100-INTEROP-CATALOGUE`）、`harmonised_portrayal.*`、`catalogues/` 及全部已闭环模块**完全正交**；
- **严禁修改** `catalogues/`、全局 `mm_to_px`、多产品画布实际混合绘制及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/interop_portrayal.hpp`
  - `src/core/interop_portrayal.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_interop_portrayal.cpp` → CTest **`s164_interop_portrayal`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_interop_portrayal.cpp` → CTest **`viewer_interop_portrayal`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_interop_portrayal$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/多产品混合绘制逻辑、`interoperability_catalogue.*`、`harmonised_portrayal.*`、`nav_hazards_basic.*`、`radar_overlay_chart1.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 193 项 CTest 零回归**（Ubuntu 193 / Windows 188），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/interop_portrayal.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class IopIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class IopVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct IopCatalogueInstallCheck {
  std::string check_id;              // Unique non-empty ID
  std::string catalogue_id;          // Non-empty IC identifier
  std::string version;               // Non-empty semver-like e.g. "2.0.0"
  std::string issue_date;            // Exact 8-digit YYYYMMDD
  bool is_corrupt{false};            // §3.7.1: corrupt/inconsistent IC
  bool observed_installed{true};
  bool user_error_shown{false};      // Required true when is_corrupt == true
  std::string prior_active_version;  // Optional prior valid IC version
  std::string post_active_version;   // Must equal prior_active_version on reject, or version on accept
  std::string post_active_date;      // Must equal issue_date when accepted
  int prior_level{1};                // 0, 1, or 2
  int new_level{1};                  // 0, 1, or 2
  bool suppressed_set_changed{false};
  bool interleaving_changed{false};
};

struct IopPortrayalCheck {
  std::string check_id;              // Unique non-empty ID
  std::string combination_id;        // e.g. "S-101/S-102/S-104", "S-124/S-101", "S-129/S-101"
  int active_level{1};               // 0, 1, or 2
  bool level2_notice_shown{false};   // Required true when active_level == 2
  bool expected_interleaving_applied{true};
  bool observed_interleaving_applied{true};
  bool expected_substitution_applied{false}; // Must be false at Level 1, true when Level 2 rule substitutes
  bool observed_substitution_applied{false};
  bool expected_suppression_applied{false};
  bool observed_suppression_applied{false};
};

struct IopScenario {
  std::string scenario_name;
  std::vector<IopCatalogueInstallCheck> install_checks;
  std::vector<IopPortrayalCheck> portrayal_checks;
};

struct IopValidationIssue {
  IopIssueSeverity severity{IopIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct InteropPortrayalReport {
  IopVerdict verdict{IopVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int install_check_count{0};
  int portrayal_check_count{0};
  int corrupt_rejected_count{0};
  int level2_active_count{0};
  int transition_count{0};
  std::vector<IopValidationIssue> issues;
};

const char* iop_verdict_name(IopVerdict v);
IopScenario builtin_s164_interop_portrayal_scenario();
InteropPortrayalReport evaluate_interop_portrayal(const IopScenario& scenario);
bool parse_interop_portrayal_ini(std::string_view text, IopScenario& out, std::string& error);
bool load_interop_portrayal_file(const std::string& path, IopScenario& out, std::string& error);
std::string format_interop_portrayal_summary(const InteropPortrayalReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`install_checks` 与 `portrayal_checks` 均为空；空/重复 `check_id`；空 `catalogue_id` / `combination_id`；非法 `version`（空或不含 `.`）或非法 `issue_date`（非严格 8 位数字 `YYYYMMDD`）；`prior_level` / `new_level` / `active_level` 越界（不在 `{0, 1, 2}`）。
2. **`CorruptCatalogueAccepted`**（§3.7.1）：`is_corrupt && observed_installed`，或拒装后 `prior_active_version` 非空但 `post_active_version != prior_active_version`（破坏了既有有效目录）。
3. **`MissingCorruptCatalogueError`**（§3.7.1）：`is_corrupt && !observed_installed && !user_error_shown`。
4. **`UpdatedCatalogueNotApplied`**（§3.7.2）：`!is_corrupt && (!observed_installed || post_active_version != version || post_active_date != issue_date)`。
5. **`MissingLevel2UserNotice`**（§3.7.3）：`active_level == 2 && !level2_notice_shown`。
6. **`InteroperabilityPortrayalMismatch`**（§3.7.3）：
   - `observed_interleaving_applied != expected_interleaving_applied`；
   - `observed_substitution_applied != expected_substitution_applied`；
   - `observed_suppression_applied != expected_suppression_applied`；
   - `active_level == 1 && observed_substitution_applied`（Level 1 严禁要素替代）。

### 3.2 冻结的三类 `Warning` 规则
1. **`CorruptCatalogueRejectedSafely`（`Warning`）**：损坏互操作目录被安全拒装、已向用户报错且既有有效目录保持不变（§3.7.1）。
2. **`Level2SubstitutionActive`（`Warning`）**：Level 2 要素替代正在运行且已按规范向用户发出提示（§3.7.3）。
3. **`CatalogueLevelTransition`（`Warning`）**：合法更新目录生效并引起互操作级别切换（`prior_level != new_level`）或抑制要素集变更（`suppressed_set_changed == true`）（§3.7.2）。

### 3.3 内置参考套件
`builtin_s164_interop_portrayal_scenario()` 覆盖 §3.7.1–§3.7.3：
- §3.7.1：损坏目录被安全拒装、向用户报错且保留 `1.0.0`；
- §3.7.2：更新目录 `2.0.0`（`20260601`）成功生效，触发 `Level 1 → Level 2` 级别切换与抑制要素集变更；
- §3.7.3：覆盖 Level 1（仅交错不替代）与 Level 2（带用户提示的要素替代），包含全部 3 组规范产品组合（`S-101/S-102/S-104`、`S-124/S-101`、`S-129/S-101`）；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 6 类 `Invalid` 负例在 `s164_interop_portrayal` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[install]`、`[portrayal]`；
- 未知节名或非法整数/布尔返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--interop-portrayal <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-interop-portrayal`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Interop Portrayal (S-164 §3.7)`；快捷键 **`Ctrl+Alt+7`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_interop_portrayal$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_INTEROP_PORTRAYAL_OUT_DIR`** 导出 4 张 `1280×800` PNG：`iop_default_off.png`、`iop_day_panel.png`、`iop_dusk_panel.png`、`iop_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_interop_portrayal` 覆盖 §3.7.1–§3.7.3 全部正例与 6 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_interop_portrayal` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **195/195 Passed**，既有 193 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
