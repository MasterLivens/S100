# `IHO-S164-DATE-DEPENDENT-DISPLAY` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-DATE-DEPENDENT-DISPLAY`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.3.3 – Date Dependent Display and Functionality**（`§3.3.3.1 DateStart/DateEnd on buoys`、`§3.3.3.2 Periodic Date Range on buoys`、`§3.3.3.3 Fixed Date Range on Traffic Separation Schemes (TSS)`，lines 3969–4296；援引 **IHO S-98 Edition 2.0.0 Annex C C-7.2.16**）
- **基线提交**：`origin/main` = `a33dbdc3670f3ea111c64a557c7cc91e826b34f0`（`IHO-S164-DISPLAY-PRIORITIES` 正式 Closed，CI #250 `52915679607` 双绿：Ubuntu 199/199、Windows 194/194）
- **输入 BRIEF**：`/workspace/research/iho-s164-date-dependent-display/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，收官 S-164 §3.3 Independent Mariner Selections 100% 闭环；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `date_dependent.*`（`IHO-S100-DATE-DEPENDENT`）、`mariner_selections.*`、`alerts_route_check.*`、`display_priorities.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/date_dependent_display.hpp`
  - `src/core/date_dependent_display.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_date_dependent_display.cpp` → CTest **`s164_date_dependent_display`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_date_dependent_display.cpp` → CTest **`viewer_date_dependent_display`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_date_dependent_display$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`date_dependent.*`、`mariner_selections.*`、`alerts_route_check.*`、`display_priorities.*`、`dual_fuel_display_pick.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 199 项 CTest 零回归**（Ubuntu 199 / Windows 194），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/date_dependent_display.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class DddIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class DddVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class DddTemporalKind : std::uint8_t { DateStartEnd = 1, PeriodicDateRange = 2, FixedDateRange = 3 };
enum class DddViewMode : std::uint8_t { CurrentDate = 1, SingleDate = 2, DateRange = 3 };

struct DddFeatureCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // e.g. "BuoyLateral", "TrafficSeparationSchemeLanePart"
  DddTemporalKind kind{DddTemporalKind::DateStartEnd};
  std::string date_start;            // YYYY-MM-DD (DateStartEnd/FixedDateRange; optional open-ended on DateStartEnd) or MM-DD (PeriodicDateRange)
  std::string date_end;              // YYYY-MM-DD (optional open-ended on DateStartEnd) or MM-DD (PeriodicDateRange, wrap-around allowed e.g. 11-01..03-31)
  DddViewMode view_mode{DddViewMode::CurrentDate};
  std::string current_date;          // YYYY-MM-DD
  std::string viewing_start;         // YYYY-MM-DD (SingleDate uses viewing_start; DateRange uses [viewing_start, viewing_end])
  std::string viewing_end;           // YYYY-MM-DD (used when view_mode == DateRange)
  bool observed_visible{true};
  bool highlight_date_dependent_on{true};
  bool observed_highlighted{true};
  bool not_real_time_notice_shown{false};
  std::string not_real_time_notice_text; // Must start with "Display Not Real Time" when non-real-time
};

struct DddRouteCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // Non-empty
  DddTemporalKind kind{DddTemporalKind::DateStartEnd};
  std::string date_start;            // YYYY-MM-DD or MM-DD
  std::string date_end;              // YYYY-MM-DD or MM-DD
  DddViewMode view_mode{DddViewMode::SingleDate};
  std::string viewing_start;         // YYYY-MM-DD
  std::string viewing_end;           // YYYY-MM-DD
  double xtd_nm{0.10};               // > 0 (e.g. 0.10 NM buoys, 0.20 NM TSS)
  bool inside_xtd_corridor{true};
  bool route_indication_raised{true};
};

struct DddScenario {
  std::string scenario_name;
  std::vector<DddFeatureCheck> feature_checks;
  std::vector<DddRouteCheck> route_checks;
};

struct DddValidationIssue {
  DddIssueSeverity severity{DddIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DateDependentDisplayReport {
  DddVerdict verdict{DddVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int feature_check_count{0};
  int route_check_count{0};
  int non_real_time_active_count{0};
  int periodic_wrap_count{0};
  int active_route_indication_count{0};
  std::vector<DddValidationIssue> issues;
};

const char* ddd_verdict_name(DddVerdict v);
const char* ddd_temporal_kind_name(DddTemporalKind k);
const char* ddd_view_mode_name(DddViewMode m);
DddScenario builtin_s164_date_dependent_display_scenario();
DateDependentDisplayReport evaluate_date_dependent_display(const DddScenario& scenario);
bool parse_date_dependent_display_ini(std::string_view text, DddScenario& out, std::string& error);
bool load_date_dependent_display_file(const std::string& path, DddScenario& out, std::string& error);
std::string format_date_dependent_display_summary(const DateDependentDisplayReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 确定性日期交集与非实时判定
- **有效日期校验**：`YYYY-MM-DD` 须为合法公历日期（含闰年校验）；`MM-DD` 须为合法月日；
- **查看窗口**：
  - `CurrentDate`：`[current_date, current_date]`（实时）；
  - `SingleDate`：`[viewing_start, viewing_start]`（当 `viewing_start != current_date` 时为非实时）；
  - `DateRange`：`[viewing_start, viewing_end]`（`viewing_end >= viewing_start`，当 `current_date < viewing_start || current_date > viewing_end` 时为非实时）。
- **要素有效性（`expected_visible`）**：
  - `DateStartEnd` / `FixedDateRange`：查看窗口与 `[date_start, date_end]`（`DateStartEnd` 允许单边为空代表无界；`FixedDateRange` 两端均必填且 `date_end >= date_start`）存在交集；
  - `PeriodicDateRange`：若 `start_md <= end_md` 则为同年度闭区间；若 `start_md > end_md`（跨年回绕，如 `11-01` 至 `03-31`）则匹配 `[start_md, 12-31] ∪ [01-01, end_md]`；查看窗口跨越任意年份时，只要其中存在一天落入周期窗口即相交。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`feature_checks` 与 `route_checks` 均为空；空/重复 `check_id`；空 `feature_name`；非法日期格式或逆序区间（`date_end < date_start`（非周期）、`viewing_end < viewing_start`）；`FixedDateRange` 或 `PeriodicDateRange` 缺起止日期；`DateStartEnd` 起止日期同为空；`xtd_nm <= 0` 或 NaN。
2. **`DateDependentVisibilityViolation`**（§3.3.3.1–§3.3.3.3）：`observed_visible != expected_visible`（有效期内漏显或有效期外越期误显）。
3. **`DateDependentHighlightViolation`**（S-98 C-7.2.16）：`expected_highlight = expected_visible && highlight_date_dependent_on`，若 `observed_highlighted != expected_highlight` 判 `Invalid`。
4. **`MissingNotRealTimeIndication`**（S-98 C-7.2.16）：当判定为非实时显示时，若 `!not_real_time_notice_shown` 或 `not_real_time_notice_text` 未以 `"Display Not Real Time"` 开头，判 `Invalid`。
5. **`DateDependentRouteCheckViolation`**（`DateDependentFeatures4` / `PeriodicDateRange4` / `FixedDateRange4`）：`expected_route_indication = feature_active_in_view && inside_xtd_corridor`，若 `route_indication_raised != expected_route_indication` 判 `Invalid`。

### 3.3 冻结的三类 `Warning` 规则
1. **`DisplayNotRealTimeActive`（`Warning`）**：用户调整查看日期/区间且不包含 `current_date`，ECDIS 正确展示以 `"Display Not Real Time"` 开头的永久提示（S-98 C-7.2.16）。
2. **`PeriodicYearWrapActive`（`Warning`）**：年度周期性区间采用跨年回绕窗口（`start_md > end_md`，如 `11-01..03-31`）并正确完成交集判定（§3.3.3.2）。
3. **`RouteCheckDateDependentAlert`（`Warning`）**：航线 XTD 走廊内存在生效时效性要素且正确触发航线检查指示（§3.3.3.1–§3.3.3.3 `4`）。

### 3.4 内置参考套件
`builtin_s164_date_dependent_display_scenario()` 覆盖 §3.3.3.1–§3.3.3.3 与航线检查：
- `DateStartEnd`（浮标，当前日不可见、指定单日 `2022-02-18` 可见且带 `"Display Not Real Time"` 永久提示与高亮）；
- `PeriodicDateRange`（浮标，跨年回绕 `11-01..03-31` 在指定单日/日期区间正确匹配）；
- `FixedDateRange`（TSS，`2023-11-01..2023-12-01` 区间内可见且高亮）；
- 航线检查记录（浮标 `XTD = 0.10 NM` 与 TSS `XTD = 0.20 NM` 走廊内生效告警 + 区间外无误报）；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_date_dependent_display` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[feature]`、`[route]`；
- 未知节名或非法枚举/布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--date-dependent-display <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-date-dependent-display`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Date Dependent Display (S-164 §3.3.3)`；快捷键 **`Ctrl+Alt+0`**（已核查为 `Ctrl+Alt+0..9` 最后一个空闲位）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_date_dependent_display$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_DATE_DEPENDENT_DISPLAY_OUT_DIR`** 导出 4 张 `1280×800` PNG：`ddd_default_off.png`、`ddd_day_panel.png`、`ddd_dusk_panel.png`、`ddd_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_date_dependent_display` 覆盖 §3.3.3.1–§3.3.3.3 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_date_dependent_display` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **201/201 Passed**，既有 199 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
