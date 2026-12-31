# `IHO-S164-NAV-HAZARDS-BASIC` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-NAV-HAZARDS-BASIC`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 5.1 – Detection and Notification of Navigational Hazards – Basic test**（`NavigationalHazards`，lines 7871–7960）与 **Section 5.3 – Detection and Notification of Navigational Hazards – Basic test Monitoring Mode**（`NavigationalHazardsMon`，lines 8343–8393；援引 **IHO S-98 Annex C C-12.9.7** 与 **S-52 §10.5.9**）
- **基线提交**：`origin/main` = `9dd0416b827c54ab789c9845c607a7c556ff24a8`（`IHO-S164-RADAR-OVERLAY-CHART1` 正式 Closed，CI #246 `52889776342` 双绿：Ubuntu 191/191、Windows 186/186；S-164 第 4 章 100% 闭环）
- **输入 BRIEF**：`/workspace/research/iho-s164-nav-hazards-basic/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，与已闭环 §5.2/§5.4 共同达成 S-164 第 5 章 §5.1–§5.4 100% 覆盖；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `largest_scale_hazards.*`（§5.2/§5.4）、`alerts_route_check.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、航线检查几何、符号/线型绘制及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/nav_hazards_basic.hpp`
  - `src/core/nav_hazards_basic.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_nav_hazards_basic.cpp` → CTest **`s164_nav_hazards_basic`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_nav_hazards_basic.cpp` → CTest **`viewer_nav_hazards_basic`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_nav_hazards_basic$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、航线检查几何、符号/线型绘制逻辑、`largest_scale_hazards.*`、`alerts_route_check.*`、`radar_overlay_chart1.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 191 项 CTest 零回归**（Ubuntu 191 / Windows 186），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/nav_hazards_basic.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class NhbIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class NhbVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class NhbMode : std::uint8_t { RoutePlan = 1, Monitoring = 2 };
enum class NhbHazardClass : std::uint8_t { DepthDependent = 1, AlwaysHazardous = 2 };
enum class NhbPresentationAlt : std::uint8_t { Alternative1 = 1, Alternative2 = 2 };

struct NhbHazardCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // e.g. "UnderwaterRock", "Wreck", "OffshorePlatform", "Obstruction"
  NhbMode mode{NhbMode::RoutePlan};  // RoutePlan (§5.1) or Monitoring (§5.3)
  NhbHazardClass hazard_class{NhbHazardClass::DepthDependent};
  double safety_contour_m{10.0};     // >= 0
  double hazard_depth_m{8.0};        // Ignored when depth_unknown == true or AlwaysHazardous
  bool depth_unknown{false};         // DepthDependent + unknown -> conservatively hazardous + Warning
  double distance_nm{0.05};          // >= 0
  double user_threshold_nm{0.1};     // > 0 (e.g. 0.1 NM)
  bool in_lookahead_corridor{true};  // Effective when mode == Monitoring
  bool observed_indicated{true};     // Must match computed expected_indicated
  bool wholly_in_unsafe_water{false};
  bool alt2_isolated_danger_highlight{false}; // Valid only under Alternative2 && wholly_in_unsafe_water
};

struct NhbSweepStep {
  std::string step_id;               // Unique non-empty ID
  NhbMode mode{NhbMode::RoutePlan};
  double safety_contour_m{0.0};      // >= 0 (15 normative steps: 0,2,4,5,6,8,9,10,11,16,21,31,42,50,51)
  int depth_hazard_count{0};         // >= 0; must be monotonically non-decreasing with safety_contour_m
};

struct NhbScenario {
  std::string scenario_name;
  std::string dataset_id{"101AA00NAVHZ.000"};
  NhbPresentationAlt presentation_alt{NhbPresentationAlt::Alternative1};
  std::vector<NhbHazardCheck> hazard_checks;
  std::vector<NhbSweepStep> sweep_steps;
};

struct NhbValidationIssue {
  NhbIssueSeverity severity{NhbIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct NavHazardsBasicReport {
  NhbVerdict verdict{NhbVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  std::string dataset_id;
  NhbPresentationAlt presentation_alt{NhbPresentationAlt::Alternative1};
  int hazard_check_count{0};
  int route_plan_count{0};
  int monitoring_count{0};
  int sweep_step_count{0};
  int expected_indicated_count{0};
  std::vector<NhbValidationIssue> issues;
};

const char* nhb_verdict_name(NhbVerdict v);
const char* nhb_mode_name(NhbMode m);
const char* nhb_hazard_class_name(NhbHazardClass c);
const char* nhb_presentation_alt_name(NhbPresentationAlt a);
NhbScenario builtin_s164_nav_hazards_basic_scenario();
NavHazardsBasicReport evaluate_nav_hazards_basic(const NhbScenario& scenario);
bool parse_nav_hazards_basic_ini(std::string_view text, NhbScenario& out, std::string& error);
bool load_nav_hazards_basic_file(const std::string& path, NhbScenario& out, std::string& error);
std::string format_nav_hazards_basic_summary(const NavHazardsBasicReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `expected_indicated` 确定性判定
- 门限判定：`in_gate = (mode == RoutePlan) ? (distance_nm <= user_threshold_nm) : (in_lookahead_corridor && distance_nm <= user_threshold_nm)`；
- 危险判定：`is_hazard = (hazard_class == AlwaysHazardous) || depth_unknown || (hazard_depth_m <= safety_contour_m)`；
- 期望指示：`expected_indicated = in_gate && is_hazard`。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`hazard_checks` 与 `sweep_steps` 均为空；空/重复 `check_id` 或 `step_id`；空 `feature_name`；负 `safety_contour_m`、非正 `user_threshold_nm`（`<= 0`）、负 `distance_nm`、负 `depth_hazard_count` 或任意 NaN。
2. **`MissedNavigationalHazard`**（§5.1 / §5.3）：`expected_indicated && !observed_indicated`。
3. **`FalseNavigationalHazard`**（§5.1 / §5.3）：`!expected_indicated && observed_indicated`。
4. **`MonotonicityViolation`**（§5.1 / §5.3）：同一 `NhbMode` 下按 `safety_contour_m` 升序排列后，若存在更深安全等深线的 `depth_hazard_count` 小于较浅等深线（`count_deep < count_shallow`），判 `Invalid`。
5. **`Alt2HighlightOutsideUnsafeWater`**（§5.1 note）：`alt2_isolated_danger_highlight == true` 但 `presentation_alt != Alternative2` 或 `!wholly_in_unsafe_water`。

### 3.3 冻结的三类 `Warning` 规则
1. **`UnknownDepthConservativeHazard`（`Warning`）**：`hazard_class == DepthDependent && depth_unknown && in_gate`，未知水深要素保守按危险物处理（§5.1 / S-52 §10.5.9）。
2. **`Alternative2UnsafeWaterHighlight`（`Warning`）**：`presentation_alt == Alternative2 && alt2_isolated_danger_highlight && wholly_in_unsafe_water`，方案 2 不安全水域内孤立危险物高亮激活（§5.1 note）。
3. **`ZeroSafetyContourBaseline`（`Warning`）**：存在 `safety_contour_m == 0.0`（容差 `1e-6`）的基线检查或扫频步，仅干出/恒定危险物或未知水深触发（§5.1 step 1）。

### 3.4 内置参考套件
`builtin_s164_nav_hazards_basic_scenario()` 基于 `101AA00NAVHZ.000`（`0.1 NM`，`Alternative2`）覆盖 §5.1（`RoutePlan`）与 §5.3（`Monitoring`）：
- 包含 `0 m` 基线恒定危险物（干出礁/平台）、未知水深保守危险物、水深相关危险物（`8 m` vs `10 m` 安全等深线）、门限外/前瞻走廊外安全非告警项、方案 2 不安全水域内孤立危险物高亮；
- 包含规范安全等深线扫频（覆盖 `0, 2, 4, 5, 6, 8, 9, 10, 11, 16, 21, 31, 42, 50, 51 m` 的代表性单调不减序列，含 RoutePlan 与 Monitoring 两种模式）；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_nav_hazards_basic` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[hazard]`、`[sweep]`；
- 未知节名或非法枚举/布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--nav-hazards-basic <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-nav-hazards-basic`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Nav Hazards Basic (S-164 §5.1, §5.3)`；快捷键 **`Ctrl+Alt+6`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_nav_hazards_basic$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_NAV_HAZARDS_BASIC_OUT_DIR`** 导出 4 张 `1280×800` PNG：`nhb_default_off.png`、`nhb_day_panel.png`、`nhb_dusk_panel.png`、`nhb_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_nav_hazards_basic` 覆盖 §5.1 与 §5.3 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning`、15 档安全等深线扫频单调性与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_nav_hazards_basic` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **193/193 Passed**，既有 191 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
