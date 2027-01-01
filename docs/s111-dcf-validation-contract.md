# `IHO-S111-DCF-VALIDATION` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S111-DCF-VALIDATION`
- **规范依据**：**IHO S-111 Edition 2.0.0（2024-12-27，基于 S-100 Ed. 5.2.0）** *Surface Currents*（Table 4-1 / 10-1 / 12-1 / 12-2 / 12-3 / 12-4）、**IHO S-158:111 Edition 1.0.0** *S-111 Validation Checks*、**IHO S-100 Edition 5.2.0 Part 10c**（`DCF=1` Fixed Stations、`DCF=2` Regular Grid、`DCF=3` Ungeorectified Grid/Point Set、`DCF=4` Moving Platform、`DCF=8` Fixed Stations Stationwise Time Series）
- **基线提交**：`origin/main` = `1cb41bacb3116e6d25dd3cdcbbdfa31734b17a55`（`IHO-S104-DCF-VALIDATION` 正式 Closed，CI `53082591049` 双绿：Ubuntu 219/219、Windows 214/214）
- **输入 BRIEF**：`/workspace/research/iho-s111-ed2-dcf-validation/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，路线 1 第 2 刀；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `current.*`、`docs/s111-contract.md`、`s104_dcf_validation.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/s111_dcf_validation.hpp`
  - `src/core/s111_dcf_validation.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_s111_dcf_validation.cpp` → CTest **`s111_dcf_validation`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_s111_dcf_validation.cpp` → CTest **`viewer_s111_dcf_validation`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_s111_dcf_validation$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`current.*`、`docs/s111-contract.md`、`s104_dcf_validation.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 219 项 CTest 零回归**（Ubuntu 219 / Windows 214），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/s111_dcf_validation.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class S1vIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S1vVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct S1vMetadataCheck {
  std::string check_id;
  std::string dataset_id;
  std::string product_specification;      // Must be "INT.IHO.S-111.2.0"
  int data_coding_format{2};              // Supported: 1, 2, 3, 4, 8
  std::string issue_date;                 // YYYYMMDD
  std::string issue_time;                 // HHMMSSZ
  std::string horizontal_crs;             // e.g. "EPSG:4326"
  int depth_type_index{1};                // 1=heightOrDepth (vertical_datum required), 2=layerAverage
  int vertical_datum{12};                 // Required > 0 when depth_type_index == 1
  double surface_current_depth_m{5.0};
  int data_dynamicity{1};                 // Valid 1..10
  double min_dataset_speed_kn{0.0};       // >= 0.0
  double max_dataset_speed_kn{3.0};       // >= min_dataset_speed_kn
  int time_record_interval_seconds{3600}; // > 0
  bool timestamps_monotonic{true};
  double horiz_pos_uncertainty_m{-1.0};   // >= 0.0 or fill -1.0
  double vert_uncertainty_m{-1.0};        // >= 0.0 or fill -1.0
  double time_uncertainty_s{-1.0};        // >= 0.0 or fill -1.0
};

struct S1vDcfStructureCheck {
  std::string check_id;
  std::string dataset_id;
  int data_coding_format{2};              // 1, 2, 3, 4, 8; other DCF rejected unless degraded_fallback_reported
  bool degraded_fallback_reported{false}; // Non-standard DCF: false => Invalid, true => Warning
  int instance_index{1};                  // SurfaceCurrent.XX >= 1 (multi-instance support)
  int node_or_station_count{0};           // > 0 for DCF=1/3/4/8
  // DCF=2 Regular Grid:
  int num_points_lon{0};                  // > 0 for DCF=2
  int num_points_lat{0};                  // > 0 for DCF=2
  double grid_spacing_lon{0.0};           // > 0 for DCF=2
  double grid_spacing_lat{0.0};           // > 0 for DCF=2
  // DCF=3 Ungeorectified Grid/Point Set:
  int common_point_rule{3};               // Required 3 for DCF=3
  int interpolation_type{10};             // Required 10 for DCF=3
  bool has_1d_compound_values{true};      // Required true for DCF=3
};

struct S1vVectorGovernanceCheck {
  std::string check_id;
  std::string dataset_id;
  double speed_kn{0.0};                   // >= 0.0 and within [min_speed_kn, max_speed_kn]
  double min_speed_kn{0.0};
  double max_speed_kn{5.0};
  double direction_deg{0.0};              // [0.0, 360.0)
  bool has_speed_uncertainty{true};
  double speed_uncertainty_kn{0.1};       // >= 0.0 or fill -1.0
  bool has_direction_uncertainty{true};
  double direction_uncertainty_deg{5.0};  // [0.0, 180.0] or fill -1.0
  std::string observed_symbol_code;       // Must match expected SCAROW01..SCAROW09 band
  double screen_spacing_mm{10.0};         // > 0
  double min_required_spacing_mm{8.0};    // > 0
  bool thinning_applied{true};            // If screen_spacing_mm < min_required_spacing_mm && !thinning_applied => Warning
};

struct S1vScenario {
  std::string scenario_name;
  std::vector<S1vMetadataCheck> metadata_checks;
  std::vector<S1vDcfStructureCheck> dcf_checks;
  std::vector<S1vVectorGovernanceCheck> vector_checks;
};

struct S1vValidationIssue {
  S1vIssueSeverity severity{S1vIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S111DcfValidationReport {
  S1vVerdict verdict{S1vVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int metadata_check_count{0};
  int dcf_check_count{0};
  int vector_check_count{0};
  int non_standard_dcf_fallback_count{0};
  int uncertainty_unknown_count{0};
  int dense_overlap_warning_count{0};
  std::vector<S1vValidationIssue> issues;
};

const char* s1v_verdict_name(S1vVerdict v);
const char* s1v_expected_scarow_symbol(double speed_kn);
S1vScenario builtin_s111_dcf_validation_scenario();
S111DcfValidationReport evaluate_s111_dcf_validation(const S1vScenario& scenario);
bool parse_s111_dcf_validation_ini(std::string_view text, S1vScenario& out, std::string& error);
bool load_s111_dcf_validation_file(const std::string& path, S1vScenario& out, std::string& error);
std::string format_s111_dcf_validation_summary(const S111DcfValidationReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `SCAROW01..09` 流速分档映射（`s1v_expected_scarow_symbol`）
- `< 0.5` → `"SCAROW01"`；`[0.5, 1.0)` → `"SCAROW02"`；`[1.0, 2.0)` → `"SCAROW03"`；`[2.0, 3.0)` → `"SCAROW04"`；`[3.0, 5.0)` → `"SCAROW05"`；`[5.0, 7.0)` → `"SCAROW06"`；`[7.0, 10.0)` → `"SCAROW07"`；`[10.0, 13.0)` → `"SCAROW08"`；`>= 13.0` → `"SCAROW09"`。

### 3.2 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `dataset_id`。
2. **`MetadataContractViolation`**（S-111 Table 12-1/12-2/12-3 & S-158:111）：
   - `product_specification != "INT.IHO.S-111.2.0"`；
   - `issue_date` 非 8 位 `YYYYMMDD`、`issue_time` 非 `HHMMSSZ`、或 `horizontal_crs.empty()`；
   - `depth_type_index` 非 `1` 或 `2`；当 `depth_type_index == 1` 时 `vertical_datum <= 0`；
   - `data_dynamicity < 1 || data_dynamicity > 10`；`min_dataset_speed_kn < 0.0 || min_dataset_speed_kn > max_dataset_speed_kn`；`time_record_interval_seconds <= 0` 或 `!timestamps_monotonic`；
   - 全局不确定度为非 `-1.0` 的负值。
3. **`DcfStructureViolation`**（Part 10c `DCF=1/2/3/4/8`）：
   - `instance_index < 1`；
   - `DCF=2`：`num_points_lon <= 0 || num_points_lat <= 0 || grid_spacing_lon <= 0.0 || grid_spacing_lat <= 0.0`；
   - `DCF=3`：`node_or_station_count <= 0 || common_point_rule != 3 || interpolation_type != 10 || !has_1d_compound_values`；
   - `DCF=1 / 4 / 8`：`node_or_station_count <= 0`；
   - 非支持 DCF（非 `1/2/3/4/8`）且 `!degraded_fallback_reported` 判 `Invalid`。
4. **`SpeedDirectionOrSymbolViolation`**（Band 1/2 & `SCAROW`）：
   - `speed_kn < 0.0 || speed_kn < min_speed_kn - 1e-6 || speed_kn > max_speed_kn + 1e-6`；
   - `direction_deg < 0.0 || direction_deg >= 360.0`；
   - `observed_symbol_code != s1v_expected_scarow_symbol(speed_kn)`；
   - `screen_spacing_mm <= 0.0 || min_required_spacing_mm <= 0.0`。
5. **`UncertaintyDomainViolation`**（Band 3/4）：
   - `has_speed_uncertainty && speed_uncertainty_kn < 0.0 && std::fabs(speed_uncertainty_kn - (-1.0)) > 1e-6`；
   - `has_direction_uncertainty && ((direction_uncertainty_deg < 0.0 && std::fabs(direction_uncertainty_deg - (-1.0)) > 1e-6) || direction_uncertainty_deg > 180.0)`。

### 3.3 冻结的三类 `Warning` 规则
1. **`NonStandardDcfDegradedFallback`（`Warning`）**：收到 S-111 Ed. 2.0.0 范围外的 DCF（如 `DCF=6`），系统已合规拒载标准解析并输出降级告警（`degraded_fallback_reported == true`）。
2. **`UncertaintyMissingOrUnknownFill`（`Warning`）**：可选 Band 3 `speedUncertainty` 或 Band 4 `directionUncertainty` 缺省或采用未知填充值 `-1.0`。
3. **`DenseVectorOverlapWithoutThinning`（`Warning`）**：流矢屏幕间距 `screen_spacing_mm < min_required_spacing_mm` 且未执行抽稀（`!thinning_applied`），存在流矢重叠风险。

### 3.4 内置参考套件
`builtin_s111_dcf_validation_scenario()` 覆盖 S-111 Ed. 2.0.0 全场景：
- `depthTypeIndex=1`（带 `verticalDatum`）与 `depthTypeIndex=2`（`layerAverage`）元数据；
- `DCF=1`、`DCF=2`（多实例 `SurfaceCurrent.01/.02`）、`DCF=3`（`commonPointRule=3` / `interpolationType=10`）、`DCF=4`、`DCF=8`，以及非标准 `DCF=6` 降级告警；
- `SCAROW` 分档一致正例、缺省/填充 `-1.0` 不确定度告警、高密未抽稀流矢重叠告警；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s111_dcf_validation` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[metadata]`、`[dcf]`、`[vector]`；
- 未知节名或非法布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--s111-dcf-validation <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-s111-dcf-validation`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `S-111 Ed.2 DCF & Thinning (S-158:111)`；快捷键 **`Ctrl+Shift+Alt+J`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_s111_dcf_validation$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_S111_DCF_VALIDATION_OUT_DIR`** 导出 4 张 `1280×800` PNG：`s1v_default_off.png`、`s1v_day_panel.png`、`s1v_dusk_panel.png`、`s1v_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s111_dcf_validation` 覆盖全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_s111_dcf_validation` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **221/221 Passed**，既有 219 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
