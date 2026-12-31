# `IHO-S164-FEATURE-INFO-PICK` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-FEATURE-INFO-PICK`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 4.4 – Feature information**（`FeatureInformation1`、`FeatureInformation2`、`FeatureInformation3`、`FeatureInformation4`，lines 6300–6420；援引 **IHO S-98 Annex C C-9.1.4** 与 **S-52 10.8.5**）
- **基线提交**：`origin/main` = `82d685cc2321f83f403e855b5ae6a8c5d5d36cb1`（`IHO-S164-SYMBOLS-REDRAW-LEGEND` 正式 Closed，CI #244 `52879007850` 双绿：Ubuntu 187/187、Windows 182/182）
- **输入 BRIEF**：`/workspace/research/iho-s164-feature-info-pick/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计与排序判定模块，与既有的 `pick_report.*`、`pick.*` 及全部已闭环模块**完全正交**；
- **严禁修改**鼠标拾取/悬停交互、既有 `pick_report.*`、符号/线型绘制、全局 `mm_to_px` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/feature_info_pick.hpp`
  - `src/core/feature_info_pick.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_feature_info_pick.cpp` → CTest **`s164_feature_info_pick`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_feature_info_pick.cpp` → CTest **`viewer_feature_info_pick`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_feature_info_pick$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、`include/s100/pick.hpp`、`src/core/pick.cpp`、`pick_report.*`、`pick_governance.*`、`symbols_redraw_legend.*`、`mode_orientation_bars.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 187 项 CTest 零回归**（Ubuntu 187 / Windows 182），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/feature_info_pick.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class FipIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class FipVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class FipGeometryKind : std::uint8_t { Point = 1, Curve = 2, Surface = 3 };

struct FipAttributeEntry {
  std::string attr_name;         // Full S-100 attribute name (non-empty)
  std::string displayed_value;   // Displayed value string (non-empty)
  bool is_enum{false};
  bool raw_enum_code_shown{false};   // true -> Invalid (RawEnumNumberDisplayed)
  bool is_numeric{false};
  bool trailing_zero_padded{false};  // e.g. "10.000000 m" -> Invalid (NumericValueZeroPadded)
  bool requires_unit{false};
  std::string unit_of_measure;       // Required non-empty when requires_unit == true
  std::string param_group;           // Optional attribute group for FeatureInformation3 filtering
};

struct FipPickItem {
  std::string item_id;               // Unique non-empty ID
  std::string feature_name;          // Full S-100 feature name (non-empty)
  FipGeometryKind geometry{FipGeometryKind::Point};
  int drawing_priority{5};           // Higher sorts first; tie -> Point < Curve < Surface
  bool layer_enabled{true};          // false -> Invalid (DisabledLayerFeatureReturned)
  bool is_meta_feature{false};       // e.g. M_SREL
  bool has_visual_symbol{true};      // Enabled non-visual meta feature -> Warning
  bool spatial_accuracy_applicable{true};
  bool has_spatial_accuracy{true};   // Quality of Position / Positional Accuracy
  bool feature_association_expected{false};
  bool has_feature_association{false};
  std::string plain_language_explanation; // Required non-empty
  std::vector<FipAttributeEntry> attributes;
};

struct FipHoverCheck {
  std::string check_id;              // Unique non-empty ID
  std::string feature_name;          // Non-empty
  bool feature_eligible{false};      // Lights, buoys/beacons, additional-info, date-dependent
  bool hover_displayed{false};
};

struct FipScenario {
  std::string scenario_name;
  bool dismiss_clears_text{true};    // false -> Invalid (PickTextNotClearedOnDismiss)
  bool hover_over_enabled{true};     // false -> Warning (HoverOverDisabled)
  std::vector<std::string> excluded_param_groups; // FeatureInformation3 user pick filters
  std::vector<FipPickItem> reported_items;        // Presentation order to validate
  std::vector<FipHoverCheck> hover_checks;
};

struct FipValidationIssue {
  FipIssueSeverity severity{FipIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct FeatureInfoPickReport {
  FipVerdict verdict{FipVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int item_count{0};
  int hover_check_count{0};
  int meta_nonvisual_count{0};
  int tie_break_pair_count{0};
  std::vector<std::string> expected_sorted_item_ids; // drawing_priority DESC, Point < Curve < Surface
  std::vector<FipValidationIssue> issues;
};

const char* fip_verdict_name(FipVerdict v);
const char* fip_geometry_name(FipGeometryKind g);
FipScenario builtin_s164_feature_info_pick_scenario();
FeatureInfoPickReport evaluate_feature_info_pick(const FipScenario& scenario);
bool parse_feature_info_pick_ini(std::string_view text, FipScenario& out, std::string& error);
bool load_feature_info_pick_file(const std::string& path, FipScenario& out, std::string& error);
std::string format_feature_info_pick_summary(const FeatureInfoPickReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：`reported_items` 与 `hover_checks` 均为空；或存在空/重复 `item_id`、`check_id`，空 `feature_name`，或属性空 `attr_name` / 空 `displayed_value`。
2. **`RawEnumNumberDisplayed`**（§4.4 `FeatureInformation1`）：`attr.is_enum && attr.raw_enum_code_shown`。
3. **`NumericValueZeroPadded`**（§4.4 `FeatureInformation1`）：`attr.is_numeric && attr.trailing_zero_padded`（如 `10.000000 m` 代替 `10 m`）。
4. **`MissingUnitOfMeasure`**（§4.4 `FeatureInformation1`）：`attr.requires_unit && attr.unit_of_measure.empty()`。
5. **`DisabledLayerFeatureReturned`**（§4.4 `FeatureInformation1`）：`!item.layer_enabled`。
6. **`MissingSpatialAccuracy`**（§4.4 `FeatureInformation1`）：`item.spatial_accuracy_applicable && !item.has_spatial_accuracy`（缺少 `Quality of Position` / `Positional Accuracy`）。
7. **`MissingFeatureAssociation`**（§4.4 `FeatureInformation1`）：`item.feature_association_expected && !item.has_feature_association`。
8. **`PickTextNotClearedOnDismiss`**（§4.4 `FeatureInformation1`）：`!scenario.dismiss_clears_text`。
9. **`MissingPlainLanguageExplanation`**（§4.4 `FeatureInformation2`）：`item.plain_language_explanation.empty()`。
10. **`PickSortOrderViolation`**（§4.4 `FeatureInformation2`）：`reported_items` 呈现顺序违反「先 `drawing_priority` 降序、同优先级严格按 `Point` < `Curve` < `Surface`」确定性规则；`expected_sorted_item_ids` 必须稳定输出规范顺序。
11. **`ExcludedParamGroupDisplayed`**（§4.4 `FeatureInformation3`）：属性 `param_group` 非空且命中 `scenario.excluded_param_groups`。
12. **`HoverOverRuleViolation`**（§4.4 `FeatureInformation4`）：`(!scenario.hover_over_enabled && hc.hover_displayed) || (scenario.hover_over_enabled && hc.hover_displayed && !hc.feature_eligible)`。

### 3.2 冻结的三类 `Warning` 规则
1. **`MetaFeatureWithoutVisualSymbol`（`Warning`）**：已启用图层中的无图形元要素（如 `M_SREL` / `Quality of Bathymetric Data`）正确进入 Pick Report（§4.4 `FeatureInformation1`）。
2. **`EqualPriorityGeometricTieBreak`（`Warning`）**：两个及以上相邻要素具有相同 `drawing_priority`，且已按 `Point → Curve → Surface` 正确决平（§4.4 `FeatureInformation2`）。
3. **`HoverOverDisabled`（`Warning`）**：可选悬停提示开关关闭（`hover_over_enabled = false`）（§4.4 `FeatureInformation4`）。

### 3.3 内置参考套件
`builtin_s164_feature_info_pick_scenario()` 覆盖 `FeatureInformation1`–`4`：
- 已按 `drawing_priority` 降序与同优先级 `Point → Curve → Surface` 排列的完整 S-100 要素（含灯标/浮标 `Point`、航道边界 `Curve`、深度区 `Surface` 及无图形元要素 `M_SREL`）；
- 具备枚举名（无原码）、无尾零填充数值 + 计量单位（如 `10 m`）、空间精度属性、要素关联与表现目录通俗说明；
- 配置 `excluded_param_groups`（验证 `FeatureInformation3`）与 `hover_over_enabled = true` 下的合格/不合格悬停检查（验证 `FeatureInformation4`）；
- 内置场景无 `Invalid`，可见 `MetaFeatureWithoutVisualSymbol` 与 `EqualPriorityGeometricTieBreak`（`HoverOverDisabled` 与全部 12 类 `Invalid` 负例在 `s164_feature_info_pick` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]`、可重复 `[item]`、`[attribute]`（归属前一个 `[item]`，若前面无 `[item]` 返回解析失败）与 `[hover]`；
- 未知节名、非法枚举/布尔/整数或孤立 `[attribute]` 返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--feature-info-pick <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-feature-info-pick`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Feature Information (S-164 §4.4)`；快捷键 **`Ctrl+Alt+4`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_feature_info_pick$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_FEATURE_INFO_PICK_OUT_DIR`** 导出 4 张 `1280×800` PNG：`fip_default_off.png`、`fip_day_panel.png`、`fip_dusk_panel.png`、`fip_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_feature_info_pick` 覆盖 §4.4 `FeatureInformation1`–`4` 全部正例与 12 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_feature_info_pick` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **189/189 Passed**，既有 187 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH` → Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
