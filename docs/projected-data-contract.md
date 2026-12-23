# `IHO-S100-PROJECTED-DATA` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-PROJECTED-DATA`
- **规范依据**：IHO S-98 Ed 2.0.0 §6.1.2（*Projected Data*）与 Appendix H（*Import and Use of projected data on S-100 ECDIS*：H-1.1 UTM → WGS 84、H-1.2 UPS North → WGS 84、H-1.3 UPS South → WGS 84；参考 IOGP Report 373-07-02 / EPSG v11.023）
- **基线提交**：`origin/main` = `ad5b8440952c2baab73c01ea9346f236e9467630`（`IHO-S100-DATASET-OVERLAPS` 正式 Closed，CI #193 `51327282697` 双绿：Ubuntu 91/91、Windows 86/86）
- **输入 BRIEF**：`/workspace/research/iho-s100-projected-data/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零 PROJ/GDAL 依赖，仅 `<cmath>` 与标准库）：
  - `include/s100/projected_data.hpp`
  - `src/core/projected_data.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_projected_data.cpp` → CTest **`s100_projected_data`**（原生）
  - `tests/test_viewer_projected_data.cpp` → CTest **`viewer_projected_data`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_projected_data$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** 全局 `mm_to_px`、符号/线型绘制、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`include/s100/hdf5_product.hpp`、`src/core/hdf5_product.cpp`、`include/s100/dataset_selection.hpp`、`include/s100/dataset_masks.hpp`、`include/s100/dataset_overlaps.hpp`、`include/s100/overscale_nodata.hpp`、`include/s100/enhanced_safety_contour.hpp`、`include/s100/water_level_adjustment.hpp`、`include/s100/catalogue_registry.hpp`、`include/s100/context_parameters.hpp`；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 91 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不改造现有 `hdf5_product.cpp` 的在线 HDF5 栅格重采样管线；
- 不引入 PROJ / GDAL 等第三方测绘库；
- 不实现非 WGS 84 基准面（如 NAD83 / ED50）七参数转换。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/projected_data.hpp`）

所有符号置于 `namespace s100` 下，零 Qt 依赖：

```cpp
// WGS 84 ellipsoid constants (S-98 Appendix H / EPSG)
inline constexpr double kWgs84SemiMajorA = 6378137.0;
inline constexpr double kWgs84InvFlattening = 298.257223563;
inline constexpr double kUtmFalseEasting = 500000.0;
inline constexpr double kUtmNorthFalseNorthing = 0.0;
inline constexpr double kUtmSouthFalseNorthing = 10000000.0;
inline constexpr double kUtmScaleFactorK0 = 0.9996;
inline constexpr double kUpsFalseEasting = 2000000.0;
inline constexpr double kUpsFalseNorthing = 2000000.0;
inline constexpr double kUpsScaleFactorK0 = 0.994;

enum class ProjectedCrsKind : std::uint8_t {
  Unsupported = 0,
  GeographicWgs84 = 1,  // EPSG:4326
  UtmNorth = 2,         // EPSG:32601..32660
  UtmSouth = 3,         // EPSG:32701..32760
  UpsNorth = 4,         // EPSG:5041
  UpsSouth = 5          // EPSG:5042
};

enum class ProjectedEligibility : std::uint8_t {
  Allowed = 0,
  PolicyRejected = 1,   // S-98 §6.1.2: only S-102 and S-104 may use UTM/UPS
  UnsupportedCrs = 2    // Unknown or unsupported EPSG
};

struct ProjectedCrsInfo {
  int epsg{0};
  ProjectedCrsKind kind{ProjectedCrsKind::Unsupported};
  int utm_zone{0};             // 1..60 for UTM, 0 otherwise
  double central_meridian_deg{0.0};
  double false_easting_m{0.0};
  double false_northing_m{0.0};
  double scale_factor_k0{1.0};
  std::string label;           // e.g. "WGS 84", "UTM 45N", "UTM 45S", "UPS North", "UPS South", "Unsupported"
};

struct InverseGeoResult {
  bool ok{false};
  double lat_deg{0.0};
  double lon_deg{0.0};
  bool is_pole{false};
  bool out_of_nominal_domain{false};
  std::string warning;
  std::string error;
};

struct ProjectedGridSpec {
  double origin_e{0.0};
  double origin_n{0.0};
  double dx{0.0};
  double dy{0.0};
  int ncols{0};
  int nrows{0};
};

struct ProjectedEnvelopeResult {
  bool ok{false};
  Bounds wgs84_bounds;         // valid = true when ok
  bool covers_pole{false};
  bool out_of_nominal_domain{false};
  std::string warning;
  std::string error;
};

enum class ProjectedItemKind : std::uint8_t {
  Point = 1,
  DatasetGrid = 2
};

struct ProjectedScenarioItem {
  std::string id;
  std::string product;         // normalized uppercase, e.g. "S-102", "S-104", "S-101"
  int epsg{0};
  ProjectedItemKind kind{ProjectedItemKind::Point};
  // Used when kind == Point (for EPSG:4326: easting = lon_deg, northing = lat_deg)
  double easting{0.0};
  double northing{0.0};
  // Used when kind == DatasetGrid
  ProjectedGridSpec grid;
};

struct ProjectedItemAssessment {
  ProjectedScenarioItem item;
  ProjectedCrsInfo crs;
  ProjectedEligibility eligibility{ProjectedEligibility::UnsupportedCrs};
  std::string eligibility_reason;
  bool conversion_ok{false};
  double lat_deg{0.0};         // Point result (or grid center for DatasetGrid)
  double lon_deg{0.0};
  Bounds wgs84_bounds;         // Valid for DatasetGrid (and degenerate point bounds for Point)
  bool is_pole{false};
  bool covers_pole{false};
  bool out_of_nominal_domain{false};
  std::string warning;
  std::string error;
};

struct ProjectedDataReport {
  std::vector<ProjectedItemAssessment> items;
  std::size_t allowed_count{0};
  std::size_t policy_rejected_count{0};
  std::size_t unsupported_crs_count{0};
  std::size_t geographic_count{0};
  std::size_t utm_count{0};
  std::size_t ups_count{0};
};

// EPSG classification & S-98 §6.1.2 product eligibility
ProjectedCrsInfo classify_projected_crs(int epsg);
ProjectedEligibility evaluate_projected_eligibility(const std::string& product,
                                                    int epsg,
                                                    std::string* reason = nullptr);

// S-98 Appendix H inverse conversions
InverseGeoResult utm_to_wgs84(int zone, bool northern_hemisphere, double easting, double northing);
InverseGeoResult ups_north_to_wgs84(double easting, double northing);
InverseGeoResult ups_south_to_wgs84(double easting, double northing);
InverseGeoResult projected_to_wgs84(int epsg, double easting_or_lon, double northing_or_lat);

// Grid bounding box -> WGS 84 geographic envelope (corners + edge midpoints + center + pole check)
ProjectedEnvelopeResult projected_grid_to_wgs84_envelope(int epsg, const ProjectedGridSpec& grid);

// Full scenario evaluation
ProjectedDataReport evaluate_projected_data(const std::vector<ProjectedScenarioItem>& items);

// Zero-dependency INI parser
bool parse_projected_spec_text(const std::string& text,
                               std::vector<ProjectedScenarioItem>* out,
                               std::string* error = nullptr);
bool load_projected_spec_file(const std::filesystem::path& path,
                              std::vector<ProjectedScenarioItem>* out,
                              std::string* error = nullptr);

// Deterministic text summary for --dump-projected & CTest
std::string format_projected_data_text(const ProjectedDataReport& report);
```

---

## 3. 核心数学与业务规则（MUST）

### 3.1 EPSG 分类与 §6.1.2 产品准入
1. `EPSG:4326` → `GeographicWgs84`，**所有 S-100 产品**均返回 `Allowed`；
2. `EPSG:32601..32660` → `UtmNorth`（`zone = epsg - 32600`，`lon0 = 6 * zone - 183`，`FE = 500000`，`FN = 0`，`k0 = 0.9996`）；
3. `EPSG:32701..32760` → `UtmSouth`（`zone = epsg - 32700`，`lon0 = 6 * zone - 183`，`FE = 500000`，`FN = 10000000`，`k0 = 0.9996`）；
4. `EPSG:5041` → `UpsNorth`（`FE = 2000000`，`FN = 2000000`，`k0 = 0.994`）；
5. `EPSG:5042` → `UpsSouth`（`FE = 2000000`，`FN = 2000000`，`k0 = 0.994`）；
6. **§6.1.2 准入规则**：规范化大写产品号为 `"S-102"` 或 `"S-104"` 时允许 `4326` + UTM + UPS；其余产品（如 `"S-101"`、`"S-111"`、`"S-124"`）仅允许 `4326`，使用 UTM/UPS 时返回 `PolicyRejected`（附原因说明仅 S-102/S-104 允许 UTM/UPS）；未知 EPSG 一律返回 `UnsupportedCrs`。

### 3.2 UTM → WGS 84 反算（S-98 Appendix H-1.1）
- 拒绝 NaN/Inf 或 `zone < 1 || zone > 60`（`ok = false`）。
- 4 阶 Krüger 级数系数：
  - $f = 1/298.257223563$，$e = \sqrt{2f - f^2}$，$n = f / (2 - f)$；
  - $B = \frac{a}{1+n}(1 + n^2/4 + n^4/64)$；
  - $h_1' = \frac{1}{2}n - \frac{2}{3}n^2 + \frac{37}{96}n^3 - \frac{1}{360}n^4$；
  - $h_2' = \frac{1}{48}n^2 + \frac{1}{15}n^3 - \frac{437}{1440}n^4$；
  - $h_3' = \frac{17}{480}n^3 - \frac{37}{840}n^4$；
  - $h_4' = \frac{4397}{161280}n^4$；
- $\eta' = (E - FE)/(B k_0)$，$\xi' = (N - FN)/(B k_0)$；
- $\xi_0' = \xi' - \sum_{j=1}^{4} h_j' \sin(2j\xi')\cosh(2j\eta')$，$\eta_0' = \eta' - \sum_{j=1}^{4} h_j' \cos(2j\xi')\sinh(2j\eta')$；
- $\beta' = \arcsin(\operatorname{clamp}(\sin\xi_0' / \cosh\eta_0', -1, 1))$，$Q' = \operatorname{asinh}(\tan\beta')$；
- 迭代 $Q''_{k+1} = Q' + e\,\operatorname{atanh}(e\,\tanh Q''_k)$（初值 $Q''_0 = Q'$，收敛阈值 $|Q''_{k+1} - Q''_k| < 10^{-12}$，上限 64 次）；
- $\varphi = \operatorname{atan}(\sinh Q'') \cdot 180/\pi$，$\lambda = \lambda_0 + \arcsin(\operatorname{clamp}(\tanh\eta_0' / \cos\beta', -1, 1)) \cdot 180/\pi$，将 $\lambda$ 规整至 $[-180, 180]$（消除 `-0.0`）。
- 若 `lat_deg > 84.0 || lat_deg < -80.0`，置 `out_of_nominal_domain = true` 并填写简明 `warning`（仍返回 `ok = true`）。

### 3.3 UPS North & UPS South → WGS 84 反算（S-98 Appendix H-1.2 & H-1.3）
- 拒绝 NaN/Inf。
- $\Delta E = E - 2000000$，$\Delta N = N - 2000000$，$\rho = \operatorname{hypot}(\Delta E, \Delta N)$；
- $t' = \frac{\rho \sqrt{(1+e)^{1+e}(1-e)^{1-e}}}{2 a k_0}$；
- **精确极点**（$\rho == 0.0$，即 $E = 2000000, N = 2000000$）：
  - UPS North：`lat_deg = +90.0`，`lon_deg = 0.0`，`is_pole = true`；
  - UPS South：`lat_deg = -90.0`，`lon_deg = 0.0`，`is_pole = true`。
- **非极点纬度**（4 项等角纬度展开）：
  - UPS North：$\chi = \pi/2 - 2\operatorname{atan}(t')$；UPS South：$\chi = 2\operatorname{atan}(t') - \pi/2$；
  - $\varphi = \chi + \left(\frac{e^2}{2} + \frac{5e^4}{24} + \frac{e^6}{12} + \frac{13e^8}{360}\right)\sin(2\chi) + \left(\frac{7e^4}{48} + \frac{29e^6}{240} + \frac{811e^8}{11520}\right)\sin(4\chi) + \left(\frac{7e^6}{120} + \frac{81e^8}{1120}\right)\sin(6\chi) + \frac{4279e^8}{161280}\sin(8\chi)$，转为度。
- **非极点经度（含 $E = 2000000$ 冻结契约）**：
  - 统一使用几何 `std::atan2`：
    - UPS North：`lon_deg = std::atan2(E - 2000000.0, 2000000.0 - N) * 180.0 / pi`（故 $E = 2000000, N < 2000000 \to 0^\circ$；$E = 2000000, N > 2000000 \to +180^\circ$）；
    - UPS South：`lon_deg = std::atan2(E - 2000000.0, N - 2000000.0) * 180.0 / pi`（故 $E = 2000000, N > 2000000 \to 0^\circ$；$E = 2000000, N < 2000000 \to +180^\circ$）；
  - 消除 `-0.0`（归为 `+0.0`），并将 $E = 2000000$ 的反子午线 `-180.0` 统一规范为 `+180.0`，确保跨平台确定性。
- 常规域检查：UPS North 若 `lat_deg < 83.5` 或 UPS South 若 `lat_deg > -79.5`，置 `out_of_nominal_domain = true` 并填写简明 `warning`。

### 3.4 投影格网包围盒 → WGS 84 地理包络
- 校验 `dx > 0 && dy > 0 && ncols >= 2 && nrows >= 2` 且所有数值有限；
- 采样投影矩形 `[origin_e, origin_e + dx*(ncols-1)] × [origin_n, origin_n + dy*(nrows-1)]` 的 **4 角 + 4 边中点 + 中心点（共 9 点）** 反算至 WGS 84；
- 对 UPS North/South 额外判定极点 `(2000000, 2000000)` 是否落入该投影矩形内：若是，置 `covers_pole = true`，`wgs84_bounds.west = -180.0`、`east = 180.0`，并将 `north = 90.0`（UPS North）或 `south = -90.0`（UPS South）。

### 3.5 轻量 INI 场景语法（零外部依赖）
- 忽略空行与 `#` / `;` 注释行；
- 支持 `[point]` 与 `[dataset]` 两类节（键名大小写不敏感）：
  - 公共必填：`id`、`product`、`epsg`；
  - `[point]` 必填：`easting`（或 `lon`）、`northing`（或 `lat`）；
  - `[dataset]` 必填：`origin_e`、`origin_n`、`dx`、`dy`、`ncols`、`nrows`（要求 `dx > 0`、`dy > 0`、`ncols >= 2`、`nrows >= 2`）。
- 文件缺失、语法非法、缺必填键、数值非法或有效条目数为 0 时返回 `false` 并填充 `error`。

### 3.6 确定性文本报告（`format_projected_data_text`）
包含：
1. 摘要头：`Items: <N>`, `Allowed: <A>`, `Policy Rejected: <R>`, `Unsupported CRS: <U>`, `Breakdown: WGS84=<G> UTM=<T> UPS=<P>`；
2. 逐项明细：`ID | Product | EPSG (<Label>) | Kind | Eligibility | WGS84 Result (lat, lon or [west, south, east, north]) | Notes`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--projected-spec <file>`：加载投影数据场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-projected`：输出 `format_projected_data_text(...)` 至 `stdout` 并以退码 **`0`** 退出（若 `--projected-spec` 非法仍以退码 `2` 退出）。

### 4.2 右侧默认折叠 `Projected Data` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+H`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **CRS & Product Eligibility Summary**：总数、允许导入数、UTM/UPS/WGS84 分类计数、§6.1.2 策略拒绝数、不支持 CRS 数；
  2. **Dataset / Point Conversion Table**：展示 ID、Product、EPSG/CRS、WGS84 转换结果（经纬度或地理包络）与准入状态（`ALLOWED` / `REJECTED` / `UNSUPP`）。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#193 一次双绿经验）
- `Projected Data` 面板及其**全部子控件**（`QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_projected_data`
覆盖：
1. WGS 84 常数与 EPSG 分类（`4326`、`32601`/`32631`/`32645`/`32745`/`32760`、`5041`、`5042`、未知 EPSG）；
2. S-98 §6.1.2 产品准入（S-102/S-104 允许 `4326`+UTM+UPS；S-101/S-111/S-124 仅允许 `4326`，UTM/UPS 返回 `PolicyRejected`；未知 EPSG 返回 `UnsupportedCrs`）；
3. UTM North/South 反算验算（含 Zone 1N、31N、45N、45S、60S 等基准控制点，误差 `< 1e-6°`；NaN/Inf/非法带号拒绝；超常规域告警）；
4. UPS North & South 反算验算（精确极点 `(2000000, 2000000)`、四象限、$E = 2000000$ 本初子午线 $0^\circ$ 与反子午线 $+180^\circ$、标准 EPSG 验算点，误差 `< 1e-6°`）；
5. 投影格网包围盒 → WGS 84 地理包络（含跨极点 UPS 格网 `covers_pole == true`）；
6. INI 合法/非法解析路径与 `format_projected_data_text` 确定性文本断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_projected_data`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_projected_data$"`。
- CLI `--dump-projected` 退码 `0`，非法/缺失 `--projected-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_PROJECTED_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `prj_default_off.png`：默认折叠基线（零回归）；
  2. `prj_day_panel.png`：Day 调色板展开 `Projected Data` 面板；
  3. `prj_dusk_panel.png`：Dusk 调色板展开 `Projected Data` 面板；
  4. `prj_night_panel.png`：Night 调色板展开 `Projected Data` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
