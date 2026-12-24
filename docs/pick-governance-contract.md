# `IHO-S100-PICK-GOVERNANCE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-PICK-GOVERNANCE`
- **规范依据**：IHO S-98 Ed 2.0.0 §15.1（Cursor pick rules：完整名称与语言包译名、枚举名称替代数字码、数值去尾零不补零+单位、`DD-MMM-YYYY` 大写月缩写日期、活动相交绘制指令与开启视图组下的 `"no symbol"` 保留、拾取区空间对象精度属性、FC `Private` 属性过滤、信息/要素/聚合/组合关联、`interoperabilityIdentifier` 强制合并、按需 FC 描述）与 §15.3（Pick report organisation：§15.3.1 按拾取区最高优先级活动绘制指令排序、§15.3.2 Hover-Over 海员开关）
- **基线提交**：`origin/main` = `21428a1176d83f3bcaa5b994c2c652c451bd4e46`（`IHO-S100-DATA-LIMITS` 正式 Closed，CI #198 `51482628318` 双绿：Ubuntu 101/101、Windows 96/96）
- **输入 BRIEF**：`/workspace/research/iho-s100-pick-governance/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt 依赖）：
  - `include/s100/pick_governance.hpp`
  - `src/core/pick_governance.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_pick_governance.cpp` → CTest **`s100_pick_governance`**（原生）
  - `tests/test_viewer_pick_governance.cpp` → CTest **`viewer_pick_governance`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_pick_governance$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** 全局 `mm_to_px`、符号/线型绘制、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`sysdb_pick_report.*`、`host_adapter.*`、`data_limits.*`、`official_priority.*`、`language_selection.*`、`dual_fuel.*`、`projected_data.*`、`dataset_overlaps.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 101 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不改写既有 `pick.cpp` / `sysdb_pick_report.cpp` 画布点击处理，不在默认海图画布新增实时鼠标悬停弹窗。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/pick_governance.hpp`）

所有符号置于 `namespace s100` 下，零 Qt 依赖：

```cpp
enum class PickAttributeKind : std::uint8_t {
  Text = 1,
  Numeric = 2,
  ListedValue = 3,
  Date = 4
};

enum class PickAttributeVisibility : std::uint8_t {
  Unspecified = 0,  // Defaults to Public per S-98 §15.1
  Public = 1,
  Private = 2       // Excluded from Pick Report
};

enum class PickAssociationKind : std::uint8_t {
  Information = 1,
  Feature = 2,
  Aggregation = 3,
  Composition = 4
};

struct PickDrawingInstructionSpec {
  std::string id;
  bool active{true};
  bool viewing_group_on{true};
  bool intersects_pick_area{false};
  bool is_no_symbol{false};
  int display_plane_order{0};
  int drawing_priority{0};
};

struct PickAttributeSpec {
  std::string full_name;
  std::string translated_name;         // Language-pack override when non-empty
  PickAttributeKind kind{PickAttributeKind::Text};
  std::string raw_value;               // Numeric string, listed code, YYYY-MM-DD / YYYYMMDD, or text
  std::string listed_value_label;      // Human-readable enum name when kind == ListedValue
  std::string unit;                    // Optional unit of measure (e.g. "m", "kn")
  PickAttributeVisibility visibility{PickAttributeVisibility::Unspecified};
  std::string fc_description;          // Shown only when show_fc_descriptions == true
};

struct PickAssociationSpec {
  PickAssociationKind kind{PickAssociationKind::Information};
  std::string role;
  std::string target_id;
  std::string target_name;
};

struct PickFeatureSpec {
  std::string id;
  std::string product;                 // e.g. "S-101", "S-102", "S-124"
  std::string full_name;
  std::string translated_name;         // Language-pack override when non-empty
  std::string interoperability_id;     // Non-empty identical IDs MUST merge
  std::vector<PickDrawingInstructionSpec> instructions;
  std::vector<PickAttributeSpec> attributes;
  std::vector<PickAttributeSpec> spatial_attributes; // Limited to pick area
  std::vector<PickAssociationSpec> associations;
};

struct PickGovernanceConfig {
  bool show_fc_descriptions{false};
  bool hover_over_enabled{false};
};

struct PickGovernanceScenario {
  PickGovernanceConfig config;
  std::vector<PickFeatureSpec> features;
};

struct FormattedPickAttribute {
  std::string display_name;
  std::string formatted_value;
  std::string fc_description;          // Empty unless show_fc_descriptions == true
};

struct PickReportEntry {
  std::string primary_id;
  std::string interoperability_id;
  bool is_merged{false};
  bool has_no_symbol{false};
  int effective_display_plane_order{0};
  int effective_drawing_priority{0};
  std::vector<std::string> member_feature_ids;
  std::vector<std::string> member_display_names;
  std::vector<FormattedPickAttribute> attributes;
  std::vector<FormattedPickAttribute> spatial_attributes;
  std::vector<PickAssociationSpec> associations;
};

struct PickGovernanceReport {
  PickGovernanceConfig config;
  std::vector<PickReportEntry> entries; // Sorted screen top -> bottom
  std::size_t visible_feature_count{0};
  std::size_t excluded_feature_count{0};
  std::size_t merged_group_count{0};
  std::size_t stripped_private_attribute_count{0};
  bool hover_over_active{false};
  std::string hover_over_summary;       // Empty when hover_over_enabled == false
};

// Strips trailing fractional zeros/padding ("10.000000" -> "10", "12.5000" -> "12.5", "-0.0" -> "0")
// and appends optional unit ("10 m").
std::string format_pick_number(const std::string& raw_number, const std::string& unit = {});

// Formats "YYYY-MM-DD" or "YYYYMMDD" strictly as "DD-MMM-YYYY" (uppercase JAN..DEC).
// Returns std::nullopt on invalid calendar dates.
std::optional<std::string> format_pick_date(const std::string& raw_date);

// Evaluates S-98 §15.1 & §15.3 cursor pick filtering, formatting, merging, sorting & hover-over.
PickGovernanceReport evaluate_pick_governance(const PickGovernanceScenario& scenario);

// Zero-dependency UTF-8 INI loader for [config] and [feature] (with instruction/attr/spatial_attr/assoc).
bool parse_pick_governance_spec_text(const std::string& text,
                                     PickGovernanceScenario* out,
                                     std::string* error = nullptr);
bool load_pick_governance_spec_file(const std::filesystem::path& path,
                                    PickGovernanceScenario* out,
                                    std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-pick-governance & CTest.
std::string format_pick_governance_text(const PickGovernanceReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 Pick 规范格式化（S-98 §15.1）
1. **名称与语言包译名**：要素与属性显示名优先采用非空 `translated_name`，否则回退 `full_name`。
2. **枚举值名称**：`PickAttributeKind::ListedValue` 输出人类可读 `listed_value_label`（而非数字码 `raw_value`）。
3. **无补零数值 + 单位**：`format_pick_number` 去除前导 `+`、整数多余前导零、小数尾随零与孤立小数点，并将 `-0` / `-0.000` 归零为 `"0"`；若 `unit` 非空则附加 `" " + unit`（如 `"10 m"`、`"12.5 kn"`）。
4. **标准日期 `DD-MMM-YYYY`**：`format_pick_date` 接受 `YYYY-MM-DD` 与 `YYYYMMDD`，校验公历合法性（含闰年 2 月 29 日），输出 2 位补零日 + 3 位大写月缩写（`JAN`/`FEB`/`MAR`/`APR`/`MAY`/`JUN`/`JUL`/`AUG`/`SEP`/`OCT`/`NOV`/`DEC`）+ 4 位年（如 `24-DEC-2026`）；非法日期返回 `std::nullopt`。
5. **FC 可见性过滤与按需描述**：`visibility == Private` 的简单/复杂属性与空间属性均须剔除并计入 `stripped_private_attribute_count`；`Unspecified` 视为 `Public` 保留。仅当 `config.show_fc_descriptions == true` 时在结果中保留 `fc_description`。

### 3.2 活动相交指令过滤、空间/关联信息与 `interoperabilityIdentifier` 合并（S-98 §15.1）
1. **活动相交判定**：绘制指令满足 `active && viewing_group_on && intersects_pick_area` 视为有效（含 `is_no_symbol == true` 的要素，只要其视图组开启且与拾取区相交即保留）；无任何有效指令的要素剔除并计入 `excluded_feature_count`。
2. **空间对象与关联**：保留拾取区内空间对象属性（如位置精度/空间质量）及 `Information`/`Feature`/`Aggregation`/`Composition` 四类关联。
3. **`interoperabilityIdentifier` 合并**：所有通过过滤且具有相同非空 `interoperability_id` 的要素强制合并为一条 `PickReportEntry`（`is_merged = true`，计入 `merged_group_count`），汇总所有成员要素 ID、名称、公开属性、空间属性与关联，并以全组有效指令中的最高 `(display_plane_order, drawing_priority)` 作为该合并项的排序键。

### 3.3 绘制顺序排序与 Hover-Over 开关（S-98 §15.3）
1. **绘制顺序排序（§15.3.1）**：按每条 `PickReportEntry` 有效相交指令的最高 `(effective_display_plane_order, effective_drawing_priority)` 降序排列（屏幕最顶层优先），平局按 `primary_id` 升序；**未相交或非活动/关闭视图组的高优先级指令严禁影响排序**。
2. **Hover-Over 开关（§15.3.2）**：`hover_over_enabled == true` 且存在至少一条结果时，`hover_over_active = true` 且 `hover_over_summary` 输出最顶层条目的简明摘要；`hover_over_enabled == false` 时 `hover_over_active = false` 且 `hover_over_summary` 为空。

### 3.4 轻量 UTF-8 INI 场景语法（零外部依赖）
- 忽略空行与行首 `#` / `;` 注释行；
- `[config]`（可选）：`show_fc_descriptions`、`hover_over_enabled`（`true`/`false`）；
- `[feature]`（至少 1 节）：`id`、`product`、`name`、可选 `translated_name`、`interoperability_id`；可重复多行键值：
  - `instruction = <id>|<active>|<vg_on>|<intersects>|<no_symbol>|<plane_order>|<priority>`
  - `attr = <full_name>|<translated>|<kind:text|numeric|listed|date>|<raw_value>|<listed_label>|<unit>|<visibility:public|private|default>|<fc_desc>`
  - `spatial_attr = <同 attr 格式>`
  - `assoc = <kind:information|feature|aggregation|composition>|<role>|<target_id>|<target_name>`
- 缺失文件、未知节名、非法枚举/日期、缺必填字段、或无任何 `[feature]` 时返回 `false` 并填充 `error`。

### 3.5 确定性文本报告（`format_pick_governance_text`）
包含清晰分段：
1. 摘要头：`Visible Features`, `Excluded Features`, `Merged Interop Groups`, `Stripped Private Attributes`, `FC Descriptions`, `Hover-Over`, `Hover Summary`；
2. `Sorted Pick Report (Top -> Bottom)` 按屏幕绘制顺序输出各条目（含 `MERGED`/`NO_SYMBOL` 标记、排序优先级、格式化属性/日期/单位、可选 FC 描述、空间属性与关联）。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--pick-governance-spec <file>`：加载场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-pick-governance`：输出 `format_pick_governance_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--pick-governance-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Pick Governance` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+Q`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Pick Rules & Hover Summary**：可见/剔除要素计数、`interoperabilityIdentifier` 合并组计数、已过滤 `Private` 属性数、`FC Descriptions` ON/OFF、`Hover-Over` ON/OFF 与简明悬停摘要；
  2. **Sorted Pick Report Table**：按屏幕绘制顺序展示优先级（`P<plane>/<prio>`）、要素/合并组名、关键格式化值/日期/单位、关联与空间属性数及 `MERGED`/`NO-SYM` 标记，零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#198 一次双绿经验）
- `Pick Governance` 面板及其**全部子控件**（`QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_pick_governance`
覆盖：
1. 数值去尾零不补零（`10.000000 -> 10`、`12.5000 -> 12.5`、`-0.0 -> 0`）+ 单位附加；
2. 枚举值显示名称（非数字码）与语言包译名优先；
3. `DD-MMM-YYYY` 覆盖全部 12 个大写月缩写（`JAN`..`DEC`）及非法日期拒绝；
4. 活动相交指令过滤（含视图组 ON 的 `"no symbol"` 保留、视图组 OFF 剔除、未相交剔除）；
5. `Private` 属性过滤与默认 `Public` 保留；
6. 空间对象精度属性与 `Information`/`Feature`/`Aggregation`/`Composition` 四类关联；
7. `interoperabilityIdentifier` 合并与最高有效相交绘制优先级排序（验证未相交高优先级指令不影响排序）；
8. `show_fc_descriptions` 与 `hover_over_enabled` 开关；
9. INI 合法/非法解析路径与 `format_pick_governance_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_pick_governance`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_pick_governance$"`。
- CLI `--dump-pick-governance` 退码 `0`，非法/缺失 `--pick-governance-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_PICK_GOVERNANCE_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `pg_default_off.png`：默认折叠基线（零回归）；
  2. `pg_day_panel.png`：Day 调色板展开 `Pick Governance` 面板；
  3. `pg_dusk_panel.png`：Dusk 调色板展开 `Pick Governance` 面板；
  4. `pg_night_panel.png`：Night 调色板展开 `Pick Governance` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
