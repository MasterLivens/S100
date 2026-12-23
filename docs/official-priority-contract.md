# `IHO-S100-OFFICIAL-PRIORITY` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-OFFICIAL-PRIORITY`
- **规范依据**：IHO S-98 Ed 2.0.0 §9.1.1（官方/非官方 S-100 数据区分与 X.509 角色/MRN 校验）、§9.2.1 & §9.2.2（9 层信息优先级与雷达叠加顺序，含 IMO MSC.530(106)/Rev.1 §11.4.18 临时船位微调提权）、§12.11.2 & §12.11.5（非官方海图 `CHCRID01` 标识、`NonOfficialChartData` vs `ManualUpdate` 溯源区分、一键移除非官方数据与海员 Orange / 制造商 Yellow 附注配色）
- **基线提交**：`origin/main` = `3803ddb9843b9d609d7d7b168d06beda5c6c5da7`（`IHO-S100-LANGUAGE-SELECTION` 正式 Closed，CI #196 `51343995232` 双绿：Ubuntu 97/97、Windows 92/92）
- **输入 BRIEF**：`/workspace/research/iho-s100-official-priority/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部加密库依赖）：
  - `include/s100/official_priority.hpp`
  - `src/core/official_priority.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_official_priority.cpp` → CTest **`s100_official_priority`**（原生）
  - `tests/test_viewer_official_priority.cpp` → CTest **`viewer_official_priority`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_official_priority$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** 全局 `mm_to_px`、符号/线型绘制、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`host_adapter.*`、`security/*`、`draw_order.*`、`update_review.*`、`language_selection.hpp`、`dual_fuel.hpp`、`projected_data.hpp`、`dataset_overlaps.hpp`、`context_parameters.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 97 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不实现 X.509 ASN.1/PEM 底层密码学验签（已由 `security/*` 独立覆盖）；
- 不实现实时雷达视频渲染，不改写 `draw_order.cpp` 渲染循环。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/official_priority.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部加密库依赖：

```cpp
enum class SignedResourceKind : std::uint8_t {
  Dataset = 1,
  SupportResource = 2,
  S128Dataset = 3,
  FeatureCatalogue = 4,
  PortrayalCatalogue = 5
};

enum class OfficialTrustVerdict : std::uint8_t {
  Official = 1,
  NonOfficial = 2,
  RejectedUnsigned = 3,
  RejectedCatalogueAuthority = 4
};

enum class NonOfficialReason : std::uint8_t {
  None = 0,
  Unsigned = 1,
  MissingMandatoryField = 2,
  InvalidMrn = 3,
  ProducerCodeMismatch = 4,
  OtherDataProducer = 5,
  UnknownRole = 6,
  NonSchemeAdminCatalogue = 7
};

enum class NoteOrigin : std::uint8_t {
  Mariner = 1,      // S-98 §12.11.2: Orange
  Manufacturer = 2  // S-98 §12.11.2: Yellow
};

enum class PriorityLayerRank : std::uint8_t {
  EcdisAlerts = 1,              // 1. ECDIS visual alerts/indications
  OfficialFeaturesAndUpdates = 2,// 2. Official-data: Points/Curves/Surfaces + official updates
  NtmManualAndNavWarn = 3,      // 3. Notices to Mariners, manual input and Navigational Warnings
  OfficialCaution = 4,          // 4. Official-caution
  OfficialColorFillArea = 5,    // 5. Official-colour-fill area data
  OfficialOnDemandData = 6,     // 6. Official on demand data (water levels, currents, UKC)
  RadarAndAis = 7,              // 7. Radar and AIS information
  MarinerFeatures = 8,          // 8. Mariner's data: Points/lines and areas
  MarinerColorFillArea = 9      // 9. Mariner's colour-fill area data
};

enum class RadarPlacement : std::uint8_t {
  RadarOff = 0,
  BelowRadar = 1,
  RadarPlane = 2,
  AboveRadar = 3,
  BelowRadarElevated = 4  // Under temporary radar_priority_override (ship-position adjustment)
};

struct IhoMrnParts {
  bool valid{false};
  std::string alpha_code;
  std::string integer_code;     // raw digits
  std::uint64_t integer_value{0};
};

struct SignedResourceSpec {
  std::string id;
  std::string product;          // e.g. "S-101", "S-128", "S-102"
  SignedResourceKind kind{SignedResourceKind::Dataset};
  bool signed_present{false};
  std::string cert_c;           // ISO 2-letter country code
  std::string cert_st;          // Role code (e.g. DATA_PRODUCER, SCHEME_ADMINISTRATOR)
  std::string cert_o;           // Organisation
  std::string cert_cn;          // IHO MRN: urn:mrn:iho:<alpha>:<int>
  std::string dataset_producer_alpha;
  std::string dataset_producer_int;
  std::string catalog_producer_alpha;
  std::string catalog_producer_int;
  bool is_manual_update{false}; // Distinguishes ManualUpdate vs NonOfficialChartData in Pick
};

struct ResourceTrustAssessment {
  SignedResourceSpec spec;
  OfficialTrustVerdict verdict{OfficialTrustVerdict::RejectedUnsigned};
  NonOfficialReason reason{NonOfficialReason::Unsigned};
  std::string reason_detail;
  IhoMrnParts parsed_mrn;
  bool chcrid01_required{false};
  std::string point_symbol;     // "CHCRID01" when chcrid01_required
  std::string line_style;       // "CHCRID01" when chcrid01_required
  std::string provenance_tag;   // "OfficialData", "NonOfficialChartData", "ManualUpdate", or "Rejected"
  bool removed_by_filter{false};
};

struct AdditionalNoteSpec {
  std::string id;
  NoteOrigin origin{NoteOrigin::Mariner};
  std::string text;
};

struct AdditionalNoteAssessment {
  AdditionalNoteSpec spec;
  std::string color_name;       // "Orange" (Mariner) or "Yellow" (Manufacturer)
};

struct PriorityLayerSpec {
  std::string id;
  std::string label;
  PriorityLayerRank priority_layer{PriorityLayerRank::OfficialFeaturesAndUpdates};
  std::optional<int> pc_plane_order;
  bool is_non_official{false};
  int requested_draw_z{0};      // Higher Z = drawn later / on top
};

struct PriorityLayerPlacement {
  PriorityLayerSpec spec;
  int canonical_draw_index{0};  // 0 = bottom (drawn first), N-1 = top (drawn last)
  RadarPlacement radar_placement{RadarPlacement::RadarOff};
};

struct PriorityInversionViolation {
  std::string obscuring_layer_id;
  PriorityLayerRank obscuring_rank{PriorityLayerRank::MarinerColorFillArea};
  std::string obscured_layer_id;
  PriorityLayerRank obscured_rank{PriorityLayerRank::EcdisAlerts};
  std::string detail;
};

struct OfficialPriorityConfig {
  bool remove_non_official{false};
  bool radar_overlay{false};
  bool radar_priority_override{false};  // IMO MSC.530(106)/Rev.1 §11.4.18 temporary elevation
};

struct OfficialPriorityScenario {
  OfficialPriorityConfig config;
  std::vector<SignedResourceSpec> resources;
  std::vector<PriorityLayerSpec> layers;
  std::vector<AdditionalNoteSpec> notes;
};

struct OfficialPriorityReport {
  OfficialPriorityConfig config;
  std::vector<ResourceTrustAssessment> resource_assessments;
  std::vector<PriorityLayerPlacement> canonical_draw_stack; // bottom-to-top
  std::vector<std::string> removed_non_official_layer_ids;
  std::vector<PriorityInversionViolation> inversions;
  std::vector<AdditionalNoteAssessment> note_assessments;
  std::size_t official_count{0};
  std::size_t non_official_count{0};
  std::size_t rejected_count{0};
  std::size_t removed_non_official_resource_count{0};
};

// Parses "urn:mrn:iho:<alpha>:<integer>" strictly.
IhoMrnParts parse_iho_mrn(const std::string& cn);

// Evaluates a single signed resource per S-98 §9.1.1 & §12.11.5.
ResourceTrustAssessment evaluate_resource_trust(const SignedResourceSpec& spec,
                                                bool remove_non_official = false);

// Evaluates full scenario: trust verdicts, CHCRID01/provenance, remove_non_official,
// 9-layer priority canonical stack, inversion detection, radar placement & note colours.
OfficialPriorityReport evaluate_official_priority(const OfficialPriorityScenario& scenario);

// Zero-dependency UTF-8 INI loader for [config], [resource], [layer], [note].
bool parse_official_priority_spec_text(const std::string& text,
                                       OfficialPriorityScenario* out,
                                       std::string* error = nullptr);
bool load_official_priority_spec_file(const std::filesystem::path& path,
                                      OfficialPriorityScenario* out,
                                      std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-official-priority & CTest.
std::string format_official_priority_text(const OfficialPriorityReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 官方/非官方数据身份裁决（S-98 §9.1.1）
1. **必填签名**：`signed_present == false` → 所有资源类型一律返回 `RejectedUnsigned`（`NonOfficialReason::Unsigned`）。
2. **X.509 必填主题字段**：
   - `cert_c` 须为 2 位 ASCII 字母；`cert_st`、`cert_o`、`cert_cn` 须非空；缺失任一项：目录类返回 `RejectedCatalogueAuthority`（`NonSchemeAdminCatalogue` / `MissingMandatoryField`），数据集/支持文件返回 `NonOfficial`（`MissingMandatoryField`）。
3. **IHO MRN（`cert_cn`）解析与生产者代码匹配**：
   - 严格匹配 `urn:mrn:iho:<alpha>:<integer>`（前缀大小写不敏感；`<alpha>` 为非空 ASCII 字母数字；`<integer>` 为非空 ASCII 数字）。
   - 若指定了 `dataset_producer_alpha`/`int` 或 `catalog_producer_alpha`/`int`，均须与 `CN` MRN 的 `<alpha>`（大小写不敏感）及 `<integer>`（按无前导零数值比较，如 `00540 == 540`）一致；否则判 `NonOfficial`（`ProducerCodeMismatch`）。
4. **`ST` 角色矩阵（大写规范化）**：
   - `FeatureCatalogue` / `PortrayalCatalogue`：**仅** `SCHEME_ADMINISTRATOR`（且字段/MRN 合法）返回 `Official`；其余任何 `ST` 一律返回 `RejectedCatalogueAuthority`（拒绝加载）。
   - `Dataset` / `SupportResource`：`DATA_PRODUCER`、`DATA_AGGREGATOR` → `Official`；`OTHER_DATA_PRODUCER` → `NonOfficial`（`OtherDataProducer`）；其他角色（含在非 S-128 上使用 `AGGREGATOR`）→ `NonOfficial`（`UnknownRole`）。
   - `S128Dataset`：`DATA_PRODUCER`、`DATA_AGGREGATOR`、`AGGREGATOR` → `Official`；其余 → `NonOfficial`。

### 3.2 非官方海图 `CHCRID01` 与附注治理（S-98 §12.11.2 & §12.11.5）
- 凡判定为 `NonOfficial` 的资源：`chcrid01_required = true`，`point_symbol = "CHCRID01"`，`line_style = "CHCRID01"`；若 `is_manual_update == true` 则 `provenance_tag = "ManualUpdate"`，否则 `provenance_tag = "NonOfficialChartData"`（在 Pick 溯源中严格区分）。
- 当 `config.remove_non_official == true`：所有 `NonOfficial` 资源标记 `removed_by_filter = true`（计入 `removed_non_official_resource_count`），所有 `is_non_official == true` 的图层从 `canonical_draw_stack` 移除并记入 `removed_non_official_layer_ids`，官方图层不受影响。
- 附加附注配色：`NoteOrigin::Mariner` → `"Orange"`，`NoteOrigin::Manufacturer` → `"Yellow"`。

### 3.3 9 层信息优先级、遮挡违例检测与雷达顺序（S-98 §9.2.1 & §9.2.2）
1. **规范绘制顺序**：`canonical_draw_stack` 按 **从底到顶** 排序：优先级数值从 `9` 到 `1`（数值越小优先级越高、越晚绘制在最顶层），同优先级按 `pc_plane_order` 升序（无值视作 `0`）、再按 `id` 字典序升序。
2. **遮挡/优先级倒置违例检测**：对保留在活动栈中的任意两层 `(A, B)`，若 `A.priority_layer > B.priority_layer`（A 优先级更低）却满足 `A.requested_draw_z > B.requested_draw_z`（A 在请求栈中盖住了 B），记录一条 `PriorityInversionViolation`。
3. **雷达叠加定位（`RadarOverlay`，§9.2.2）**：
   - `radar_overlay == false` → 全部返回 `RadarPlacement::RadarOff`。
   - `radar_overlay == true && radar_priority_override == true`（船位微调临时雷达提权）：仅 `PriorityLayerRank::EcdisAlerts`（1 级）保持 `AboveRadar`，7 级为 `RadarPlane`，其余所有图层标记 `BelowRadarElevated`。
   - `radar_overlay == true && radar_priority_override == false`：
     - 若提供 `pc_plane_order`：`order < 0` → `BelowRadar`，`order > 0` → `AboveRadar`，`order == 0` 时按优先级归类（`1..6` → `AboveRadar`、`7` → `RadarPlane`、`8..9` → `BelowRadar`）；
     - 若未提供 `pc_plane_order`：`1..6` → `AboveRadar`、`7` → `RadarPlane`、`8..9` → `BelowRadar`。

### 3.4 轻量 UTF-8 INI 场景语法（零外部依赖）
- 忽略空行与行首 `#` / `;` 注释行；
- `[config]`（可选）：`remove_non_official`、`radar_overlay`、`radar_priority_override`（`true`/`false`）；
- `[resource]`：`id`、`product`、`kind`（`dataset`/`support`/`s128`/`fc`/`pc`）、`signed`、`c`、`st`、`o`、`cn`，可选 `dataset_producer_alpha`/`dataset_producer_int`/`catalog_producer_alpha`/`catalog_producer_int`/`manual_update`；
- `[layer]`：`id`、`label`、`priority`（`1..9`），可选 `pc_plane_order`（整数）、`non_official`（bool）、`requested_z`（整数）；
- `[note]`：`id`、`origin`（`mariner`/`manufacturer`）、`text`。
- 缺少文件、未知节名、非法枚举/优先级（非 `1..9`）、缺必填键、或 `resources` 与 `layers` 同时为空时返回 `false` 并填充 `error`。

### 3.5 确定性文本报告（`format_official_priority_text`）
包含清晰分段：
1. 摘要头：`Official`, `NonOfficial`, `Rejected`, `RemoveNonOfficial`, `RadarOverlay`, `RadarPriorityOverride`, `PriorityInversions`, `Notes (Mariner=Orange, Manufacturer=Yellow)`；
2. `Resources`、`Canonical Priority Stack (Bottom -> Top)`、`Priority Inversions`、`Additional Notes` 四段确定性明细。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--official-priority-spec <file>`：加载场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--remove-non-official`：可选覆盖 `config.remove_non_official = true`。
- `--radar-overlay`：可选覆盖 `config.radar_overlay = true`。
- `--dump-official-priority`：输出 `format_official_priority_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--official-priority-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Official & Priority` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+I`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Trust & Radar Summary**：Official / Non-Official / Rejected 计数、`Remove Non-Official` 状态、`RadarOverlay` 与 `Position-Adjust Override` 状态、优先级倒置计数、Mariner（`Orange`）/ Manufacturer（`Yellow`）附注色例；
  2. **Resources & Priority Stack Table**：展示 ID、分类（`OFFICIAL` / `NON-OFF [CHCRID01]` / `REJECTED`）、`ST` 角色或 S-98 优先级（`P1..P9`）与雷达位置（`Below Radar` / `RADAR` / `Above Radar` / `Below (Elev)`）。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#196 一次双绿经验）
- `Official & Priority` 面板及其**全部子控件**（`QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_official_priority`
覆盖：
1. 全部 `ST` 角色矩阵（`DATA_PRODUCER`、`DATA_AGGREGATOR`、`AGGREGATOR` 在 S-128 vs 非 S-128、`SCHEME_ADMINISTRATOR` 目录 vs 非管理员目录拒载、`OTHER_DATA_PRODUCER`、未知角色）；
2. 无签名拒载、缺失 `C`/`ST`/`O`/`CN`、非法 MRN、`CN` 与数据集/`CATALOG.XML` 生产者代码失配；
3. `CHCRID01` 标识、`NonOfficialChartData` vs `ManualUpdate` 溯源区分、`remove_non_official` 一键过滤与 Mariner（`Orange`）/ Manufacturer（`Yellow`）附注色；
4. 全部 9 层优先级规范排序、优先级倒置/遮挡检测、`RadarOverlay` 相对 `order < 0` / `order == 0` / `order > 0` 定位与 `radar_priority_override` 临时提权；
5. INI 合法/非法解析路径与 `format_official_priority_text` 确定性文本断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_official_priority`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_official_priority$"`。
- CLI `--dump-official-priority`（含 `--remove-non-official` / `--radar-overlay` 覆盖验证）退码 `0`，非法/缺失 `--official-priority-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_OFFICIAL_PRIORITY_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `op_default_off.png`：默认折叠基线（零回归）；
  2. `op_day_panel.png`：Day 调色板展开 `Official & Priority` 面板；
  3. `op_dusk_panel.png`：Dusk 调色板展开 `Official & Priority` 面板；
  4. `op_night_panel.png`：Night 调色板展开 `Official & Priority` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
