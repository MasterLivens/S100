# `IHO-S102-TILING-GOVERNANCE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S102-TILING-GOVERNANCE`
- **规范依据**：**IHO S-102 Edition 3.0.0（基于 S-100 Ed. 5.2.0）** *Bathymetric Surface Product Specification*、**IHO S-102 Portrayal Catalogue 3.0.0**、**IHO S-44 Edition 6.2.0**
- **基线提交**：`origin/main` = `bc000f56683ee6d1d3f6b807e51ba0f6668fb47b`（`IHO-S124-GML-GOVERNANCE` 正式 Closed，CI `53091983751` 双绿：Ubuntu 223/223、Windows 218/218）
- **输入 BRIEF**：`/workspace/research/iho-s102-ed3-tiling-governance/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，路线 1 第 4 刀；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `coverage.*`、既有 6 份 `docs/s102-*.md`、`s124_gml_governance.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/s102_tiling_governance.hpp`
  - `src/core/s102_tiling_governance.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_s102_tiling_governance.cpp` → CTest **`s102_tiling_governance`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_s102_tiling_governance.cpp` → CTest **`viewer_s102_tiling_governance`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_s102_tiling_governance$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`coverage.*`、既有 6 份 `docs/s102-*.md`、`s124_gml_governance.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 223 项 CTest 零回归**（Ubuntu 223 / Windows 218），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/s102_tiling_governance.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class S2tIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S2tVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct S2tCoverageInstanceCheck {
  std::string check_id;
  std::string dataset_id;
  std::string product_specification;      // Must be "INT.IHO.S-102.3.0"
  int instance_index{1};                  // BathymetryCoverage.XX >= 1
  std::string horizontal_crs;             // Non-empty (e.g. "EPSG:4326")
  int vertical_datum{12};                 // Valid S-100 vertical datum: 1..30 or 44
  bool positive_down_depth{true};         // Must be true (elevation positive-up rejected)
  double min_depth_m{0.0};
  double max_depth_m{20.0};               // Must satisfy min_depth_m <= max_depth_m
  bool has_uncertainty_band{true};
  bool uncertainty_all_nodata{false};     // Missing or all-nodata => Warning
  double min_uncertainty_m{0.1};          // >= 0.0 or fill -1.0 (negative non-fill => Invalid)
};

struct S2tQobcRatCheck {
  std::string check_id;
  std::string dataset_id;
  std::string group_name;                 // "QualityOfBathymetryCoverage" (Ed.3) or legacy "QualityOfSurvey" (Warning)
  std::vector<int> rat_ids;               // Valid non-empty unique positive IDs in featureAttributeTable
  std::vector<int> raster_quality_codes;  // Every non-zero code must exist in rat_ids
  bool rat_required_columns_present{true};// id, dataAssessment, featuresDetected, fullSeafloorCoverageAchieved, bathyCoverage, zoneOfConfidence, verticalUncertainty, horizontalPositionUncertainty
  bool pc3_coverage_fill_aligned{true};   // BathymetryCoverage CoverageFill -> LookupEntry
  bool pc3_qobc_null_instruction{true};   // QualityOfBathymetryCoverage -> nullInstruction
};

struct S2tTilePyramidCheck {
  std::string check_id;
  std::string tile_id;                    // Unique non-empty
  int lod_level{0};                       // >= 0
  double resolution_m{1.0};               // > 0.0; strictly increasing across lod_level
  int grid_cols{256};                     // > 0
  int grid_rows{256};                     // > 0
  double estimated_mb{4.0};               // >= 0.0
  double viewport_scale{25000.0};         // > 0.0
  bool active_in_viewport{true};
};

struct S2tScenario {
  std::string scenario_name;
  int max_resident_tiles{16};             // > 0
  double memory_budget_mb{128.0};         // > 0.0
  bool eviction_or_lod_downgrade_active{false};
  std::vector<S2tCoverageInstanceCheck> coverage_checks;
  std::vector<S2tQobcRatCheck> qobc_checks;
  std::vector<S2tTilePyramidCheck> tile_checks;
};

struct S2tValidationIssue {
  S2tIssueSeverity severity{S2tIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S102TilingGovernanceReport {
  S2tVerdict verdict{S2tVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int coverage_check_count{0};
  int qobc_check_count{0};
  int tile_check_count{0};
  int active_tile_count{0};
  double active_memory_mb{0.0};
  int uncertainty_warning_count{0};
  int legacy_qos_warning_count{0};
  int budget_overrun_warning_count{0};
  std::vector<S2tValidationIssue> issues;
};

const char* s2t_verdict_name(S2tVerdict v);
S2tScenario builtin_s102_tiling_governance_scenario();
S102TilingGovernanceReport evaluate_s102_tiling_governance(const S2tScenario& scenario);
bool parse_s102_tiling_governance_ini(std::string_view text, S2tScenario& out, std::string& error);
bool load_s102_tiling_governance_file(const std::string& path, S2tScenario& out, std::string& error);
std::string format_s102_tiling_governance_summary(const S102TilingGovernanceReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `dataset_id`/`tile_id`；重复 `tile_id`；`max_resident_tiles <= 0` 或 `memory_budget_mb <= 0.0`。
2. **`CoverageMetadataOrDepthViolation`**（S-102 Ed. 3.0.0）：
   - `product_specification != "INT.IHO.S-102.3.0"`、`instance_index < 1`、`horizontal_crs.empty()`；
   - `vertical_datum` 不在 `1..30` 且不等于 `44`；
   - `!positive_down_depth` 或 `min_depth_m > max_depth_m`；
   - `has_uncertainty_band && !uncertainty_all_nodata && min_uncertainty_m < 0.0 && std::fabs(min_uncertainty_m - (-1.0)) > 1e-6`。
3. **`QobcRatOrPc3Violation`**（QoBC RAT & PC 3.0.0）：
   - `group_name` 非 `"QualityOfBathymetryCoverage"` 且非 `"QualityOfSurvey"`；
   - `!rat_required_columns_present`、`rat_ids.empty()`、或任一非 0 `raster_quality_codes` 在 `rat_ids` 中找不到对应 `id`（孤立质量码）；
   - `!pc3_coverage_fill_aligned` 或 `!pc3_qobc_null_instruction`。
4. **`TileStructureViolation`**：
   - `lod_level < 0 || resolution_m <= 0.0 || grid_cols <= 0 || grid_rows <= 0 || estimated_mb < 0.0 || viewport_scale <= 0.0`。
5. **`LodMonotonicityViolation`**：
   - 按 `lod_level` 分组比较：任一较粗层级（`lod_b > lod_a`）的最大或最小分辨率不大于较细层级（即 `res(lod_b) <= res(lod_a)`）判 `Invalid`。

### 3.2 冻结的三类 `Warning` 规则
1. **`UncertaintyMissingOrAllNodata`（`Warning`）**：可选 Band 2 `uncertainty` 缺省（`!has_uncertainty_band`）或全为未定填充值（`uncertainty_all_nodata == true`）。
2. **`LegacyQualityOfSurveyGroupName`（`Warning`）**：Ed. 3.0.0 数据集仍沿用旧版组名 `"QualityOfSurvey"`，提示兼容迁移至 `"QualityOfBathymetryCoverage"`。
3. **`TileMemoryOrCountBudgetExceeded`（`Warning`）**：视口活跃瓦片数 `active_tile_count > max_resident_tiles` 或 `active_memory_mb > memory_budget_mb` 且 `!eviction_or_lod_downgrade_active`。

### 3.3 内置参考套件
`builtin_s102_tiling_governance_scenario()` 覆盖 S-102 Ed. 3.0.0 全场景：
- 多实例 `BathymetryCoverage.01`（`verticalDatum=12` 带不确定度）与 `BathymetryCoverage.02`（`verticalDatum=44` 缺省不确定度治理告警）；
- `QualityOfBathymetryCoverage` RAT 完整匹配 + PC 3.0.0 对齐，以及旧版 `QualityOfSurvey` 迁移兼容告警；
- `LOD 0/1/2` 分辨率严格单调递增（`1.0m → 4.0m → 16.0m`）多分辨率瓦片与超预算未降级告警；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s102_tiling_governance` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[coverage]`、`[qobc]`、`[tile]`；逗号分隔整数列表（`rat_ids`、`raster_quality_codes`）自动去首尾空白；
- 未知节名或非法布尔/数值返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--s102-tiling-governance <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-s102-tiling-governance`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `S-102 Ed.3 QoBC & Tiling`；快捷键 **`Ctrl+Shift+Alt+L`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_s102_tiling_governance$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_S102_TILING_GOVERNANCE_OUT_DIR`** 导出 4 张 `1280×800` PNG：`s2t_default_off.png`、`s2t_day_panel.png`、`s2t_dusk_panel.png`、`s2t_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s102_tiling_governance` 覆盖全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_s102_tiling_governance` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **225/225 Passed**，既有 223 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
