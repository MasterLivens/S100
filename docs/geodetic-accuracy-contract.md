# `IHO-S164-GEODETIC-ACCURACY` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-GEODETIC-ACCURACY`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 4.6 — *Accuracy***（`§4.6.1` 大地线正/反算、`§4.6.2` 大地线正算终点、`§4.6.3` 恒向线/等角航线正/反算；引用 IEC 61174、IMO MSC.232(82)/MSC.530(106)；WGS-84 椭球常量、IEC 61174 EBL/VRM 距离与方位容差及官方参考向量 `Accuracy1`–`Accuracy8`）
- **基线提交**：`origin/main` = `f474d73a7c7a313998acea72b6841d3533a91d17`（`IHO-S100-HARMONISED-PORTRAYAL` 正式 Closed，CI #227 `52675522006` 双绿：Ubuntu 157/157、Windows 152/152，标志 S-100 Ed 5.2.0 全 Part 级覆盖完成）
- **输入 BRIEF**：`/workspace/research/iho-s164-geodetic-accuracy/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 既有 `crs.*`/`spatial_schema.*`/`projected_data.*` 覆盖 CRS 定义、空间几何校验与投影参数，`harmonised_portrayal.*` 覆盖多产品协同显示合规；
- 本刀作为完全独立的正交模块落地 **IHO S-164 §4.6 WGS-84 椭球大地线（Geodesic）与恒向线（Rhumb Line / Loxodrome）EBL/VRM 精度解算与校验核心**，**纯 C++17、零 Qt、零外部依赖、零网络 I/O**（不涉交互式画布鼠标拖拽 EBL/VRM 叠加绘制、不涉雷达目标跟踪 S-164 §4.5、不涉非 WGS-84 基准面）。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/geodetic_accuracy.hpp`
  - `src/core/geodetic_accuracy.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_geodetic_accuracy.cpp` → CTest **`s164_geodetic_accuracy`**（原生）
  - `tests/test_viewer_geodetic_accuracy.cpp` → CTest **`viewer_geodetic_accuracy`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_geodetic_accuracy$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `harmonised_portrayal.*`、`maintenance_procedures.*`、`portrayal_register.*`、`crs.*`、`spatial_schema.*`、`projected_data.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 157 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心常量、数据结构与公开 API（`include/s100/geodetic_accuracy.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
inline constexpr double kWgs84SemiMajorMeters = 6378137.0;
inline constexpr double kWgs84InvFlattening = 298.257223563;
inline constexpr double kWgs84Flattening = 1.0 / kWgs84InvFlattening;
inline constexpr double kWgs84SemiMinorMeters =
    kWgs84SemiMajorMeters * (1.0 - kWgs84Flattening);
inline constexpr double kMetersPerNauticalMile = 1852.0;
inline constexpr double kIec61174MinDistanceTolMeters = 30.0;
inline constexpr double kIec61174DistanceTolRatio = 0.01;
inline constexpr double kIec61174BearingTolDeg = 1.0;

enum class GaIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class GaVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class GaCaseKind : std::uint8_t {
  GeodesicInverse = 1,
  GeodesicDirect = 2,
  RhumbInverse = 3,
  RhumbDirect = 4
};

struct GaPoint {
  double lat_deg{0.0}; // [-90.0, 90.0]
  double lon_deg{0.0}; // [-180.0, 180.0]
};

struct GaInverseResult {
  double distance_m{0.0};
  double distance_nm{0.0};
  double forward_azimuth_deg{0.0}; // [0.0, 360.0)
  double back_azimuth_deg{0.0};    // [0.0, 360.0)
  bool near_antipodal{false};
};

struct GaDirectResult {
  GaPoint end_point;
  double back_azimuth_deg{0.0};    // [0.0, 360.0)
};

struct GaAccuracyCase {
  std::string case_id;             // Required non-empty, unique
  std::string description;
  GaCaseKind kind{GaCaseKind::GeodesicInverse};
  GaPoint start;
  // Used by Inverse cases (and as expected end point for Direct cases)
  GaPoint end;
  // Input for Direct cases
  double input_distance_m{0.0};
  double input_azimuth_deg{0.0};
  // Expected references for Inverse cases (optional custom override)
  bool has_expected_distance{false};
  double expected_distance_m{0.0};
  bool has_expected_forward_azimuth{false};
  double expected_forward_azimuth_deg{0.0};
  bool has_expected_back_azimuth{false};
  double expected_back_azimuth_deg{0.0};
  // Optional measured EBL/VRM values (when present, validated against expected/computed)
  bool has_measured_distance{false};
  double measured_distance_m{0.0};
  bool has_measured_azimuth{false};
  double measured_azimuth_deg{0.0};
};

struct GaAccuracySuite {
  std::string suite_name;
  std::vector<GaAccuracyCase> cases;
};

struct GaCaseEvaluation {
  std::string case_id;
  GaCaseKind kind{GaCaseKind::GeodesicInverse};
  GaVerdict verdict{GaVerdict::Valid};
  double computed_distance_m{0.0};
  double computed_distance_nm{0.0};
  double computed_forward_azimuth_deg{0.0};
  double computed_back_azimuth_deg{0.0};
  GaPoint computed_end;
  double distance_error_m{0.0};
  double distance_tolerance_m{kIec61174MinDistanceTolMeters};
  double bearing_error_deg{0.0};
};

struct GaValidationIssue {
  GaIssueSeverity severity{GaIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct GeodeticAccuracyReport {
  GaVerdict verdict{GaVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  int total_cases{0};
  int passed_cases{0};
  std::string suite_name;
  std::vector<GaCaseEvaluation> evaluations;
  std::vector<GaValidationIssue> issues;
};

double normalize_azimuth_deg(double deg);
double normalize_lon_deg(double deg);
double angular_diff_deg(double a_deg, double b_deg);
double iec61174_distance_tolerance_m(double true_distance_m);

bool solve_geodesic_inverse(const GaPoint& p1, const GaPoint& p2,
                            GaInverseResult& out, std::string& error);
bool solve_geodesic_direct(const GaPoint& p1, double distance_m,
                           double forward_azimuth_deg,
                           GaDirectResult& out, std::string& error);
bool solve_rhumb_inverse(const GaPoint& p1, const GaPoint& p2,
                         GaInverseResult& out, std::string& error);
bool solve_rhumb_direct(const GaPoint& p1, double distance_m,
                        double azimuth_deg,
                        GaDirectResult& out, std::string& error);

GaAccuracySuite builtin_s164_accuracy_suite();

const char* ga_verdict_name(GaVerdict v);
const char* ga_case_kind_name(GaCaseKind k);

GeodeticAccuracyReport validate_geodetic_accuracy(const GaAccuracySuite& suite);
bool parse_geodetic_accuracy_ini(std::string_view text, GaAccuracySuite& out, std::string& error);
bool load_geodetic_accuracy_file(const std::string& path, GaAccuracySuite& out, std::string& error);
std::string format_geodetic_accuracy_summary(const GeodeticAccuracyReport& report);
```

---

## 3. 解算精度、官方向量与确定性校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 WGS-84 椭球解算要求
- **大地线反算/正算（Vincenty 椭球公式）**：
  - 支持重合点（距离 `0.0 m`、方位 `0.0°`，无 NaN/Inf）、跨日界线（`±180°`）与跨赤道（`0°`）；
  - 正算输出经度归一化到 `[-180.0, 180.0]`，方位归一化到 `[0.0, 360.0)`；
  - 对近对跖点（如球面角距 `>= 179.0°` 或迭代未常规收敛）提供稳定收敛/回退并将 `near_antipodal = true`。
- **恒向线反算/正算（WGS-84 椭球子午弧长 + 等量纬度）**：
  - 采用 WGS-84 椭球子午弧长级数与椭球等量纬度 `psi = atanh(sin(phi)) - e * atanh(e * sin(phi))`；
  - 经差 `dlon` 自动取跨日界线最短路径 `[-180°, 180°]`；
  - 当 `|lat2 - lat1| < 1e-12` 时直接按纬圈平行弧长 `nu * cos(phi) * |dlon|` 计算，方位 `90°` 或 `270°`，无除零。
- **内置官方向量 `builtin_s164_accuracy_suite()`**：完整收录 S-164 §4.6.1–§4.6.3 全部 9 组向量（`Accuracy1`、`Accuracy2b`、`Accuracy2c`、`Accuracy3`、`Accuracy4`、`Accuracy5`、`Accuracy6`、`Accuracy7`、`Accuracy8`），计算结果不仅满足 IEC 61174 容差，且与 S-164 公布值偏差 `< 0.5 m`（距离）与 `< 0.01°`（方位）。

### 3.2 `Invalid` 硬性规则
1. **用例集完整性**：`cases` 为空、`case_id` 为空或重复 → `Invalid`（`InvalidSuite`）。
2. **坐标与输入边界**：`lat` ∉ `[-90, 90]`、`lon` ∉ `[-180, 180]`、任一数值为 NaN/Inf，或正算 `input_distance_m < 0` → `Invalid`（`InvalidCoordinates`）。
3. **解算失败**：底层解算器返回 `false` → `Invalid`（`SolverFailure`）。
4. **IEC 61174 距离容差超限**：反算场景中实际/实测距离与期望距离之差 `> max(0.01 * expected_distance_m, 30.0)` → `Invalid`（`DistanceToleranceExceeded`）。
5. **IEC 61174 方位容差超限**：反算场景中前向或后向方位角差 `angular_diff_deg > 1.0°` → `Invalid`（`BearingToleranceExceeded`）。
6. **正算终点位置容差超限**：正算场景中计算终点与期望终点间的大地线距离 `> max(0.01 * input_distance_m, 30.0)` → `Invalid`（`DirectPositionToleranceExceeded`）。

### 3.3 冻结的两类 `Warning` 规则
1. **`HighLatitudeRhumbSensitivity`（`Warning`）**：恒向线用例起点或终点 `|lat| >= 85.0°`（极区高纬等角航线灵敏度提示）。
2. **`NearAntipodalGeodesic`（`Warning`）**：大地线反算用例触发 `near_antipodal == true`（近对跖点收敛敏感提示）。

---

## 4. UTF-8 INI 配置格式（`parse_geodetic_accuracy_ini`）

- 纯 C++17 零依赖逐行解析，自动剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[suite]`（`name`）与可重复 `[case]`（`id`、`description`、`kind` = `GeodesicInverse`/`GeodesicDirect`/`RhumbInverse`/`RhumbDirect`、`lat1`/`lon1`/`lat2`/`lon2`、`distance_m`/`azimuth_deg`、`expected_distance_m`/`expected_forward_azimuth_deg`/`expected_back_azimuth_deg`、`measured_distance_m`/`measured_azimuth_deg`）；
- 未知节名、非法键值或无效枚举/数值字面量返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer 集成、快捷键与 4 场景截图门禁

- **CLI 标志（扁平 `if (...) { ... continue; }`，防 MSVC `C1061`）**：
  - `--geodetic-accuracy <path>`：加载并校验指定 UTF-8 INI 用例集；传入不存在或格式错误的文件时退出码 **`2`**。
  - `--dump-geodetic-accuracy`：输出 `format_geodetic_accuracy_summary` 至 `stdout` 并退出 `0`（未传 `--geodetic-accuracy` 时默认校验内置 S-164 `Accuracy1`–`Accuracy8` 套件；若传入文件无效则输出错误至 `stderr` 并退出 `2`）。
- **右侧默认折叠只读核查面板**：
  - 面板标题：`Geodetic Accuracy (S-164 §4.6)`；
  - 快捷键：**`Ctrl+Alt+E`**（已核查 `src/viewer/main.cpp` 空闲）；
  - 宽度 **`<= 320 px`**（固定 `320 px`），默认隐藏，顶栏零增宽，主窗口严格 `1280×800`；
  - **跨平台夜间面板铁律**：面板及全部子控件显式使用 `QStyleFactory::create("Fusion")` + 显式 Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- **离屏 CTest `viewer_geodetic_accuracy` 与 4 场景截图门禁**：
  - `.github/workflows/ci.yml` Windows 窄口同步放开 `-R "^viewer_geodetic_accuracy$"`，Ubuntu 与 Windows 均 MUST NOT SKIP；
  - 环境变量 **`S100_VIEWER_GEODETIC_ACCURACY_OUT_DIR`** 指定目录时导出 4 张严格 `1280×800` PNG：
    1. `ga_default_off.png`（默认折叠态，顶栏零增宽）
    2. `ga_day_panel.png`（Day 配色展开面板）
    3. `ga_dusk_panel.png`（Dusk 配色展开面板）
    4. `ga_night_panel.png`（Night 配色展开面板）
  - 强制断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁（Definition of Done）

1. 纯 C++17 核心 `s164_geodetic_accuracy` 覆盖 WGS-84 大地线正/反算、恒向线正/反算、全部 9 组 S-164 `Accuracy1`–`Accuracy8` 官方参考向量（`< 0.5 m` / `< 0.01°`）、跨日界线/跨赤道/重合点、IEC 61174 容差超限负例、2 类冻结 `Warning`、INI 解析/导出；
2. 离屏 `viewer_geodetic_accuracy` 在 Ubuntu 与 Windows 均通过，4 张 `1280×800` PNG 经 SoftwareTester 目检无遮挡/裁切/滚动条且 luma/diff 达标；
3. 全量 Release CTest **159/159 Passed（0 失败）**，既有 157 项零回归，红线文件零触碰；
4. SoftwareTester 出具 `APPROVE_PUSH <SHA>` → SoftwareEngineer 单次快进推送 `origin/main` → SoftwareTester 核验双平台 CI 原始日志双绿并宣告 Closed。
