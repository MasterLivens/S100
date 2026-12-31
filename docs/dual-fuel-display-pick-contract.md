# `IHO-S164-DUAL-FUEL-DISPLAY-PICK` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-DUAL-FUEL-DISPLAY-PICK`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 9.4.1 – Dual Fuel Mode Display**（`DualFuelDisplay`，lines 9183–9222；援引 **IHO S-98 Annex C C-18.1**）与 **Section 9.5.1 – Dual Fuel feature information**（`DualFuelFeatureInformation`，lines 9234–9267；援引 **IHO S-100 Part 9 / S-98 C-18.3**）
- **基线提交**：`origin/main` = `d96705acb19a2fd7ec9cd1a8b68b074697ec1686`（`IHO-S164-INTEROP-PORTRAYAL` 正式 Closed，CI #248 `52904050450` 双绿：Ubuntu 195/195、Windows 190/190）
- **输入 BRIEF**：`/workspace/research/iho-s164-dual-fuel-display-pick/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，与已闭环 `IHO-S164-DUAL-FUEL-TESTING` 共同达成 S-164 第 9 章 §9.3–§9.8 100% 覆盖；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `dual_fuel.*`、`dual_fuel_testing.*`、`feature_info_pick.*`、`interop_portrayal.*` 及全部已闭环模块**完全正交**；
- **严禁修改**实际 S-57 `.000` 画布渲染、符号/线型绘制、全局 `mm_to_px` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/dual_fuel_display_pick.hpp`
  - `src/core/dual_fuel_display_pick.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_dual_fuel_display_pick.cpp` → CTest **`s164_dual_fuel_display_pick`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_dual_fuel_display_pick.cpp` → CTest **`viewer_dual_fuel_display_pick`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_dual_fuel_display_pick$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/S-57 画布绘制逻辑、`dual_fuel.*`、`dual_fuel_testing.*`、`feature_info_pick.*`、`interop_portrayal.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 195 项 CTest 零回归**（Ubuntu 195 / Windows 190），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/dual_fuel_display_pick.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class DfdIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class DfdVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class DfdDataFormat : std::uint8_t { S101 = 1, S57 = 2 };

struct DfdDisplayCheck {
  std::string check_id;              // Unique non-empty ID
  int display_scale_den{45000};      // > 0 (e.g. 45000 or 22000)
  double center_lat_deg{60.9963};    // [-90, 90]
  double center_lon_deg{-32.4806};   // [-180, 180]
  bool s101_portrayed{true};
  bool s57_portrayed{false};
  bool older_format_notice_shown{false}; // Required true when s57_portrayed == true
  bool format_boundary_shown{false};     // Required true when s101_portrayed && s57_portrayed
  bool s100_overlays_on_s101{false};     // S-102/S-104/S-124 overlays over S-101 side
  bool s100_overlays_on_s57{false};      // true -> Invalid (S100OverlayOnS57Violation)
  std::string active_overlays;           // e.g. "S-102,S-104,S-124"
};

struct DfdPickEntry {
  DfdDataFormat format{DfdDataFormat::S101};
  std::string feature_class;         // e.g. "DRGARE", "DredgedArea"
  std::string source_cell;           // e.g. "GB5X01NW.000", "101AA00X01NW.000"
  bool provenance_shown{true};       // Must explicitly show format & cell attribution
};

struct DfdPickCheck {
  std::string check_id;              // Unique non-empty ID
  int display_scale_den{45000};      // > 0
  double pick_lat_deg{60.9277};      // [-90, 90]
  double pick_lon_deg{-32.4966};     // [-180, 180]
  bool unified_display{true};        // false -> Invalid (DualFuelPickNotUnified)
  bool expect_both_formats{true};    // Requires both S57 and S101 entries present
  std::vector<DfdPickEntry> entries;
};

struct DfdScenario {
  std::string scenario_name;
  std::vector<DfdDisplayCheck> display_checks;
  std::vector<DfdPickCheck> pick_checks;
};

struct DfdValidationIssue {
  DfdIssueSeverity severity{DfdIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct DualFuelDisplayPickReport {
  DfdVerdict verdict{DfdVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int display_check_count{0};
  int pick_check_count{0};
  int side_by_side_count{0};
  int unified_mixed_pick_count{0};
  std::vector<DfdValidationIssue> issues;
};

const char* dfd_verdict_name(DfdVerdict v);
const char* dfd_format_name(DfdDataFormat f);
DfdScenario builtin_s164_dual_fuel_display_pick_scenario();
DualFuelDisplayPickReport evaluate_dual_fuel_display_pick(const DfdScenario& scenario);
bool parse_dual_fuel_display_pick_ini(std::string_view text, DfdScenario& out, std::string& error);
bool load_dual_fuel_display_pick_file(const std::string& path, DfdScenario& out, std::string& error);
std::string format_dual_fuel_display_pick_summary(const DualFuelDisplayPickReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`display_checks` 与 `pick_checks` 均为空；空/重复 `check_id`；非正 `display_scale_den`；越界或 NaN 经纬度（`|lat| > 90` 或 `|lon| > 180`）；`DfdPickEntry` 空 `feature_class` 或空 `source_cell`。
2. **`MissingOlderFormatNotice`**（§9.4.1）：`s57_portrayed && !older_format_notice_shown`。
3. **`MissingDualFuelBoundary`**（§9.4.1）：`s101_portrayed && s57_portrayed && !format_boundary_shown`。
4. **`S100OverlayOnS57Violation`**（§9.4.1）：`s100_overlays_on_s57 == true`（S-102/S-104/S-124 叠加严禁作用于纯 S-57 区）。
5. **`DualFuelPickNotUnified`**（§9.5.1）：`!unified_display`。
6. **`MissingDualFuelSourceFormat`**（§9.5.1）：`expect_both_formats == true` 时，`entries` 缺失 `S57` 或缺失 `S101` 来源要素。
7. **`MissingSourceProvenance`**（§9.5.1）：任一 `DfdPickEntry` 的 `provenance_shown == false` 或 `source_cell` 为空。

### 3.2 冻结的三类 `Warning` 规则
1. **`OlderFormatDataDisplayed`（`Warning`）**：并排双燃料显示期间正确激活旧格式（S-57）常驻提示（§9.4.1）。
2. **`SideBySideOverlaysOnS101Only`（`Warning`）**：并排显示时 S-102/S-104/S-124 叠加仅作用于 S-101 侧、S-57 侧保持未调和（§9.4.1）。
3. **`MixedFormatPickUnified`（`Warning`）**：单次光标查询在统一 Pick Report 中同时合并返回 S-57（如 `DRGARE`）与 S-101（如 `DredgedArea`）要素（§9.5.1）。

### 3.3 内置参考套件
`builtin_s164_dual_fuel_display_pick_scenario()` 覆盖 §9.4.1 与 §9.5.1：
- `DualFuelDisplay`：`1:45,000` 纯 S-101（`101AA00X0000.000`，无需旧格式提示/分界线）与 `1:22,000`（`60.9963, -32.4806`）S-101/S-57 并排显示（开启常驻旧格式提示、绘制格式分界线，且 `S-102,S-104,S-124` 叠加仅作用于 S-101 侧）；
- `DualFuelFeatureInformation`：`1:45,000`（`60.9277, -32.4966`）统一 Pick Report 同时返回 S-57 `DRGARE`（`GB5X01NW.000`）与 S-101 `DredgedArea`（`101AA00X01NW.000`），出处完整；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 7 类 `Invalid` 负例在 `s164_dual_fuel_display_pick` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]`、可重复 `[display]`、`[pick]` 与 `[pick_entry]`（归属前一个 `[pick]`，孤立 `[pick_entry]` 返回解析失败）；
- 未知节名或非法枚举/布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--dual-fuel-display-pick <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-dual-fuel-display-pick`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Dual Fuel Display & Pick (S-164 §9.4–§9.5)`；快捷键 **`Ctrl+Alt+8`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_dual_fuel_display_pick$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_DUAL_FUEL_DISPLAY_PICK_OUT_DIR`** 导出 4 张 `1280×800` PNG：`dfd_default_off.png`、`dfd_day_panel.png`、`dfd_dusk_panel.png`、`dfd_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_dual_fuel_display_pick` 覆盖 §9.4.1 与 §9.5.1 全部正例与 7 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_dual_fuel_display_pick` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **197/197 Passed**，既有 195 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
