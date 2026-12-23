# `IHO-S100-TIDAL-STREAM-PANEL` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-TIDAL-STREAM-PANEL`
- **规范依据**：IHO S-98 Ed 2.0.0 §15.4（Annex C C-15.4 *Tidal stream data panels* & Table 6）、IHO S-164 Ed 1.0.0 测试项 `TidalStreamPanelData`（Day / Dusk / Night 三调色板）、S-101 FC 2.0.0（`TidalStreamPanelData`）
- **基线提交**：`origin/main` = `f1626a5da8ab2dc0e4c3a5c316e41a5994404529`（`IHO-S100-SUPPORT-FILES` 正式 Closed，CI #189 `51298145802` 双绿：Ubuntu 83/83、Windows 78/78）
- **输入 BRIEF**：`/workspace/research/iho-s100-tidal-stream-panel/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt 依赖）：
  - `include/s100/tidal_stream_panel.hpp`
  - `src/core/tidal_stream_panel.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_tidal_stream_panel.cpp` → CTest **`s100_tidal_stream_panel`**（原生）
  - `tests/test_viewer_tidal_stream_panel.cpp` → CTest **`viewer_tidal_stream_panel`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_tidal_stream_panel$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **不得修改** `catalogues/` 下任何官方 XML/SVG/Lua 文件；
- **不得修改** 全局 `mm_to_px`、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`include/s100/exchange_set.hpp` 既有公开接口或既有海图绘制管线；
- **不得修改** 原始官方 ENC `s100::Dataset` / `s100::Feature`（只读提取）；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 83 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 调和常数潮流预报计算（`TidalStreamHarmonicPrediction` 分潮合成）；
- S-104 / S-111 HDF5 网格流场渲染改动；
- 远程在线潮汐站数据抓取或修改 S-101 Lua Portrayal 规则。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/tidal_stream_panel.hpp`）

所有符号置于 `namespace s100` 下，零 Qt 依赖：

```cpp
enum class ReferenceTide : std::uint8_t {
  Unknown = 0,
  HighWater = 1,  // S-101 FC referenceTide code 1
  LowWater = 2    // S-101 FC referenceTide code 2
};

enum class ReferenceTideType : std::uint8_t {
  Unknown = 0,
  Springs = 1,    // S-101 FC referenceTideType code 1
  Neaps = 2,      // S-101 FC referenceTideType code 2
  Mean = 3        // S-101 FC referenceTideType code 3
};

enum class TidalPhase : std::uint8_t {
  Before,
  AtReferenceTide,
  After
};

struct TidalStreamEntry {
  double time_relative_to_tide{0.0};  // hours, e.g. -6..0..+6, supports sub-hourly (-0.5, +1.5)
  double direction_degrees{0.0};      // [0, 360] degrees
  double speed_knots{0.0};            // >= 0 knots
  std::optional<double> orientation_uncertainty_degrees;
};

struct TidalStreamTable {
  std::string station_name;
  std::string station_number;
  std::string data_from{"S-101"};
  std::uint64_t source_feature_id{0};
  ReferenceTide reference_tide{ReferenceTide::HighWater};
  ReferenceTideType reference_tide_type{ReferenceTideType::Springs};
  std::optional<double> stream_depth_metres;
  std::vector<TidalStreamEntry> entries;  // sorted ascending by time_relative_to_tide
};

struct TidalStreamDiagnostic {
  std::string code;     // e.g. "io_error", "parse_error", "missing_panel_values",
                        // "missing_time", "invalid_number", "invalid_direction",
                        // "negative_speed", "invalid_reference_tide", "invalid_reference_tide_type"
  std::string message;
  std::size_t line{0};  // 1-based line number for text/file parsing; 0 for Feature/Dataset
};

struct TidalStreamCollection {
  std::vector<TidalStreamTable> tables;
  std::vector<TidalStreamDiagnostic> diagnostics;
  bool ok{true};
};

TidalPhase classify_tidal_phase(double time_relative_to_tide);
std::string format_tidal_phase_label(TidalPhase phase, ReferenceTide ref_tide);
std::string format_reference_tide_type_label(ReferenceTideType type);

TidalStreamCollection extract_tidal_stream_panels(
    const Feature& feature,
    const std::string& data_from = "S-101");

TidalStreamCollection extract_tidal_stream_panels(
    const Dataset& dataset,
    const std::string& data_from = "S-101");

TidalStreamCollection parse_tidal_stream_panel_text(
    const std::string& text,
    const std::string& default_data_from = "S-101");

TidalStreamCollection load_tidal_stream_panel_file(
    const std::filesystem::path& path,
    const std::string& default_data_from = "S-101");

std::string format_tidal_stream_table_text(const TidalStreamTable& table);

std::string format_tidal_stream_collection_text(
    const TidalStreamCollection& collection,
    const std::string& station_filter = {});
```

---

## 3. 核心业务规则（MUST）

### 3.1 S-101 FC 2.0.0 属性树提取（1-based PAIX `Attribute::parent`）
1. `extract_tidal_stream_panels(const Dataset&, ...)` 遍历 `dataset.features` 中 `feature_type == "TidalStreamPanelData"` 的要素（保持只读）；若 `data_from` 为空则默认 `"S-101"`。
2. 站点元数据提取：
   - `stationName`（顶层 `parent == 0`）优先；缺失时回退到 `featureName`（支持顶层 `featureName` 文本或其子属性 `name`）；
   - `stationNumber`（顶层 `parent == 0`，可选）。
3. 复杂属性树重建（`Attribute::parent` 为 1-based 下标，对应 `feature.attributes[parent - 1]`）：
   - 每个顶层 `tidalStreamPanelValues` 生成一张**独立** `TidalStreamTable`（S-98 §15.4 硬要求：多要素或同站多面板必须分表，不得混拼）。
   - 子属性 `referenceTide`：容错解析 `"1"`/`"High Water"`/`"HW"`（大小写不敏感）→ `HighWater`，`"2"`/`"Low Water"`/`"LW"` → `LowWater`；非法值记录 `invalid_reference_tide` 诊断。
   - 子属性 `referenceTideType`：容错解析 `"1"`/`"Springs"` → `Springs`，`"2"`/`"Neaps"` → `Neaps`，`"3"`/`"Mean"` → `Mean`；非法值记录 `invalid_reference_tide_type` 诊断。
   - 子属性 `streamDepth`（可选 real，单位 metres）：缺失留 `std::nullopt`；非数值记录 `invalid_number` 诊断。
   - 子属性 `tidalStreamValue`（1..*）：
     - `timeRelativeToTide`（必填 real，支持整数与亚小时如 `-0.5`、`+1.5`）；缺失记录 `missing_time` 并跳过该行；
     - `orientation` → `orientationValue`（同时兼容扁平 `orientationValue` 挂在 `tidalStreamValue` 下）与可选 `orientationUncertainty`；要求 `direction_degrees` ∈ `[0.0, 360.0]`（越界记录 `invalid_direction` 并跳过该行）；
     - `speedMaximum`（必填 real，`>= 0.0`；负值记录 `negative_speed` 并跳过该行）。
4. 每张表内部按 `time_relative_to_tide` **稳定升序**排序。

### 3.2 离线合成样本文件语法（零外部依赖）
用于离线单测、CLI `--dump-tidal-stream` 及 Viewer 演示的最小确定性 INI 语法：
- 空行与以 `#` 或 `;` 开头的注释行忽略；行首尾空白裁剪。
- `[table]`（兼容 `[panel]`）开启一张新独立分表；表内键值对 `key = value`（键名大小写不敏感）：
  - `station_name`、`station_number`、`data_from`、`reference_tide`、`reference_tide_type`、`stream_depth`
  - `entry = <hours>,<direction_deg>,<speed_knots>`（可选第 4 字段 `,<orientation_uncertainty_deg>`）
- 遇到无法打开的文件、空文件/零有效分表或表外非法行时，`ok = false` 并填充 `diagnostics`（含 1-based `line`）；绝不崩溃。

### 3.3 S-98 §15.4 Table 6 确定性文本输出
- `classify_tidal_phase(h)`：`h < -1e-9` → `Before`；`h > 1e-9` → `After`；其余 → `AtReferenceTide`。
- `format_tidal_phase_label`：`Before` → `"Before"`，`After` → `"After"`，`AtReferenceTide` → `"high water"`（`HighWater`）或 `"low water"`（`LowWater`）。
- `format_tidal_stream_table_text(table)` 必须输出标准 Table 6 结构：
  - 表头元数据三行：
    - `Tidal Station: <station_name>`
    - `Tidal Station Identifier: <station_number>`（缺省 `-`）
    - `Data From: <data_from>`
  - 对齐表头列：
    - `Phase` | `Hours` | `Direction of Stream (degrees)` | `Rates (knots, <springs|neaps|mean>)` | `Stream Depth (metres)`
  - 数值格式：
    - `Hours`：整数输出整数（如 `-6`、`0`、`6`），非整数保留最简小数（如 `-0.5`、`1.5`）；
    - `Direction`：整数度数输出整数（如 `113`、`317`），非整数保留 1 位小数；
    - `Rates`：固定保留 1 位小数（如 `0.1`、`1.1`）；
    - `Stream Depth`：存在时保留 1 位小数（如 `1.0`、`0.5`），缺失时输出 `-`。
- `format_tidal_stream_collection_text(collection, station_filter)`：
  - 先输出摘要头（含 `Tables: <N>` 与去重后的 `Stations: <M>`）；
  - 多分表按 `(station_number, station_name, reference_tide, reference_tide_type, source_feature_id)` 稳定排序后**逐表独立分隔输出**（如 `=== Table 1/2 ===`），不得混拼；
  - 若提供非空 `station_filter`，按大小写不敏感匹配 `station_number` 或 `station_name` 过滤输出。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--tidal-stream <path>`（可重复）：加载离线潮流面板文件；缺失参数或文件不存在/解析失败时写明确错误到 `stderr` 并以退码 **`2`** 退出。若同时加载了包含 `TidalStreamPanelData` 要素的 S-101 `Dataset`，也自动提取并合入分表集合。
- `--tidal-station <id_or_name>`（可选）：在面板/dump 中按站号或站名预选或过滤指定站点；缺失参数写 `stderr` 并以退码 **`2`** 退出。
- `--dump-tidal-stream`：将 `format_tidal_stream_collection_text(...)` 确定性输出到 `stdout` 并以退码 **`0`** 退出（若 `--tidal-stream` 路径非法则仍以退码 `2` 退出）。

### 4.2 右侧可折叠 `Tidal Stream` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+T`**（已核实 `src/viewer/main.cpp` 空闲；已有快捷键为 `Ctrl+D`/`L`/`U`/`R`/`G`/`W`、`Ctrl+Shift+A`/`K`/`S`）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容展示**：
  - 顶部显示摘要（站点数、独立分表数）及站点/分表选择器（`All Tables` 或单表定位）；
  - 主区以**独立分表卡片/分组**呈现每张 S-98 Table 6 表格，清晰展示 `Tidal Station`、`Tidal Station Identifier`、`Data From` 表头与 5 列（`Phase`、`Hours`、`Dir (°)`、`Rate (kn, <type>)`、`Depth (m)`），多实例分表清晰分隔不混拼。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#189 一次双绿经验）
- `Tidal Stream` 面板及其**全部子控件**（含 `QTableWidget`、`QHeaderView`、`QComboBox`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式调用 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表，杜绝 Windows 原生 `QWindows11Style` 亮白背景或表头溢出。
- 面板 `setVisible(true)` 时必须**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`，保证右侧面板贴紧右缘无白边。
- **S-164 Day / Dusk / Night 亮度分级断言**：
  - `day_panel_luma > dusk_panel_luma`（Dusk 明显低于 Day，差值 `>= 20`）；
  - `night_panel_luma < dusk_panel_luma`（Night 严格低于 Dusk）；
  - `night_panel_luma < 60.0`（Night 面板均值亮度严格在夜视安全带内）。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_tidal_stream_panel`
覆盖：
1. `s100::Feature` / `s100::Dataset` 1-based PAIX 复杂属性树提取（含嵌套 `orientation`→`orientationValue`、扁平 `orientationValue`、`featureName` 回退、缺省 `streamDepth`、亚小时 `timeRelativeToTide` 升序排序）；
2. 多要素与同站多 `tidalStreamPanelValues`（如 `High Water / Springs` + `Low Water / Neaps`）独立分表验证；
3. 非法枚举、缺失时间、越界流向、负流速与非法离线文件的结构化 `diagnostics`（零崩溃）；
4. 离线文件解析（含 S-98 Table 6 示例 `Plymouth Devonport / 0014` 与第二独立分表）与 Table 6 确定性文本格式断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_tidal_stream_panel`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_tidal_stream_panel$"`。
- CLI `--dump-tidal-stream` 退码 `0`（`stdout` 含 `Plymouth Devonport`、`0014`、`high water`、第二独立分表头）与非法 `--tidal-stream` 路径退码 `2`（`stderr` 非空）。
- 截图导出环境变量：**`S100_VIEWER_TIDAL_STREAM_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `ts_default_off.png`：默认折叠基线（零回归）；
  2. `ts_day_panel.png`：Day 调色板展开 `Tidal Stream` 面板（显示 `Plymouth Devonport / 0014` + 第二独立分表）；
  3. `ts_dusk_panel.png`：Dusk 调色板展开 `Tidal Stream` 面板（亮度显著低于 Day）；
  4. `ts_night_panel.png`：Night 调色板展开 `Tidal Stream` 面板（面板均值亮度 `< 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
