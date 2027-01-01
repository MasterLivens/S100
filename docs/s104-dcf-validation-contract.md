# `IHO-S104-DCF-VALIDATION` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S104-DCF-VALIDATION`
- **规范依据**：**IHO S-104 Edition 2.0.0（2024-12-27，基于 S-100 Ed. 5.2.0）** *Water Level Information for Surface Navigation*（Table 10-1 / 12-1 / 12-2 / 12-3 / 12-9）、**IHO S-158:104 Edition 1.0.0** *S-104 Validation Checks*、**IHO S-100 Edition 5.2.0 Part 10c**（`DCF=2` Regular Grid、`DCF=8` Fixed Stations Stationwise Time Series）
- **重要规范事实**：IHO Registry 明确注明 **S-104 Ed. 2.0.0 官方不定义 Portrayal Catalogue**，本刀严禁伪造 S-104 PC。
- **基线提交**：`origin/main` = `4a93b29467ffd92dfd3c9433934dec6f15a8a6c6`（`IHO-S164-UNENCRYPTED-DATASET-UPDATES` 正式 Closed，CI `52973168103` 双绿：Ubuntu 217/217、Windows 212/212；**S-164 第 2/3/4/5/6/7/9 章全部 100% 闭环**）
- **输入 BRIEF**：`/workspace/research/iho-s104-ed2-dcf-validation/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，路线 1 首刀；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `water_level.*`、`water_level_adjustment.*`、`unencrypted_dataset_updates.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；严禁伪造官方 S-104 Portrayal Catalogue；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/s104_dcf_validation.hpp`
  - `src/core/s104_dcf_validation.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_s104_dcf_validation.cpp` → CTest **`s104_dcf_validation`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_s104_dcf_validation.cpp` → CTest **`viewer_s104_dcf_validation`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_s104_dcf_validation$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`water_level.*`、`water_level_adjustment.*`、`unencrypted_dataset_updates.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 217 项 CTest 零回归**（Ubuntu 217 / Windows 212），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/s104_dcf_validation.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class S4vIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S4vVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class S4vDataDynamicity : std::uint8_t {
  Observation = 1,
  AstronomicalPrediction = 2,
  AnalysisOrHybrid = 3,
  HydrodynamicForecast = 4
};
enum class S4vWaterLevelTrend : std::uint8_t {
  NoData = 0,
  Decreasing = 1,
  Increasing = 2,
  Steady = 3
};

struct S4vMetadataCheck {
  std::string check_id;
  std::string dataset_id;
  std::string product_specification;      // Must be "INT.IHO.S-104.2.0"
  int data_coding_format{2};              // S-104 Ed.2 supports DCF=2 (Regular Grid) or DCF=8 (Fixed Stations)
  int vertical_datum{12};                 // Valid S-100 vertical datum code (> 0, e.g. 12 = MLLW, 23 = LAT)
  std::string horizontal_crs;             // e.g. "EPSG:4326"
  std::string issue_date;                 // YYYYMMDD
  std::string issue_time;                 // HHMMSSZ
  double water_level_trend_threshold{0.2};// Must be > 0.0 (m/h)
  int data_dynamicity{1};                 // 1..4
  int trend_interval_minutes{60};         // Must be > 0 (default 60)
  int time_record_interval_seconds{3600}; // Must be > 0
  double min_dataset_height{0.0};
  double max_dataset_height{0.0};         // Must satisfy min_dataset_height <= max_dataset_height
  bool timestamps_monotonic{true};
};

struct S4vDcfStructureCheck {
  std::string check_id;
  std::string dataset_id;
  int data_coding_format{2};              // 2 or 8; other DCF rejected unless degraded_fallback_reported
  bool degraded_fallback_reported{false}; // Non-standard DCF: false => Invalid, true => Warning
  // DCF=2 Regular Grid fields:
  int num_points_longitudinal{0};         // > 0 for DCF=2
  int num_points_latitudinal{0};          // > 0 for DCF=2
  double grid_spacing_lon{0.0};           // > 0 for DCF=2
  double grid_spacing_lat{0.0};           // > 0 for DCF=2
  std::string start_sequence;             // Non-empty for DCF=2 (e.g. "0,0")
  bool bbox_valid{true};                  // west < east && south < north
  // DCF=8 Fixed Stations Stationwise Time Series fields:
  std::string station_identification;     // Non-empty for DCF=8
  std::string station_name;               // Non-empty for DCF=8
  bool positioning_present{true};         // Required true for DCF=8
  int station_time_series_count{0};       // > 0 for DCF=8
};

struct S4vValueTrendCheck {
  std::string check_id;
  std::string dataset_id;
  double prev_height_m{0.0};
  double curr_height_m{0.0};
  double min_dataset_height{0.0};
  double max_dataset_height{0.0};
  int interval_minutes{60};               // > 0
  double trend_threshold_mph{0.2};        // > 0
  int observed_trend_code{3};             // Must be 0..3
  bool has_uncertainty_band{true};
  double uncertainty_m{0.05};             // >= 0.0 or exact fill -1.0
};

struct S4vScenario {
  std::string scenario_name;
  std::vector<S4vMetadataCheck> metadata_checks;
  std::vector<S4vDcfStructureCheck> dcf_checks;
  std::vector<S4vValueTrendCheck> value_trend_checks;
};

struct S4vValidationIssue {
  S4vIssueSeverity severity{S4vIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S104DcfValidationReport {
  S4vVerdict verdict{S4vVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int metadata_check_count{0};
  int dcf_check_count{0};
  int value_trend_check_count{0};
  int non_standard_dcf_fallback_count{0};
  int uncertainty_unknown_count{0};
  int trend_mismatch_warning_count{0};
  std::vector<S4vValidationIssue> issues;
};

const char* s4v_verdict_name(S4vVerdict v);
const char* s4v_dynamicity_name(int d);
const char* s4v_trend_name(int t);
S4vScenario builtin_s104_dcf_validation_scenario();
S104DcfValidationReport evaluate_s104_dcf_validation(const S4vScenario& scenario);
bool parse_s104_dcf_validation_ini(std::string_view text, S4vScenario& out, std::string& error);
bool load_s104_dcf_validation_file(const std::string& path, S4vScenario& out, std::string& error);
std::string format_s104_dcf_validation_summary(const S104DcfValidationReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `dataset_id`。
2. **`MetadataContractViolation`**（S-104 Table 12-1/12-2/12-3 & S-158:104）：
   - `product_specification != "INT.IHO.S-104.2.0"`；
   - `vertical_datum <= 0` 或 `horizontal_crs.empty()`；
   - `issue_date` 非 8 位 `YYYYMMDD` 或 `issue_time` 非 `HHMMSSZ`；
   - `water_level_trend_threshold <= 0.0`、`data_dynamicity < 1 || data_dynamicity > 4`、`trend_interval_minutes <= 0`、`time_record_interval_seconds <= 0`；
   - `min_dataset_height > max_dataset_height` 或 `!timestamps_monotonic`。
3. **`DcfStructureViolation`**（Part 10c `DCF=2` / `DCF=8`）：
   - `DCF=2`：`num_points_longitudinal <= 0 || num_points_latitudinal <= 0 || grid_spacing_lon <= 0.0 || grid_spacing_lat <= 0.0 || start_sequence.empty() || !bbox_valid`；
   - `DCF=8`：`station_identification.empty() || station_name.empty() || !positioning_present || station_time_series_count <= 0`；
   - 其他 DCF（如 `DCF=1/3/4/5/6/7`）且 `!degraded_fallback_reported` 判 `Invalid`（拒载）。
4. **`HeightOrTrendDomainViolation`**（Table 12-9）：
   - `interval_minutes <= 0 || trend_threshold_mph <= 0.0`；
   - `curr_height_m < min_dataset_height - 1e-6 || curr_height_m > max_dataset_height + 1e-6` 或物理越界（`< -100.0 || > 100.0`）；
   - `observed_trend_code < 0 || observed_trend_code > 3`。
5. **`UncertaintyDomainViolation`**（Band 3）：
   - `has_uncertainty_band == true` 且 `uncertainty_m < 0.0` 且不等于约定填充值 `-1.0`（`std::fabs(uncertainty_m - (-1.0)) > 1e-6`）判 `Invalid`。

### 3.2 冻结的三类 `Warning` 规则
1. **`NonStandardDcfDegradedFallback`（`Warning`）**：收到 S-104 Ed. 2.0.0 范围外的 DCF（如 `DCF=3`），系统已合规拒载标准解析并输出降级告警（`degraded_fallback_reported == true`）。
2. **`UncertaintyMissingOrUnknownFill`（`Warning`）**：可选 Band 3 `uncertainty` 缺省（`!has_uncertainty_band`）或采用未知填充值 `-1.0`。
3. **`TrendHeightRateMismatch`（`Warning`）**：按 `dh_dt = (curr_height_m - prev_height_m) / (interval_minutes / 60.0)` 与 `trend_threshold_mph` 推导期望趋势（`> +thr` → `Increasing(2)`，`< -thr` → `Decreasing(1)`，其余 `Steady(3)`），当 `observed_trend_code != 0` 且与推导趋势不一致时产出 `Warning`。

### 3.3 内置参考套件
`builtin_s104_dcf_validation_scenario()` 覆盖 S-104 Ed. 2.0.0 全场景：
- `DCF=2` Regular Grid 与 `DCF=8` Fixed Stations 必填元数据（覆盖 `dataDynamicity` 1–4）；
- `DCF=2` 网格结构、`DCF=8` 固定站点时序结构，以及非标准 `DCF=3` 降级告警；
- Band 1/2/3 一致正例（Increasing/Decreasing/Steady）、缺省/填充 `-1.0` 不确定度告警、以及 `dh/dt` 趋势边界不一致告警；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s104_dcf_validation` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[metadata]`、`[dcf]`、`[value_trend]`；
- 未知节名或非法布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--s104-dcf-validation <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-s104-dcf-validation`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `S-104 Ed.2 DCF & Trend (S-158:104)`；快捷键 **`Ctrl+Shift+Alt+I`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_s104_dcf_validation$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_S104_DCF_VALIDATION_OUT_DIR`** 导出 4 张 `1280×800` PNG：`s4v_default_off.png`、`s4v_day_panel.png`、`s4v_dusk_panel.png`、`s4v_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s104_dcf_validation` 覆盖全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_s104_dcf_validation` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **219/219 Passed**，既有 217 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
