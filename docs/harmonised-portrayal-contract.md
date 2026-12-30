# `IHO-S100-HARMONISED-PORTRAYAL` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-HARMONISED-PORTRAYAL`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 16a — *Harmonised Portrayal of S-100 Products***（`§16a-1`–`§16a-12.2` + Appendix 16a-A；引用 IMO MSC.191(79)/MSC.466(101)、MSC.232(82)、MSC.252(83)、MSC.302(87)、MSC.1/Circ.1609、SN.1/Circ.243/Rev.2、IHO S-4、S-98、IEC 61174、IEC 62288；覆盖系统分级与 S-98 色彩映射、Day/Dusk/Night 运行模式与跨产品共享要素 Colour Token 协调、夜间红色符号识别、Display Base 显著要素防关闭/防遮挡、去杂乱策略、符号与文本术语协调、Pick Report 全产品可见性与优先级排序、告警协调及 `270×270 mm` / `256` 级 RGB / 夜间黑场控制要求）
- **基线提交**：`origin/main` = `f74804ca51bb7d52b0f3ffe827c0e42cb1baab98`（`IHO-S100-MAINTENANCE-PROCEDURES` 正式 Closed，CI #226 `52663461510` 双绿：Ubuntu 155/155、Windows 150/150）
- **输入 BRIEF**：`/workspace/research/iho-s100-harmonised-portrayal/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `interoperability_catalogue.*` 覆盖 Part 16 互操作目录，`physical_display.*`/`colour_tolerance.*` 覆盖物理显示与色彩容差，`pick_governance.*`/`alerts.*` 覆盖拾取治理与告警引擎，`portrayal_register.*` 覆盖 Part 2b 图示注册表；
- 本刀作为完全独立的正交模块落地 **S-100 Part 16a 多产品协同显示（Harmonised Portrayal）合规校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不改实际 S-101/S-102 符号渲染、不改 Part 16 XML 解析、不涉硬件校准驱动）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/harmonised_portrayal.hpp`
  - `src/core/harmonised_portrayal.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_harmonised_portrayal.cpp` → CTest **`s100_harmonised_portrayal`**（原生）
  - `tests/test_viewer_harmonised_portrayal.cpp` → CTest **`viewer_harmonised_portrayal`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_harmonised_portrayal$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `maintenance_procedures.*`、`portrayal_register.*`、`concept_data_dictionary.*`、`register_management.*`、`product_specifications.*`、`product.hpp`、`interoperability_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`pick_governance.*`、`alerts.*`、`pick.*`、`portrayal_catalogue.*`、`portrayal_engine.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 155 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/harmonised_portrayal.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class HpIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class HpVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

// §16a-4.2 / §16a-7.1 Target display system class
enum class HpSystemClass : std::uint8_t {
  Ecdis = 1,
  Ins = 2,
  NavigationImo = 3,
  BridgeNonImo = 4,
  Other = 5
};

// §16a-5.2 / §16a-12.1 Active operational context
enum class HpOperationMode : std::uint8_t {
  RouteMonitoring = 1,
  RoutePlanning = 2,
  OtherOperation = 3
};

// §16a-5.2 Layer set selection model
enum class HpLayerSetModel : std::uint8_t {
  Fixed = 1,
  Flexible = 2
};

// §16a-5.1 Navigation symbol source
enum class HpSymbolSource : std::uint8_t {
  ImoSn243 = 1,
  IhoS4 = 2,
  NewSymbology = 3
};

// §16a-12.1 & §16a-12.2 Display screen specifications
struct HpDisplaySpec {
  double width_mm{270.0};                 // ECDIS RouteMonitoring >= 270.0
  double height_mm{270.0};                // ECDIS RouteMonitoring >= 270.0
  int r_steps{256};                       // >= 256
  int g_steps{256};                       // >= 256
  int b_steps{256};                       // >= 256
  bool blacker_than_black_supported{true}; // Required for IMO nav systems
  bool colour_discrimination_verified{true}; // Required for IMO nav systems
};

// Participating S-100 product in a harmonised multi-product portrayal
struct HpProductEntry {
  std::string product_id;                 // Required non-empty, unique (e.g. "S-101", "S-102")
  bool visible{true};
  int screen_layer_priority{0};           // Higher value = higher priority in screen & pick report
  bool conforms_s98_colours{true};        // §16a-7.1
  bool supports_day{true};                // §16a-6.1
  bool supports_dusk{true};               // §16a-6.1
  bool supports_night{true};              // §16a-6.1
  bool uses_red_night_symbols{false};     // §16a-7
  bool red_symbols_have_distinguishing_shape{true}; // §16a-7
  bool uses_scale_bands{false};           // §16a-5.3
  bool uses_scale_min_max{false};         // §16a-5.3
  int scale_min_denominator{0};           // Optional (>0; >= scale_max_denominator when both >0)
  int scale_max_denominator{0};           // Optional (>0)
  bool uses_interop_catalogue{false};     // §16a-5.3
  HpSymbolSource symbol_source{HpSymbolSource::IhoS4}; // §16a-5.1
  bool ncwg_coordinated{true};            // §16a-5.1 for NewSymbology
  bool combination_tested{true};          // §16a-5.1 for NewSymbology
  bool has_text_conflict{false};          // §16a-8 (MSC.1/Circ.1609 / S-4 Sec 500 / SN.1/Circ.243)
  bool has_alerts{false};                 // §16a-10
  bool alerts_iho_coordinated{true};      // §16a-10
};

// §16a-7.2 Cross-product shared feature colour token mapping
struct HpSharedColourToken {
  std::string product_id;                 // Must resolve to a registered product_id
  std::string feature_concept;            // Required non-empty (e.g. "DepthArea", "LandArea")
  std::string colour_token;               // Required non-empty (e.g. "DEPVS", "LANDA")
};

// §16a-5.2 Significant feature (Display Base equivalent) protection status
struct HpSignificantFeature {
  std::string product_id;                 // Must resolve to a registered product_id
  std::string feature_name;               // Required non-empty
  bool enabled{true};                     // Must be true during RouteMonitoring
  bool obscured{false};                   // Must be false during RouteMonitoring
};

struct HpHarmonisedProfile {
  std::string profile_name;
  HpSystemClass system_class{HpSystemClass::Ecdis};
  HpOperationMode operation_mode{HpOperationMode::RouteMonitoring};
  HpLayerSetModel layer_set_model{HpLayerSetModel::Fixed};
  HpDisplaySpec display;
  std::vector<HpProductEntry> products;
  std::vector<HpSharedColourToken> shared_colour_tokens;
  std::vector<HpSignificantFeature> significant_features;
  std::vector<std::string> pick_report_product_order; // §16a-9 descending priority order
};

struct HpValidationIssue {
  HpIssueSeverity severity{HpIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct HarmonisedPortrayalReport {
  HpVerdict verdict{HpVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  HpSystemClass system_class{HpSystemClass::Ecdis};
  HpOperationMode operation_mode{HpOperationMode::RouteMonitoring};
  HpLayerSetModel layer_set_model{HpLayerSetModel::Fixed};
  int product_count{0};
  int visible_product_count{0};
  int shared_token_count{0};
  int significant_feature_count{0};
  int pick_order_count{0};
  std::vector<HpValidationIssue> issues;
};

const char* hp_verdict_name(HpVerdict v);
const char* hp_system_class_name(HpSystemClass c);
const char* hp_operation_mode_name(HpOperationMode m);
const char* hp_layer_set_model_name(HpLayerSetModel m);
const char* hp_symbol_source_name(HpSymbolSource s);

HarmonisedPortrayalReport validate_harmonised_portrayal(const HpHarmonisedProfile& profile);
bool parse_harmonised_portrayal_ini(std::string_view text, HpHarmonisedProfile& out, std::string& error);
bool load_harmonised_portrayal_file(const std::string& path, HpHarmonisedProfile& out, std::string& error);
std::string format_harmonised_portrayal_summary(const HarmonisedPortrayalReport& report);
```

---

## 3. 确定性校验规则与严重级别冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **产品集合与引用完整性**：`products` 为空、`product_id` 为空或重复，或 `shared_colour_tokens` / `significant_features` 字段为空或引用未知 `product_id` → `Invalid`（`InvalidProductRef`）。
2. **IMO 航行系统 S-98 色彩强制合规（`§16a-7.1`）**：`system_class` ∈ `{Ecdis, Ins, NavigationImo}` 且任一产品 `!conforms_s98_colours` → `Invalid`（`S98ColourNonConformance`）。
3. **Day / Dusk / Night 运行模式完备性（`§16a-6.1`）**：`system_class` ∈ `{Ecdis, Ins, NavigationImo}` 且任一产品缺少 `supports_day`、`supports_dusk` 或 `supports_night` → `Invalid`（`MissingAmbientColourMode`）。
4. **显著要素（Display Base）防关闭/防遮挡（`§16a-5.2`）**：`operation_mode == RouteMonitoring` 下，任一 `HpSignificantFeature` 满足 `!enabled || obscured` → `Invalid`（`SignificantFeatureCompromised`）。
5. **`ScaleMinMax` 比例尺分母合法性（`§16a-5.3`）**：当 `uses_scale_min_max == true` 且声明了非零 `scale_min_denominator` 或 `scale_max_denominator` 时，任何负值均为 `Invalid`；若二者均非零且 `scale_min_denominator < scale_max_denominator`（小比例尺分母 `SCAMIN` 须 `>=` 大比例尺分母 `SCAMAX`）→ `Invalid`（`InvalidScaleMinMax`）。
6. **导航文本术语冲突（`§16a-8`）**：任一产品 `has_text_conflict == true` → `Invalid`（`TextTerminologyConflict`）。
7. **Pick Report 全产品可见性与屏幕图层优先级一致（`§16a-9`）**：
   - `pick_report_product_order` 含未知或重复 `product_id` → `Invalid`（`PickReportInvalidOrder`）；
   - 任一 `visible == true` 的产品缺失于 `pick_report_product_order` → `Invalid`（`PickReportMissingProduct`）；
   - `pick_report_product_order` 中相邻可见产品的 `screen_layer_priority` 未按非递增（高优先在前）排列 → `Invalid`（`PickReportPriorityMismatch`）。
8. **ECDIS 航线监控最小有效显示区（`§16a-12.1`）**：`system_class == Ecdis && operation_mode == RouteMonitoring` 且 `width_mm < 270.0` 或 `height_mm < 270.0`（或非有限数）→ `Invalid`（`DisplayAreaTooSmall`）。
9. **RGB 256 级亮度分辨率（`§16a-12.2`）**：`r_steps < 256 || g_steps < 256 || b_steps < 256` → `Invalid`（`InsufficientRgbLuminanceSteps`）。
10. **夜间黑场控制与色彩区分（`§16a-12.2`）**：`system_class` ∈ `{Ecdis, Ins, NavigationImo}` 且 `!blacker_than_black_supported || !colour_discrimination_verified` → `Invalid`（`MissingNightBlackLevelControl`）。

### 3.2 冻结的 `Warning` 规则
1. **`BridgeNonImoS98Departure`（`§16a-7.1`）**：`system_class == BridgeNonImo` 且 `!conforms_s98_colours`。
2. **`ConflictingSharedColourToken`（`§16a-7.2`）**：不同产品对同一 `feature_concept` 映射了不同的 `colour_token`。
3. **`NightRedSymbolAmbiguity`（`§16a-7`）**：产品 `uses_red_night_symbols == true` 且 `!red_symbols_have_distinguishing_shape`。
4. **`MissingDeclutterStrategy`（`§16a-5.3`）**：可见产品同时未启用 `uses_scale_bands`、`uses_scale_min_max` 与 `uses_interop_catalogue`。
5. **`UncoordinatedNewSymbology`（`§16a-5.1`）**：产品 `symbol_source == NewSymbology` 且 `!ncwg_coordinated || !combination_tested`。
6. **`UncoordinatedAlertSpec`（`§16a-10`）**：`system_class` ∈ `{Ecdis, Ins, NavigationImo, BridgeNonImo}` 且产品 `has_alerts == true` 但 `!alerts_iho_coordinated`。

---

## 4. UTF-8 INI 配置格式（`parse_harmonised_portrayal_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 5 节：`[profile]`（含系统分级、运行模式、图层集模型、显示屏参数与 `pick_report_order = S-101,S-102,...`）、`[product]`（可重复）、`[shared_token]`（可重复：`product_id`、`feature_concept`、`colour_token`）、`[significant_feature]`（可重复：`product_id`、`feature_name`、`enabled`、`obscured`）；
- 枚举字面量严格大小写敏感：`ECDIS`/`INS`/`NavigationIMO`/`BridgeNonIMO`/`Other`、`RouteMonitoring`/`RoutePlanning`/`OtherOperation`、`Fixed`/`Flexible`、`IMO_SN243`/`IHO_S4`/`NewSymbology`；布尔值：`true`/`false`；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--harmonised-portrayal <path>`：加载并校验指定 UTF-8 INI 文件；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-harmonised-portrayal`：输出 `format_harmonised_portrayal_summary` 至 `stdout` 并退出 `0`（若 `--harmonised-portrayal` 文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Harmonised Portrayal (Part 16a)`；
  - 快捷键：**`Ctrl+Alt+H`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_harmonised_portrayal` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口同步放开 `-R "^viewer_harmonised_portrayal$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_HARMONISED_PORTRAYAL_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `hp_default_off.png`（默认折叠态，顶栏零增宽）
    2. `hp_day_panel.png`（Day 配色展开面板）
    3. `hp_dusk_panel.png`（Dusk 配色展开面板）
    4. `hp_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s100_harmonised_portrayal` 覆盖全部 10 类 `Invalid` 与 6 类 `Warning` 规则、INI 解析/导出与负例；
2. 离屏 `viewer_harmonised_portrayal` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **157/157 Passed（0 失败）**，既有 155 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
