# `IHO-S100-DUAL-FUEL` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-DUAL-FUEL`
- **规范依据**：IHO S-98 Ed 2.0.0 §18（*Dual-fuel systems*：§18.1 Display of additional information layers、§18.2 Concurrent applicability of S-52 and S-57），联动 §10.2（`NationalLanguage` 仅适用于 S-57 ENC、`PreferredLanguage` 仅适用于 S-100/S-101）
- **基线提交**：`origin/main` = `1ec80485af56ddd04cd38406f7c326b39cb337f7`（`IHO-S100-PROJECTED-DATA` 正式 Closed，CI #194 `51332736112` 双绿：Ubuntu 93/93、Windows 88/88）
- **输入 BRIEF**：`/workspace/research/iho-s100-dual-fuel/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt 依赖）：
  - `include/s100/dual_fuel.hpp`
  - `src/core/dual_fuel.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_dual_fuel.cpp` → CTest **`s100_dual_fuel`**（原生）
  - `tests/test_viewer_dual_fuel.cpp` → CTest **`viewer_dual_fuel`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_dual_fuel$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** 全局 `mm_to_px`、符号/线型绘制、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`include/s100/iso8211.hpp`、`src/core/iso8211.cpp`、`include/s100/viewing_group_filter.hpp`、`include/s100/enhanced_safety_contour.hpp`、`include/s100/water_level_adjustment.hpp`、`include/s100/context_parameters.hpp`、`include/s100/dataset_overlaps.hpp`、`include/s100/projected_data.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 93 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不实现 S-57 二进制 `.000` 解码器或 S-52 Presentation Library 渲染引擎；
- 不改造现有 S-101 Lua portrayal 管线。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/dual_fuel.hpp`）

所有符号置于 `namespace s100` 下，零 Qt 依赖：

```cpp
enum class EncBaseKind : std::uint8_t {
  S101 = 1,
  S57 = 2
};

enum class DualFuelWindowMode : std::uint8_t {
  Empty = 0,
  PureS101 = 1,
  PureS57 = 2,
  MixedDualFuel = 3
};

enum class DualFuelFunctionDomain : std::uint8_t {
  ImoCommon = 1,     // ScaleBoundary, LimitsOfData, SafetyContour, DepthZones, UpdateIdentification, Legend
  S100Exclusive = 2, // EnhancedSafetyContour, WaterLevelAdjustment, S100Interoperability, PreferredLanguage
  S57Exclusive = 3   // NationalLanguage (§10.2)
};

enum class FunctionGateStatus : std::uint8_t {
  Active = 1,
  InactiveByRequest = 2,  // Requested disabled
  Deactivated = 3,        // Forced off on S-57 per S-98 §18.2 (e.g. ESC, WLA, S100Interoperability, PreferredLanguage)
  NotApplicable = 4       // S-57-only parameter on S-101 (e.g. NationalLanguage per §10.2)
};

enum class OverlayInteractionKind : std::uint8_t {
  DisplayOnly = 1,   // Pure non-interacting overlay (e.g. S-111, S-124, S-129, or read-only S-102/S-104)
  Esc = 2,           // Requests Enhanced Safety Contour interaction
  Wla = 3            // Requests Water Level Adjustment interaction
};

enum class OverlayVerdict : std::uint8_t {
  FullInteroperability = 1,  // S-100 overlay over S-101 partition
  NonInteractingOverlay = 2, // Pure non-interacting overlay allowed over S-57 (does not modify S-57 base)
  BlockedOverS57 = 3         // ESC/WLA interaction over S-57 strictly blocked per S-98 §18.2
};

enum class ViewingGroupScope : std::uint8_t {
  SharedS57AndS100 = 1, // Unified toggle across S-57 and S-100 (e.g. 11010, 21010, 31010)
  S100Only = 2          // Applies to S-100 layers only; inactive on S-57
};

struct DualFuelPartition {
  std::string id;
  EncBaseKind base_kind{EncBaseKind::S101};
  std::string area_label;
};

struct DualFuelOverlay {
  std::string id;
  std::string product;               // normalized uppercase, e.g. "S-102", "S-104", "S-111", "S-124", "S-129"
  std::string target_partition_id;   // must match a partition id
  OverlayInteractionKind interaction{OverlayInteractionKind::DisplayOnly};
};

struct DualFuelFunctionRequest {
  std::string name;                  // canonical or case-insensitive name
  bool requested_enabled{true};
};

struct DualFuelViewingGroupRequest {
  std::string group_id;              // e.g. "11010", "21010", "31010", "27020"
  std::string label;
  ViewingGroupScope scope{ViewingGroupScope::SharedS57AndS100};
  bool enabled{true};
};

struct DualFuelScenario {
  std::string viewport_id;
  std::vector<DualFuelPartition> partitions;
  std::vector<DualFuelOverlay> overlays;
  std::vector<DualFuelFunctionRequest> functions;
  std::vector<DualFuelViewingGroupRequest> viewing_groups;
};

struct DualFuelFunctionAssessment {
  std::string function_name;
  DualFuelFunctionDomain domain{DualFuelFunctionDomain::ImoCommon};
  bool requested_enabled{true};
  FunctionGateStatus s101_status{FunctionGateStatus::NotApplicable};
  FunctionGateStatus s57_status{FunctionGateStatus::NotApplicable};
  std::string reason;
};

struct DualFuelOverlayAssessment {
  DualFuelOverlay overlay;
  EncBaseKind target_base_kind{EncBaseKind::S101};
  OverlayVerdict verdict{OverlayVerdict::FullInteroperability};
  std::string reason;
};

struct DualFuelViewingGroupAssessment {
  DualFuelViewingGroupRequest group;
  bool s100_effective_enabled{false};
  bool s57_effective_enabled{false};
  bool s57_applicable{false};
  bool synchronized{true};  // Always true for SharedS57AndS100 (s100_effective_enabled == s57_effective_enabled)
  std::string status_label; // "SHARED_SYNC" or "S100_ONLY_INACTIVE_S57"
};

struct DualFuelReport {
  std::string viewport_id;
  DualFuelWindowMode mode{DualFuelWindowMode::Empty};
  std::vector<DualFuelPartition> partitions;
  std::size_t s101_partition_count{0};
  std::size_t s57_partition_count{0};
  std::vector<DualFuelFunctionAssessment> function_assessments;
  std::vector<DualFuelOverlayAssessment> overlay_assessments;
  std::vector<DualFuelViewingGroupAssessment> viewing_group_assessments;
  std::size_t s57_deactivated_function_count{0};
  std::size_t blocked_overlay_count{0};
  std::size_t non_interacting_overlay_count{0};
  std::size_t shared_viewing_group_count{0};
  bool all_shared_viewing_groups_synced{true};
};

// Classifies canonical function names into IMO Common / S-100 Exclusive / S-57 Exclusive.
// Unknown function names default to S100Exclusive (conservative S-98 §18.2 gating over S-57).
DualFuelFunctionDomain classify_dual_fuel_function(const std::string& name);

// Evaluates S-98 §18 & §10.2 dual-fuel governance rules deterministically.
DualFuelReport evaluate_dual_fuel(const DualFuelScenario& scenario);

// Zero-dependency INI parser for [viewport], [partition], [overlay], [function], [viewing_group].
bool parse_dual_fuel_spec_text(const std::string& text,
                               DualFuelScenario* out,
                               std::string* error = nullptr);
bool load_dual_fuel_spec_file(const std::filesystem::path& path,
                              DualFuelScenario* out,
                              std::string* error = nullptr);

// Deterministic text summary for CLI --dump-dual-fuel and CTest assertions.
std::string format_dual_fuel_text(const DualFuelReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 窗口运行模式（S-98 §18.2）
- 仅有 `S-101` 分区 → `PureS101`；
- 仅有 `S-57` 分区 → `PureS57`；
- 同时存在 `S-101` 与 `S-57` 分区 → `MixedDualFuel`（并发适用：S-101 分区走 S-101/S-98，S-57 分区走 S-57/S-52）；
- 0 个分区 → `Empty`（场景文件解析要求至少 1 个 `[partition]`）。

### 3.2 功能门控与语言分域（S-98 §18.2 & §10.2）
- **IMO 通用功能（`ImoCommon`）**：`ScaleBoundary`、`LimitsOfData`、`SafetyContour`、`DepthZones`、`UpdateIdentification`、`Legend`（大小写不敏感匹配）：
  - 在存在的 `S-101` / `S-57` 分区上，若 `requested_enabled == true` 则返回 `Active`，否则 `InactiveByRequest`（无该类分区则 `NotApplicable`）。
- **S-100 专属功能（`S100Exclusive`）**：`EnhancedSafetyContour`（别名 `ESC`）、`WaterLevelAdjustment`（别名 `WLA`）、`S100Interoperability`、`PreferredLanguage`（及未识别的新增 S-100 扩展功能）：
  - 在 `S-101` 分区：若 `requested_enabled == true` 返回 `Active`，否则 `InactiveByRequest`；
  - 在 `S-57` 分区：**强制返回 `Deactivated`**（无论是否请求启用，若 `requested_enabled == true` 则计入 `s57_deactivated_function_count`），并附明确原因（ESC/WLA 写明 `S-98 §18.2: ESC/WLA prohibited over S-57`，`PreferredLanguage` 写明 `S-98 §10.2: PreferredLanguage applies to S-100/S-101 only`）。
- **S-57 专属功能（`S57Exclusive`）**：`NationalLanguage`：
  - 在 `S-57` 分区：若 `requested_enabled == true` 返回 `Active`，否则 `InactiveByRequest`；
  - 在 `S-101` 分区：返回 `NotApplicable`（原因 `S-98 §10.2: NationalLanguage applies to S-57 ENC only`）。

### 3.3 非 ENC S-100 叠加层裁决（S-98 §18.2）
- 目标分区为 `S-101` → `OverlayVerdict::FullInteroperability`（允许完整互操作，含 ESC/WLA）。
- 目标分区为 `S-57`：
  - `interaction == DisplayOnly` → `OverlayVerdict::NonInteractingOverlay`（`non_interacting_overlay_count++`，注明不改写底层 S-57）；
  - `interaction == Esc || interaction == Wla` → `OverlayVerdict::BlockedOverS57`（`blocked_overlay_count++`，注明 `S-98 §18.2: ESC/WLA interaction blocked over S-57`）。

### 3.4 联合视图组（Combined Viewing Groups，S-98 §18.2）
- `SharedS57AndS100`：单组联动，`s100_effective_enabled = group.enabled` 且 `s57_effective_enabled = group.enabled`、`s57_applicable = true`、`synchronized = true`、`status_label = "SHARED_SYNC"`；
- `S100Only`：`s100_effective_enabled = group.enabled`、`s57_effective_enabled = false`、`s57_applicable = false`、`synchronized = true`、`status_label = "S100_ONLY_INACTIVE_S57"`。

### 3.5 轻量 INI 场景语法（零外部依赖）
- 忽略空行与 `#` / `;` 注释行；支持 `[viewport]`（可选 `id`）、`[partition]`（必填 `id`、`base`=`S-101`/`S-57`，可选 `area`）、`[overlay]`（必填 `id`、`product`、`target_partition`，可选 `interaction`=`display_only`/`esc`/`wla`，默认 `display_only`）、`[function]`（必填 `name`，可选 `enabled`=`true`/`false`，默认 `true`）、`[viewing_group]`（必填 `id`、`scope`=`shared`/`s100_only`，可选 `label`、`enabled`，默认 `true`）。
- 文件缺失、未知节名、非法枚举值、`overlay.target_partition` 指向不存在的分区、或 `[partition]` 数为 0 时返回 `false` 并填充 `error`。

### 3.6 确定性文本报告（`format_dual_fuel_text`）
包含清晰分段：
1. 摘要头：`Viewport`, `Mode`, `Partitions (S-101=<A>, S-57=<B>)`, `S-57 Deactivated Functions`, `Blocked Overlays`, `Non-Interacting Overlays`, `Shared Viewing Groups Synced`；
2. `Partitions`、`Function Gating`、`Overlays`、`Combined Viewing Groups` 四张确定性明细表。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--dual-fuel-spec <file>`：加载双燃料场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-dual-fuel`：将 `format_dual_fuel_text(...)` 输出至 `stdout` 并以退码 **`0`** 退出（若 `--dual-fuel-spec` 非法仍以退码 `2` 退出）。

### 4.2 右侧默认折叠 `Dual-Fuel` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+F`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Dual-Fuel Mode & Gating Summary**：窗口模式（`MIXED_DUAL_FUEL` 等）、S-101/S-57 分区数、S-57 停用功能数、ESC/WLA 阻断数、非交互叠加层数、联合视图组同步状态；
  2. **Governance Detail Table**：紧凑表格列出功能门控、叠加层隔离与联合视图组条目（清晰标注 `ACTIVE`、`DEACTIVATED`、`BLOCKED`、`NON-INTERACT`、`SHARED`、`S100-ONLY`）。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#194 一次双绿经验）
- `Dual-Fuel` 面板及其**全部子控件**（`QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_dual_fuel`
覆盖：
1. `PureS101`、`PureS57`、`MixedDualFuel` 三种窗口模式判定；
2. IMO 通用功能（`SafetyContour`、`ScaleBoundary` 等）在 S-101 与 S-57 均 `Active`；
3. `EnhancedSafetyContour` 与 `WaterLevelAdjustment` 在 S-101 上 `Active`、在 S-57 上强制 `Deactivated`；
4. `NationalLanguage`（S-57 `Active` / S-101 `NotApplicable`）与 `PreferredLanguage`（S-101 `Active` / S-57 `Deactivated`）分域校验；
5. 非 ENC S-100 叠加层：S-101 上 `FullInteroperability`，S-57 上纯展示 `NonInteractingOverlay`、ESC/WLA 交互 `BlockedOverS57`；
6. 联合视图组：`SharedS57AndS100` 开/关在 S-57 与 S-100 严格同步，`S100Only` 在 S-57 自动标为不适用；
7. INI 合法/非法解析路径（含孤立 `target_partition` 报错）与 `format_dual_fuel_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_dual_fuel`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_dual_fuel$"`。
- CLI `--dump-dual-fuel` 退码 `0`，非法/缺失 `--dual-fuel-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_DUAL_FUEL_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `df_default_off.png`：默认折叠基线（零回归）；
  2. `df_day_panel.png`：Day 调色板展开 `Dual-Fuel` 面板；
  3. `df_dusk_panel.png`：Dusk 调色板展开 `Dual-Fuel` 面板；
  4. `df_night_panel.png`：Night 调色板展开 `Dual-Fuel` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
