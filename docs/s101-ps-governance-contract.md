# `IHO-S101-PS-GOVERNANCE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S101-PS-GOVERNANCE`
- **规范依据**：**IHO S-101 Electronic Navigational Chart Product Specification Edition 2.0.0（December 2024）** §4.3.2.1.1（Skin of the Earth）、§4.5.3（多 `DataCoverage` 与 `drawingIndex` / `optimumDisplayScale`）、§4.5.4（数据集体积硬限）、§4.6 & §12.1.2（14 档离散 `minimumDisplayScale`、同区比例尺区间与 MSVS 超比例尺指示）、§4.8.1（S-100 Level 3a 几何约束）、§12.1.2.3–§12.1.2.4（`S100_Purpose` 与 `S100_TemporalExtent`）
- **基线提交**：`origin/main` = `8b6db6b7a286bd1ce854a2635272790cd255158f`（`IHO-S102-TILING-GOVERNANCE` 正式 Closed，CI `53097578241` 双绿：Ubuntu 225/225、Windows 220/220）
- **输入 BRIEF**：`/workspace/research/iho-s101-ed2-ps-governance/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，路线 1 第 5 刀；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 S-101 ISO 8211 解析、FC/PC/Lua Portrayal、`scale_filter.*`、`scale_nav_purpose.*`、`overscale_nodata.*`、`largest_scale_hazards.*`、`enc_viewing_groups.*`、`s102_tiling_governance.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/s101_ps_governance.hpp`
  - `src/core/s101_ps_governance.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_s101_ps_governance.cpp` → CTest **`s101_ps_governance`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_s101_ps_governance.cpp` → CTest **`viewer_s101_ps_governance`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_s101_ps_governance$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、既有 S-101 解析/Portrayal/碰撞模块、`scale_filter.*`、`scale_nav_purpose.*`、`overscale_nodata.*`、`largest_scale_hazards.*`、`enc_viewing_groups.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 225 项 CTest 零回归**（Ubuntu 225 / Windows 220），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/s101_ps_governance.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class S1pIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class S1pVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };

struct S1pDatasetMetaCheck {
  std::string check_id;
  std::string dataset_id;
  int purpose{1};                        // S100_Purpose: 1..5 (1=newDataset,2=newEdition,3=update,4=reissue,5=cancellation)
  std::uint64_t size_bytes{0};           // Non-update <= 10485760 (10 MB); update <= 204800 (200 KB), > 51200 (50 KB) => Warning
  bool has_temporal_extent{false};
  std::string time_instant_begin;        // ISO-8601 UTC; when has_temporal_extent, at least one of begin/end non-empty
  std::string time_instant_end;          // If both non-empty, time_instant_begin <= time_instant_end
};

struct S1pDataCoverageCheck {
  std::string check_id;
  std::string dataset_id;
  std::string coverage_id;
  std::string region_id;                 // Geographic region grouping for cross-dataset scale overlap/gap checks
  int maximum_display_scale{0};          // > 0
  int optimum_display_scale{0};          // > 0; must satisfy maximum <= optimum
  int minimum_display_scale{0};          // 0 (NULL) or one of the 14 S-101 discrete scales; if > 0, optimum <= minimum
  int drawing_index{0};                  // Optional (0 = unset); consistent across DataCoverage in same dataset
  int dataset_optimum_display_scale{0};  // Must equal min(optimum_display_scale) across DataCoverage in same dataset
  bool larger_scale_available{false};    // Larger-scale dataset available at own-ship position
};

struct S1pGeometrySkinCheck {
  std::string check_id;
  std::string dataset_id;
  std::string feature_class;             // Group 1 Skin of the Earth: DepthArea, DredgedArea, LandArea, UnsurveyedArea, DockArea, LockBasin
  bool is_group1_skin{true};
  bool curve_endpoints_valid{true};
  bool curve_self_intersecting{false};
  bool exterior_ring_closed{true};
  bool interior_holes_contained{true};
  bool interior_holes_disjoint{true};
  bool skin_has_uncovered_gap{false};
  bool skin_has_group1_overlap{false};
};

struct S1pScenario {
  std::string scenario_name;
  int msvs_scale{22000};                 // Mariner Selected Viewing Scale denominator (> 0)
  std::vector<S1pDatasetMetaCheck> dataset_checks;
  std::vector<S1pDataCoverageCheck> coverage_checks;
  std::vector<S1pGeometrySkinCheck> geometry_checks;
};

struct S1pValidationIssue {
  S1pIssueSeverity severity{S1pIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct S101PsGovernanceReport {
  S1pVerdict verdict{S1pVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int msvs_scale{0};
  int dataset_check_count{0};
  int coverage_check_count{0};
  int geometry_check_count{0};
  int overscale_count{0};
  int severe_overscale_count{0};
  int larger_scale_available_count{0};
  int update_size_warning_count{0};
  int scale_gap_warning_count{0};
  int overscale_warning_count{0};
  std::vector<S1pValidationIssue> issues;
};

const char* s1p_verdict_name(S1pVerdict v);
bool s1p_is_valid_minimum_display_scale(int scale);
bool s1p_is_group1_skin_feature_class(std::string_view feature_class);
S1pScenario builtin_s101_ps_governance_scenario();
S101PsGovernanceReport evaluate_s101_ps_governance(const S1pScenario& scenario);
bool parse_s101_ps_governance_ini(std::string_view text, S1pScenario& out, std::string& error);
bool load_s101_ps_governance_file(const std::string& path, S1pScenario& out, std::string& error);
std::string format_s101_ps_governance_summary(const S101PsGovernanceReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `dataset_id`/`coverage_id`/`region_id`/`feature_class`；`msvs_scale <= 0`。
2. **`DatasetSizePurposeOrTemporalViolation`**（§4.5.4 / §12.1.2.3–4）：
   - `purpose < 1 || purpose > 5`；
   - 非更新数据集（`purpose != 3`）`size_bytes > 10485760`（10 MB）；
   - 更新数据集（`purpose == 3`）`size_bytes > 204800`（200 KB）；
   - `has_temporal_extent == true` 且 `time_instant_begin` 与 `time_instant_end` 均为空，或两者均非空且 `time_instant_begin > time_instant_end`。
3. **`DataCoverageScaleOrConsistencyViolation`**（§4.5.3 / §4.6）：
   - `maximum_display_scale <= 0 || optimum_display_scale <= 0`；
   - `minimum_display_scale != 0` 且不在 S-101 14 档离散枚举 `{2000, 3000, 4000, 8000, 12000, 22000, 45000, 90000, 180000, 350000, 700000, 1500000, 3500000, 10000000}` 中；
   - `maximum_display_scale > optimum_display_scale`，或（`minimum_display_scale > 0` 时）`optimum_display_scale > minimum_display_scale`；
   - 同 `dataset_id` 下多个 `DataCoverage` 的 `minimum_display_scale` 不一致、已填 `drawing_index`（`> 0`）不一致，或 `dataset_optimum_display_scale` 不等于该数据集全部 `DataCoverage` 的最小 `optimum_display_scale`（最大比例尺）。
4. **`RegionScaleRangeOverlapViolation`**（§4.6）：
   - 同 `region_id` 内不同 `dataset_id` 的有效比例尺区间 `[dataset_optimum, dataset_minimum]`（`minimum > 0`）发生严格内部重叠（`std::max(optA, optB) < std::min(minA, minB)`）判 `Invalid`（仅端点相接如 `[22000, 45000]` 与 `[45000, 90000]` 为合法连续过渡）。
5. **`Level3aGeometryOrSkinViolation`**（§4.8.1 / §4.3.2.1.1）：
   - `!curve_endpoints_valid || curve_self_intersecting || !exterior_ring_closed || !interior_holes_contained || !interior_holes_disjoint`；
   - `is_group1_skin == true` 且 `feature_class` 不属于 S-101 Group 1 集合 `{DepthArea, DredgedArea, LandArea, UnsurveyedArea, DockArea, LockBasin}`，或 `skin_has_uncovered_gap || skin_has_group1_overlap`。

### 3.2 冻结的三类 `Warning` 规则
1. **`UpdateDatasetSizeAdvisory`（`Warning`）**：更新数据集（`purpose == 3`）体积介于 `50 KB`–`200 KB`（`51200 < size_bytes && size_bytes <= 204800`）。
2. **`NonContiguousScaleRangeGap`（`Warning`）**：同 `region_id` 内不同数据集按比例尺区间排序后，相邻区间存在非连续空档（`prev_max_denom < next_min_denom`）。
3. **`MsvsOverscaleOrLargerScaleAdvisory`（`Warning`）**：针对有效 `DataCoverage` 评估 `msvs_scale`：
   - `msvs_scale < optimum_display_scale` 触发超比例尺因子指示（`overscale_count++`）；
   - `msvs_scale < maximum_display_scale` 触发严重超比例尺（overscale factor + pattern）告警（`severe_overscale_count++`）；
   - `larger_scale_available == true` 产出更大比例尺可用指示（`larger_scale_available_count++`）；
   - 以上任一触发均记录本 `Warning` 并递增 `overscale_warning_count`。

### 3.3 内置参考套件
`builtin_s101_ps_governance_scenario()` 覆盖 S-101 Ed. 2.0.0 全场景：
- 基础数据集（`purpose=1`，`<= 10 MB`，含合法 `S100_TemporalExtent`）与更新数据集（`purpose=3`，`120 KB`，触发 `UpdateDatasetSizeAdvisory`）；
- 同数据集多 `DataCoverage`（`minimumDisplayScale`、`drawingIndex` 与数据集 `optimumDisplayScale` 完全一致）及同区域非连续比例尺区间（触发 `NonContiguousScaleRangeGap`）；
- MSVS 超比例尺 / 严重超比例尺（overscale factor + pattern）与更大比例尺可用指示（触发 `MsvsOverscaleOrLargerScaleAdvisory`）；
- Level 3a 几何闭合无自交、内洞合法与 Group 1 Skin of the Earth（`DepthArea` / `LandArea`）完整无缝拼铺；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s101_ps_governance` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[dataset]`、`[coverage]`、`[geometry]`；
- 未知节名或非法布尔/整数返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--s101-ps-governance <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-s101-ps-governance`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `S-101 Ed.2 PS Governance`；快捷键 **`Ctrl+Shift+Alt+M`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_s101_ps_governance$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_S101_PS_GOVERNANCE_OUT_DIR`** 导出 4 张 `1280×800` PNG：`s1p_default_off.png`、`s1p_day_panel.png`、`s1p_dusk_panel.png`、`s1p_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s101_ps_governance` 覆盖全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_s101_ps_governance` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **227/227 Passed**（Windows 222/222），既有 225 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
