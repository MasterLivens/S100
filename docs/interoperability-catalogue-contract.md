# `IHO-S100-INTEROP-CATALOGUE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-INTEROP-CATALOGUE`
- **规范依据**：
  - **IHO S-100 Ed 5.2.0（June 2024）Part 16 — *Interoperability Catalogue Model***（§16-4.1–§16-4.4 & Figure 16-1：Predefined Product Combination (PDC) 精确匹配与平局裁决、Level 0 直通、非目录产品强制直通、Level 1 Display Plane 交错与优先级重排、Level 2 要素类抑制与条件实例抑制、Level 3/4 跨产品混合要素生成 `HybridFeature`）
  - **IHO S-98 Ed 2.0.0（March 2025）§8 — *Interoperability*** 与 **§9.2.2 *Radar priority***（Display Plane 正/负 `order` 相对雷达图层的上下层级语义：`order < 0` 位于雷达下，`order > 0` 位于雷达上）
- **基线提交**：`origin/main` = `da0a899c1b26267f075946e36badff8f4f4c9115`（`IHO-S100-DATASET-UPDATING` 正式 Closed，CI #208 `51528761980` 双绿：Ubuntu 119/119、Windows 114/114）
- **输入 BRIEF**：`/workspace/research/iho-s100-interoperability-catalogue/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/interoperability_catalogue.hpp`
  - `src/core/interoperability_catalogue.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析必须沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁引入深层 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_interoperability_catalogue.cpp` → CTest **`s100_interoperability_catalogue`**（原生）
  - `tests/test_viewer_interoperability_catalogue.cpp` → CTest **`viewer_interoperability_catalogue`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_interoperability_catalogue$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`sysdb_overlays.*`、`portrayal_engine.*`、`drawing_instructions.*`、`draw_order.*`、`alerts.*`、`pick.*`、`pick_governance.*`、`data_limits.*`、`official_priority.*`、`language_selection.*`、`dual_fuel.*`、`projected_data.*`、`dataset_overlaps.*`、`context_parameters.*`、`catalogue_registry.*`、`tidal_stream_panel.*`、`support_files.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 119 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/interoperability_catalogue.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class IcSpatialPrimitive : std::uint8_t {
  Any = 0,
  Point = 1,
  Curve = 2,
  Surface = 3
};

enum class IcFeatureDisposition : std::uint8_t {
  PassedThrough = 1,       // Level 0, non-declared product, or fallback pass-through
  Interleaved = 2,         // Level 1+: plane/priority reassigned
  SuppressedByClass = 3,   // Level 2+: feature class suppression
  SuppressedByInstance = 4,// Level 2+: conditional feature instance suppression
  ConsumedByHybrid = 5,    // Level 3+: consumed by hybrid rule (consume_sources == true)
  EmittedHybrid = 6        // Level 3+: newly emitted hybrid feature
};

enum class IcSelectionStatus : std::uint8_t {
  DisabledLevel0 = 1,
  MatchedSinglePdc = 2,
  MatchedByTieBreak = 3,
  TieBreakRequired = 4,
  NoMatchingPdc = 5
};

enum class IcVerdict : std::uint8_t {
  Pass = 1,
  TieBreakNeeded = 2,
  FallbackPassThrough = 3
};

struct IcDisplayPlane {
  std::string plane_id;
  std::string name;
  int order{0};            // < 0 below radar, > 0 above radar (S-98 §9.2.2)
  std::string description;
};

struct IcPlaneRule {
  std::string rule_id;
  std::string product_spec;
  std::string feature_code;
  std::string target_plane_id;
  int revised_priority{0};
};

struct IcClassSuppressionRule {
  std::string rule_id;
  int min_level{2};
  std::string trigger_product;
  std::string trigger_feature_code;
  std::string suppressed_product;
  std::string suppressed_feature_code;
  std::string reason;
};

struct IcInstanceSuppressionRule {
  std::string rule_id;
  int min_level{2};
  std::string trigger_product;
  std::string trigger_feature_code;
  std::string suppressed_product;
  std::string suppressed_feature_code;
  IcSpatialPrimitive spatial_primitive{IcSpatialPrimitive::Any};
  std::string attribute_name;
  std::vector<std::string> attribute_values;
  std::string reason;
};

struct IcHybridRule {
  std::string rule_id;
  int min_level{3};
  std::vector<std::string> source_products;      // >= 2 distinct products
  std::vector<std::string> source_feature_codes; // 1-to-1 with source_products
  std::string hybrid_feature_code;
  std::string hybrid_fc_ref;
  std::string hybrid_pc_ref;
  std::string target_plane_id;
  int revised_priority{0};
  bool consume_sources{true};
  std::vector<std::pair<std::string, std::string>> derived_attributes;
};

struct IcPredefinedCombination {
  std::string pdc_id;
  std::string name;
  std::string description;
  std::string use_conditions;
  int interoperability_level{1}; // 1..4
  std::vector<std::string> products;
  std::vector<std::string> plane_rule_ids;
  std::vector<std::string> class_suppression_ids;
  std::vector<std::string> instance_suppression_ids;
  std::vector<std::string> hybrid_rule_ids;
};

struct IcInputFeature {
  std::string feature_id;
  std::string product_spec;
  std::string feature_code;
  IcSpatialPrimitive spatial_primitive{IcSpatialPrimitive::Any};
  std::string original_plane_id;
  int original_plane_order{0};
  int original_priority{0};
  std::vector<std::pair<std::string, std::string>> attributes;
};

struct IcOutputFeature {
  std::string feature_id;
  std::string product_spec;
  std::string feature_code;
  IcSpatialPrimitive spatial_primitive{IcSpatialPrimitive::Any};
  std::string plane_id;
  int plane_order{0};
  bool above_radar{false}; // true iff plane_order > 0
  int drawing_priority{0};
  IcFeatureDisposition disposition{IcFeatureDisposition::PassedThrough};
  std::string applied_rule_id;
  std::string hybrid_fc_ref;
  std::string hybrid_pc_ref;
  std::vector<std::pair<std::string, std::string>> derived_attributes;
};

struct InteroperabilitySpec {
  std::string catalogue_id;
  std::string catalogue_edition;
  int requested_level{0}; // 0..4
  std::string selected_pdc_id;
  bool radar_overlay_on{false};
  std::vector<std::string> loaded_products;
  std::vector<std::string> declared_products;
  std::vector<IcDisplayPlane> display_planes;
  std::vector<IcPlaneRule> plane_rules;
  std::vector<IcClassSuppressionRule> class_suppression_rules;
  std::vector<IcInstanceSuppressionRule> instance_suppression_rules;
  std::vector<IcHybridRule> hybrid_rules;
  std::vector<IcPredefinedCombination> combinations;
  std::vector<IcInputFeature> input_features;
};

struct InteroperabilityReport {
  std::string catalogue_id;
  std::string catalogue_edition;
  IcVerdict verdict{IcVerdict::Pass};
  IcSelectionStatus selection_status{IcSelectionStatus::DisabledLevel0};
  int requested_level{0};
  int effective_level{0};
  std::string active_pdc_id;
  std::vector<std::string> candidate_pdc_ids;
  bool radar_overlay_on{false};
  std::size_t total_input_features{0};
  std::size_t emitted_count{0};
  std::size_t passed_through_count{0};
  std::size_t interleaved_count{0};
  std::size_t suppressed_class_count{0};
  std::size_t suppressed_instance_count{0};
  std::size_t hybrid_emitted_count{0};
  std::size_t consumed_by_hybrid_count{0};
  std::vector<IcOutputFeature> output_features;     // Sorted by (plane_order, drawing_priority, feature_id)
  std::vector<IcOutputFeature> suppressed_features; // SuppressedByClass / SuppressedByInstance / ConsumedByHybrid
};

InteroperabilityReport evaluate_interoperability(const InteroperabilitySpec& spec);

bool parse_interoperability_ini(std::string_view text,
                                InteroperabilitySpec* out,
                                std::string* error = nullptr);
bool load_interoperability_spec(const std::filesystem::path& path,
                                InteroperabilitySpec* out,
                                std::string* error = nullptr);

std::string format_interoperability_text(const InteroperabilityReport& report);
```

---

## 3. 冻结的确定性语义与核心规则（MUST）

### 3.1 Level 0 直通与非目录产品强制直通（§16-4.3）
- `requested_level == 0`：立即返回 `selection_status = DisabledLevel0`、`verdict = Pass`、`effective_level = 0`，全部输入要素以 `PassedThrough` 输出并保留原 `plane_id`/`plane_order`/`drawing_priority`（`above_radar = (plane_order > 0)`）。
- `feature.product_spec` 不在 `declared_products` 中：无论当前处于 Level 1–4 且是否激活 PDC，该要素**严禁被重排、抑制或混合消费**，强制 `PassedThrough`。

### 3.2 PDC 精确集合匹配与最高可用层级语义（§16-4.2 Figure 16-1）
- 将 `loaded_products` 与各 PDC 的 `products` 分别去重并字典序排序，筛选同时满足：
  1. 规范化产品集合**完全相等**；
  2. `pdc.interoperability_level <= requested_level`。
- 若无满足条件 PDC → `NoMatchingPdc` / `FallbackPassThrough`（`effective_level = 0`，全部要素安全 `PassedThrough`）。
- 若存在满足条件 PDC，取其中的**最高可用层级** `max_level = max(pdc.interoperability_level)`，仅保留 `interoperability_level == max_level` 的 PDC 作为最终候选集 `candidate_pdc_ids`（按 `pdc_id` 字典序排列）：
  - 候选数 `== 1` → `MatchedSinglePdc` / `Pass`，`effective_level = max_level`；
  - 候选数 `> 1` 且 `selected_pdc_id` 命中候选之一 → `MatchedByTieBreak` / `Pass`，`effective_level = max_level`；
  - 候选数 `> 1` 且未提供有效 `selected_pdc_id` → `TieBreakRequired` / `TieBreakNeeded`（`effective_level = 0`，要素暂按安全 `PassedThrough` 输出，同时完整列出 `candidate_pdc_ids`）。

### 3.3 Level 1–4 分级变换与输出流确定性排序
- **Level 1（`effective_level >= 1`）**：按激活 PDC 引用的 `plane_rule_ids` 对匹配 `(product_spec, feature_code)` 的已声明产品要素改写 `plane_id`、`plane_order`（取对应 `IcDisplayPlane.order`）、`above_radar = (plane_order > 0)` 与 `drawing_priority = revised_priority`，标记 `Interleaved`。
- **Level 2（`effective_level >= 2`）**：
  - `class_suppression_ids`：当输入流中存在 `(trigger_product, trigger_feature_code)` 实例且 `effective_level >= rule.min_level` 时，抑制 `(suppressed_product, suppressed_feature_code)` 全部实例，置 `SuppressedByClass` 并转入 `suppressed_features`；
  - `instance_suppression_ids`：当触发条件成立且 `effective_level >= rule.min_level` 时，仅抑制同时满足空间原语（`rule.spatial_primitive == Any || feature.spatial_primitive == rule.spatial_primitive`）且 `feature.attributes` 中 `attribute_name` 的值命中 `attribute_values` 任一项的实例，置 `SuppressedByInstance` 并转入 `suppressed_features`；不满足条件之实例保留输出。
- **Level 3/4（`effective_level >= 3`）**：对激活 PDC 引用的 `hybrid_rule_ids`，当 `effective_level >= rule.min_level` 且所有 `source_products[i] / source_feature_codes[i]` 在当前未被抑制的要素中均存在匹配实例时：
  - 生成新的 `EmittedHybrid` 输出要素（带确定性 `feature_id` 如 `"HYB:" + rule.rule_id`、`hybrid_fc_ref`、`hybrid_pc_ref`、`derived_attributes`、目标显示平面与 `revised_priority`）；
  - 若 `consume_sources == true`，将参与组合的源要素标记为 `ConsumedByHybrid` 并转入 `suppressed_features`；若 `false`，保留源要素在 `output_features`。
- **确定性排序**：`output_features` 严格按 `(plane_order ASC, drawing_priority ASC, feature_id ASC)` 排序；`suppressed_features` 按 `feature_id ASC` 排序。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- `[catalogue]`（必填）：`catalogue_id`、`catalogue_edition`、`requested_level`（`0..4`）、可选 `selected_pdc_id`、`radar_overlay_on`、`loaded_products`（逗号分隔）、`declared_products`（逗号分隔）；
- `[plane.<id>]`、`[pdc.<id>]`、`[plane_rule.<id>]`、`[suppress_class.<id>]`、`[suppress_instance.<id>]`、`[hybrid.<id>]`、`[feature.<id>]`（支持 `attr.<key>=<val>` 或逗号分号键值对声明属性与派生属性）；
- 缺失文件、`requested_level` 越界、非法枚举/整数、引用不存在的 `plane_id`/规则 ID 或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--interop-spec <file>`：加载并评估互操作目录 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-interop`：输出 `format_interoperability_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--interop-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Interoperability` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+R`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Interoperability Summary**：Catalogue ID/Edition、Requested/Effective Level、Active PDC & Selection Status（含 Radar Overlay 状态）、Emitted/Interleaved/Suppressed (Class+Inst)/Hybrid/PassThrough 计数与 Overall Verdict；
  2. **Output Stream & Suppressions Table**：精简列宽展示输出流要素（Feature/Product、Plane & Order/Radar、Priority、Disposition）及被抑制/混合消费项，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Interoperability` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_interoperability_catalogue`
覆盖：Level 0 直通、非目录产品强制直通、PDC 精确集合匹配/最高可用层级/多候选平局/tie-break/无匹配回退、Level 1 显示平面交错与正/负雷达序（`above_radar`）、Level 2 类抑制与条件实例抑制（含 `RestrictedArea` 属性+原语组合）、Level 3/4 混合要素生成与源要素消费/保留、输出流确定性排序、INI 合法/非法路径与 `format_interoperability_text` 断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_interoperability_catalogue`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_interoperability_catalogue$"`。
- CLI `--dump-interop` 退码 `0`，非法/缺失 `--interop-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_INTEROP_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `ic_default_off.png`（默认折叠基线）；
  2. `ic_day_panel.png`（Day 调色板展开面板）；
  3. `ic_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `ic_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
