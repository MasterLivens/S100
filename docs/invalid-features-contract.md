# `IHO-S164-INVALID-FEATURES` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-INVALID-FEATURES`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.2 — *Invalid features***（`§3.2.1` `InvalidFeaturesA`/`InvalidFeaturesB` 未知要素 `SY(QUESMRK1)` 降级显示、`§3.2.2` `InvalidFeaturesPickA`–`D` Pick Report 显示与选中/取消生命周期；援引 **IHO S-98 C-12.6.2**）
- **基线提交**：`origin/main` = `484715ab6a9313e88ecac765d9f8f3a54729f487`（`IHO-S164-GEODETIC-ACCURACY` 正式 Closed，CI #228 `52683415957` 双绿：Ubuntu 159/159、Windows 154/154）
- **输入 BRIEF**：`/workspace/research/iho-s164-invalid-features/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `feature_catalogue.*`/`portrayal_engine.*`/`pick.*`/`pick_governance.*` 覆盖官方 S-101 要素目录、Lua 图示执行与拾取引擎；
- 本刀作为完全独立的正交模块落地 **IHO S-164 §3.2 未知/非法要素容错降级（`SY(QUESMRK1)`）与 Pick Report 生命周期校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不改官方 S-101 XML/Lua 图示规则，不改主海图画布符号绘制）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/invalid_features.hpp`
  - `src/core/invalid_features.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_invalid_features.cpp` → CTest **`s164_invalid_features`**（原生）
  - `tests/test_viewer_invalid_features.cpp` → CTest **`viewer_invalid_features`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_invalid_features$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `geodetic_accuracy.*`、`harmonised_portrayal.*`、`feature_catalogue.*`、`portrayal_engine.*`、`pick.*`、`pick_governance.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 159 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/invalid_features.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
inline constexpr const char* kQuesmrk1Symbol = "SY(QUESMRK1)";

enum class IfIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class IfVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class IfGeometryType : std::uint8_t {
  Point = 1,
  Line = 2,
  Area = 3
};

enum class IfFallbackMode : std::uint8_t {
  Normal = 1,
  BasePlusQuesmrk1 = 2,
  Quesmrk1Only = 3
};

// Known Feature Catalogue entry used to evaluate dataset features
struct IfFeatureSchema {
  std::string feature_code;
  std::vector<std::string> known_attributes;
  std::vector<std::string> mandatory_attributes; // Missing/empty triggers BasePlusQuesmrk1
};

struct IfAttributeEntry {
  std::string code;
  bool has_value{true};
  std::string value; // Empty when has_value == false -> reported as "has no value"
};

struct IfDatasetFeature {
  std::string feature_id;     // Required non-empty, unique
  std::string feature_code;   // Empty or not in schemas -> unrecognised
  IfGeometryType geometry_type{IfGeometryType::Point};
  double lat_deg{0.0};        // [-90.0, 90.0]
  double lon_deg{0.0};        // [-180.0, 180.0]
  std::vector<IfAttributeEntry> attributes;
  bool selected{false};       // Selection-gated Pick Report visibility (§3.2.2)

  // Conformance audit flags (default false; true models non-compliant runtime defects)
  bool dropped_by_renderer{false};
  bool omits_quesmrk1_fallback{false};
  bool pick_shown_while_unselected{false};
  bool pick_retained_after_deselect{false};
};

struct IfDataset {
  std::string dataset_name;
  std::vector<IfFeatureSchema> schemas;
  std::vector<IfDatasetFeature> features;
};

struct IfPickReportEntry {
  bool visible{false};
  std::string display_class; // "unknown feature" when unrecognised with 0 attrs
  double lat_deg{0.0};
  double lon_deg{0.0};
  std::vector<std::string> known_attribute_lines;
  std::vector<std::string> unknown_attribute_lines;
  std::vector<std::string> missing_mandatory_lines;
};

struct IfFeatureEvaluation {
  std::string feature_id;
  std::string feature_code;
  IfGeometryType geometry_type{IfGeometryType::Point};
  bool recognised{false};
  IfFallbackMode fallback_mode{IfFallbackMode::Normal};
  std::string fallback_symbol; // "" or "SY(QUESMRK1)"
  int known_attr_count{0};
  int unknown_attr_count{0};
  int missing_mandatory_count{0};
  IfPickReportEntry pick_report;
};

struct IfValidationIssue {
  IfIssueSeverity severity{IfIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct InvalidFeaturesReport {
  IfVerdict verdict{IfVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  int total_features{0};
  int unrecognised_count{0};
  int quesmrk1_fallback_count{0};
  int unknown_attr_feature_count{0};
  int selected_pick_count{0};
  std::string dataset_name;
  std::vector<IfFeatureEvaluation> evaluations;
  std::vector<IfValidationIssue> issues;
};

const char* if_verdict_name(IfVerdict v);
const char* if_geometry_type_name(IfGeometryType g);
const char* if_fallback_mode_name(IfFallbackMode m);

IfDataset builtin_s164_invalid_features_dataset();
InvalidFeaturesReport evaluate_invalid_features(const IfDataset& dataset);
bool parse_invalid_features_ini(std::string_view text, IfDataset& out, std::string& error);
bool load_invalid_features_file(const std::string& path, IfDataset& out, std::string& error);
std::string format_invalid_features_summary(const InvalidFeaturesReport& report);
```

---

## 3. 确定性降级、Pick Report 与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 降级与 Pick Report 规则（`§3.2.1`–`§3.2.2`, S-98 C-12.6.2）
1. **未知要素类（点/线/面）**：`recognised = false` → `fallback_mode = Quesmrk1Only`，`fallback_symbol = "SY(QUESMRK1)"`（绝不丢弃）；
   - `selected == true` 时生成 Pick Report：若无属性（`InvalidFeaturesPickB`），`display_class = "unknown feature"`，仅含位置；若带属性（`InvalidFeaturesPickA`），保留全部附带属性至 `unknown_attribute_lines`（空值标注 `has no value`）。
2. **已知要素类缺失必选/特殊表现属性（`InvalidFeaturesPickD`）**：任一 `mandatory_attributes` 缺失或对应属性 `has_value == false` / `value.empty()` → `fallback_mode = BasePlusQuesmrk1`，`fallback_symbol = "SY(QUESMRK1)"`，并在 Pick Report 的 `missing_mandatory_lines` 中显式记录 `<attr> has no value`。
3. **已知要素类携带未知属性（`InvalidFeaturesPickC`）**：未知属性**必须完整保留**于 `unknown_attribute_lines`，不得静默丢弃；已知属性保留于 `known_attribute_lines`（空值显式标注 `has no value`）。
4. **Pick Report 生命周期**：`pick_report.visible` 仅在 `selected == true && !dropped_by_renderer` 时为 `true`；取消选中（`selected == false`）时 `visible == false` 且内容清空。

### 3.2 `Invalid` 硬性规则
1. **`InvalidDataset`**：`features` 为空、`feature_id` 为空或重复。
2. **`InvalidCoordinates`**：`lat_deg` ∉ `[-90, 90]`、`lon_deg` ∉ `[-180, 180]` 或为 NaN/Inf。
3. **`DroppedInvalidFeature`**：`dropped_by_renderer == true`（违反 S-164 §3.2 不得丢弃非法/未知要素要求）。
4. **`MissingQuesmrk1Fallback`**：`fallback_mode != Normal` 但 `omits_quesmrk1_fallback == true`。
5. **`PickLifecycleViolation`**：`(!selected && pick_shown_while_unselected)` 或 `pick_retained_after_deselect == true`。

### 3.3 冻结的三类 `Warning` 规则
1. **`UnrecognisedFeatureFallback`（`Warning`）**：未知要素类已安全降级为 `SY(QUESMRK1)`。
2. **`UnknownAttributePreserved`（`Warning`）**：已知要素携带未知属性并已完整保留于 Pick Report。
3. **`MissingMandatoryAttributeQuesmrk1`（`Warning`）**：已知要素缺失必选/特殊表现属性值，已叠加 `SY(QUESMRK1)` 并在 Pick Report 标注 `has no value`。

### 3.4 内置参考套件 `builtin_s164_invalid_features_dataset()`
内置涵盖 S-164 §3.2 全部 5 组代表用例：`InvalidFeaturesA`（未知点/线/面要素）、`InvalidFeaturesPickA`（带 `Orientation`/`Information` 的未知要素）、`InvalidFeaturesPickB`（零属性未知要素）、`InvalidFeaturesPickC`（`Wreck`/`Obstruction`/`RestrictedArea` 携带未知属性）与 `InvalidFeaturesPickD`（`Beacon` 缺失 `beaconShape`），校验总判为 `Warning`（`invalid_count == 0`，`warning_count > 0`）。

---

## 4. UTF-8 INI 配置格式（`parse_invalid_features_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[dataset]`（`name`）、可重复 `[schema]`（`feature_code`、`known_attributes`、`mandatory_attributes`，逗号分隔）与可重复 `[feature]`（`id`、`feature_code`、`geometry` = `Point`/`Line`/`Area`、`lat`、`lon`、`selected`、多行 `attr = <code>|<value>` 或 `attr = <code>|<NO_VALUE>`，以及可选审计布尔键 `dropped_by_renderer`/`omits_quesmrk1_fallback`/`pick_shown_while_unselected`/`pick_retained_after_deselect`）；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--invalid-features <path>`：加载并评估指定 UTF-8 INI 数据集；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-invalid-features`：输出 `format_invalid_features_summary` 至 `stdout` 并退出 `0`（未传 `--invalid-features` 时默认评估内置 S-164 §3.2 参考套件；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Invalid Features (S-164 §3.2)`；
  - 快捷键：**`Ctrl+Alt+Q`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_invalid_features` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口同步放开 `-R "^viewer_invalid_features$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_INVALID_FEATURES_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `if_default_off.png`（默认折叠态，顶栏零增宽）
    2. `if_day_panel.png`（Day 配色展开面板）
    3. `if_dusk_panel.png`（Dusk 配色展开面板）
    4. `if_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_invalid_features` 覆盖点/线/面未知要素 `SY(QUESMRK1)`、缺失必选属性 `BasePlusQuesmrk1` + `has no value`、未知属性保留、Pick Report 选中/取消生命周期、内置 `InvalidFeaturesA` + `InvalidFeaturesPickA`–`D` 套件、全部 `Invalid`/`Warning` 规则与 INI 解析/导出；
2. 离屏 `viewer_invalid_features` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **161/161 Passed（0 失败）**，既有 159 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
