# `IHO-S164-POLAR-REGIONS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-POLAR-REGIONS`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 3.11 — *Display of ENC covering Polar Regions***（`§3.11.1` `PolarData1` 至 `85°` 海图显示、`§3.11.2` `PolarData2` 极端高纬与极点显示；援引 **IHO S-52 §10.1.10.2**；覆盖 `|lat| = 85°` 能力门禁、非极地 ECDIS `>85°` 严格抑制、WGS-84 Polar Stereographic 正/反算、子午线收敛角与极地超比例尺判定）
- **基线提交**：`origin/main` = `bb69edd049905f16a901871bd5be38bafef38ea4`（`IHO-S164-LARGEST-SCALE-HAZARDS` 正式 Closed，CI #231 `52699338965` 双绿：Ubuntu 163/163、Windows 158/158）
- **输入 BRIEF**：`/workspace/research/iho-s164-polar-regions/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `crs.*`/`projected_data.*`/`overscale_nodata.*`/`geodetic_accuracy.*` 覆盖 CRS 定义、常规投影参数、超比例尺遮罩与大地线解算；
- 本刀作为完全独立的正交模块落地 **IHO S-164 §3.11 极地海图显示能力门禁与 WGS-84 Polar Stereographic 投影评估核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不改主海图画布实时渲染投影）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/polar_regions.hpp`
  - `src/core/polar_regions.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_polar_regions.cpp` → CTest **`s164_polar_regions`**（原生；**临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_polar_regions.cpp` → CTest **`viewer_polar_regions`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_polar_regions$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `crs.*`、`projected_data.*`、`overscale_nodata.*`、`geodetic_accuracy.*`、`invalid_features.*`、`largest_scale_hazards.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 163 项 CTest 零回归**（Ubuntu 163 / Windows 158），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心常量、数据结构与公开 API（`include/s100/polar_regions.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
inline constexpr double kPolarLatitudeBoundaryDeg = 85.0;
inline constexpr double kExtremeConvergenceLatDeg = 89.0;
inline constexpr double kPolarRoundTripTolMeters = 0.5;

enum class PlIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class PlVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class PlProjection : std::uint8_t {
  Mercator = 1,
  PolarStereographicNorth = 2,
  PolarStereographicSouth = 3
};

struct PlXY {
  double x_m{0.0};
  double y_m{0.0};
};

struct PlLatLon {
  double lat_deg{0.0}; // [-90.0, 90.0]
  double lon_deg{0.0}; // [-180.0, 180.0]
};

struct PlViewportCase {
  std::string case_id;              // Required non-empty, unique
  std::string cell_id;              // e.g. "101AA00NPOL3.000"
  bool polar_capability{false};     // false = non-polar ECDIS; true = polar-capable ECDIS
  PlProjection projection{PlProjection::Mercator};
  double central_meridian_deg{0.0}; // [-180, 180], default 0.0
  double center_lat_deg{0.0};       // [-90, 90]
  double center_lon_deg{0.0};       // [-180, 180]
  double cell_min_lat_deg{0.0};     // [-90, 90]
  double cell_max_lat_deg{0.0};     // [-90, 90], cell_max_lat_deg >= cell_min_lat_deg
  int cell_max_display_scale{3000000}; // > 0
  int display_scale{3000000};          // > 0
  // Non-polar ECDIS >85° suppression state (true = compliant suppression above 85°)
  bool suppresses_above_85{true};
};

struct PlSuite {
  std::string suite_name;
  std::vector<PlViewportCase> cases;
};

struct PlCaseEvaluation {
  std::string case_id;
  std::string cell_id;
  PlVerdict verdict{PlVerdict::Valid};
  PlProjection projection{PlProjection::Mercator};
  bool display_suppressed{false};
  bool boundary_clipped{false};
  PlXY projected_center;
  double round_trip_error_m{0.0};
  double meridian_convergence_deg{0.0}; // Grid north vs true north offset
  double overscale_factor{1.0};
  bool overscale_active{false};
};

struct PlValidationIssue {
  PlIssueSeverity severity{PlIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct PolarRegionsReport {
  PlVerdict verdict{PlVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  int total_cases{0};
  int polar_capable_cases{0};
  int suppressed_cases{0};
  int overscale_cases{0};
  std::string suite_name;
  std::vector<PlCaseEvaluation> evaluations;
  std::vector<PlValidationIssue> issues;
};

const char* pl_verdict_name(PlVerdict v);
const char* pl_projection_name(PlProjection p);

// WGS-84 ellipsoidal Polar Stereographic (k0 = 0.994 or 1.0 at pole; use k0 = 1.0 at ±90°
// so pole maps to (0, 0) cleanly with zero singularity)
bool polar_stereographic_forward(double lat_deg, double lon_deg,
                                 bool north_pole, double central_meridian_deg,
                                 PlXY& out, std::string& error);
bool polar_stereographic_inverse(double x_m, double y_m,
                                 bool north_pole, double central_meridian_deg,
                                 PlLatLon& out, std::string& error);

// WGS-84 Mercator forward/inverse (strictly for |lat| <= 85°)
bool mercator_forward(double lat_deg, double lon_deg, double central_meridian_deg,
                      PlXY& out, std::string& error);
bool mercator_inverse(double x_m, double y_m, double central_meridian_deg,
                      PlLatLon& out, std::string& error);

// Meridian convergence (degrees, normalized to (-180, 180]):
// North Pole: +(lon - central_meridian); South Pole: -(lon - central_meridian); Mercator: 0.0
double polar_meridian_convergence_deg(PlProjection proj, double lon_deg,
                                      double central_meridian_deg);

PlSuite builtin_s164_polar_regions_suite();
PolarRegionsReport evaluate_polar_regions(const PlSuite& suite);
bool parse_polar_regions_ini(std::string_view text, PlSuite& out, std::string& error);
bool load_polar_regions_file(const std::string& path, PlSuite& out, std::string& error);
std::string format_polar_regions_summary(const PolarRegionsReport& report);
```

---

## 3. 极地投影数学、能力门禁与确定性校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 投影数学要求（纯 C++17，WGS-84 `a = 6378137.0 m`, `1/f = 298.257223563`）
- **Polar Stereographic（北极 / 南极）**：采用 WGS-84 椭球极方位球面投影（极点比例因子 `k0 = 1.0`）：
  - 北极点 `+90°` 与南极点 `-90°` 严格映射至 `(0.0, 0.0)`，无奇异点、无 NaN/Inf；
  - 反算 `(0.0, 0.0)` 返回 `(±90.0°, central_meridian_deg)`；
  - `|lat| >= 85°` 范围内正反算往返误差严格 `<= 0.5 m`（椭球公式实际达亚毫米级）。
- **Mercator**：严格限定 `|lat| <= 85.0°`，超过 `85.0°` 返回 `false` 并报错。
- **超比例尺判定**：`overscale_factor = static_cast<double>(cell_max_display_scale) / static_cast<double>(display_scale)`；当 `display_scale < cell_max_display_scale`（`overscale_factor > 1.0`）时 `overscale_active = true`。

### 3.2 `Invalid` 硬性规则
1. **`InvalidSuite`**：`cases` 为空、`case_id` 为空或重复。
2. **`InvalidInput`**：坐标越界/NaN、`cell_max_lat_deg < cell_min_lat_deg`、或 `cell_max_display_scale <= 0` / `display_scale <= 0`。
3. **`MercatorAbove85Violation`**：`projection == Mercator` 且 `|center_lat_deg| > 85.0°`（或非极地抑制关闭时允许 Mercator 显示超过 `85°`）。
4. **`UnapprovedPolarDisplayViolation`**：`polar_capability == false` 且（`|center_lat_deg| > 85.0°` 或图幅延伸至 `|lat| > 85.0°`）且 `suppresses_above_85 == false`。
5. **`ProjectionHemisphereMismatch`**：`PolarStereographicNorth` 用于南半球视口（`center_lat_deg < 0`）或 `PolarStereographicSouth` 用于北半球视口（`center_lat_deg > 0`）。
6. **`ProjectionRoundTripFailure`**：正/反算失败、输出非有限数或往返误差 `> 0.5 m`。

### 3.3 冻结的三类 `Warning` 规则
1. **`PolarBoundaryClipped`（`Warning`）**：`polar_capability == false`、`suppresses_above_85 == true` 且图幅覆盖超过 `85°`（或视口位于 `>85°` 被合规抑制），提示操作员 `>85°` 区域已被抑制/裁剪。
2. **`PolarOverscaleActive`（`Warning`）**：极地视口中 `overscale_active == true`（如 `1:500,000` 查看 `1:3,000,000` 的 `101AA00NPOL3.000`，`overscale_factor = 6.0x`）。
3. **`ExtremeHighLatitudeConvergence`（`Warning`）**：极地能力视口中心 `|center_lat_deg| >= 89.0°` 且未抑制（网格北与真北子午线收敛角快速变化提示）。

### 3.4 内置参考套件 `builtin_s164_polar_regions_suite()`
内置涵盖 `PolarData1`（`101AA00NPOL3.000` 1:3,000,000 与 `85°00'N 25°00'E` 1:500,000 非极地边界裁剪/抑制）与 `PolarData2`（`90°00'N 0°00'E` 北极点、`89°22'N 90°00'E` 极端高纬、`85°00'N 25°00'E` 极地投影 1:500,000 超比例尺），校验总判为 `Warning`（`invalid_count == 0`）。

---

## 4. UTF-8 INI 配置格式（`parse_polar_regions_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[suite]`（`name`）与可重复 `[case]`（`id`、`cell_id`、`polar_capability`、`projection` = `Mercator`/`PolarStereographicNorth`/`PolarStereographicSouth`、`central_meridian_deg`、`center_lat`、`center_lon`、`cell_min_lat`、`cell_max_lat`、`cell_max_display_scale`、`display_scale`、`suppresses_above_85`）；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--polar-regions <path>`：加载并评估指定 UTF-8 INI 套件；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-polar-regions`：输出 `format_polar_regions_summary` 至 `stdout` 并退出 `0`（未传文件时默认评估内置 S-164 §3.11 参考套件；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Polar Regions (S-164 §3.11)`；
  - 快捷键：**`Ctrl+Alt+N`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_polar_regions` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口通过 **`Invoke-CTest`** 同步放开 `-R "^viewer_polar_regions$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_POLAR_REGIONS_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `pl_default_off.png`（默认折叠态，顶栏零增宽）
    2. `pl_day_panel.png`（Day 配色展开面板）
    3. `pl_dusk_panel.png`（Dusk 配色展开面板）
    4. `pl_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_polar_regions` 覆盖 WGS-84 Polar Stereographic 南/北极点与极端高纬正反算（`<= 0.5 m`）、Mercator `<= 85°` 限制、非极地 `>85°` 抑制与违规负例、子午线收敛角、超比例尺判定、`PolarData1`/`PolarData2` 内置套件、3 类冻结 `Warning` 与 INI 解析/导出（临时文件用 `std::filesystem::temp_directory_path()`）；
2. 离屏 `viewer_polar_regions` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **165/165 Passed（0 失败）**，既有 163 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
