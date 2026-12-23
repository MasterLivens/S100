# `IHO-S100-CATALOGUE-REGISTRY` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-CATALOGUE-REGISTRY`
- **规范依据**：IHO S-98 Ed 2.0.0 §20.1（*Multiple Feature and Portrayal Catalogues*）、§20.2（*Portrayal and feature catalogue compatibility*）、Appendix B（**`SSE 131`** & **`SSE 133`**）
- **基线提交**：`origin/main` = `7270fc489aa1796636541242ab1da880e35767a9`（`IHO-S100-TIDAL-STREAM-PANEL` 正式 Closed，CI #190 `51303371547` 双绿：Ubuntu 85/85、Windows 80/80）
- **输入 BRIEF**：`/workspace/research/iho-s100-catalogue-registry/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt 依赖）：
  - `include/s100/catalogue_registry.hpp`
  - `src/core/catalogue_registry.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_catalogue_registry.cpp` → CTest **`s100_catalogue_registry`**（原生）
  - `tests/test_viewer_catalogue_registry.cpp` → CTest **`viewer_catalogue_registry`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_catalogue_registry$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **只读**扫描 `catalogues/`，**严禁修改** `catalogues/` 下任何官方 XML/SVG/Lua 文件；
- **不得修改** 全局 `mm_to_px`、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`include/s100/exchange_set.hpp`、`include/s100/feature_catalogue.hpp`、`include/s100/portrayal_catalogue.hpp` 或既有海图绘制管线；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 85 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 在线下载/自动安装目录压缩包或写入磁盘目录仓库；
- 目录数字签名验签流程改动（已由 `security/verify.*` 与 SSE 129 覆盖）；
- XML Schema（XSD）在线校验（SSE 128）。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/catalogue_registry.hpp`）

所有符号置于 `namespace s100` 下，零 Qt 依赖：

```cpp
struct CatalogueVersion {
  int edition{0};
  int revision{0};
  int clarification{0};
  bool has_clarification{true};

  std::string to_string() const;  // e.g. "2.0.0" (or "1.4" if !has_clarification)
  bool operator==(const CatalogueVersion& o) const;
  bool operator!=(const CatalogueVersion& o) const;
  bool operator<(const CatalogueVersion& o) const;  // strict total order on (edition, revision, clarification)
};

bool is_edition_revision_compatible(const CatalogueVersion& a, const CatalogueVersion& b);

std::optional<CatalogueVersion> parse_catalogue_version(
    const std::string& text,
    std::string* error = nullptr);

struct DatasetProductSpec {
  std::string raw_spec;     // original trimmed input
  std::string product_id;   // normalized, e.g. "S-101"
  CatalogueVersion version;
};

std::optional<DatasetProductSpec> parse_dataset_product_spec(
    const std::string& spec,
    std::string* error = nullptr);

enum class CatalogueKind : std::uint8_t {
  Feature = 1,    // FC
  Portrayal = 2   // PC
};

struct InstalledCatalogueEntry {
  std::string product_id;       // normalized, e.g. "S-101"
  CatalogueKind kind{CatalogueKind::Feature};
  CatalogueVersion version;
  std::string version_date;     // optional (from FC <versionDate>)
  std::string name;             // optional (from FC <name>)
  std::filesystem::path file_path;
};

struct CataloguePairingStatus {
  std::string product_id;
  CatalogueVersion edition_revision;  // clarification = 0 (represents A.B)
  std::vector<CatalogueVersion> fc_versions;  // ascending
  std::vector<CatalogueVersion> pc_versions;  // ascending
  bool paired{false};  // !fc_versions.empty() && !pc_versions.empty()
};

enum class CatalogueCompatibilityCode : std::uint8_t {
  Compatible = 0,
  Sse131MissingCatalogue = 131,      // product lacks installed FC or PC (or both)
  Sse133IncompatibleVersion = 133    // product has FC & PC installed, but A.B mismatch on FC and/or PC
};

struct DatasetCompatibilityResult {
  DatasetProductSpec spec;
  CatalogueCompatibilityCode code{CatalogueCompatibilityCode::Compatible};
  std::optional<InstalledCatalogueEntry> matched_fc;  // highest compatible Clarification
  std::optional<InstalledCatalogueEntry> matched_pc;  // highest compatible Clarification
  bool cross_clarification_fc{false};  // true when matched_fc.version != spec.version (same A.B)
  bool cross_clarification_pc{false};  // true when matched_pc.version != spec.version (same A.B)
  bool missing_fc{false};
  bool missing_pc{false};
  bool incompatible_fc{false};
  bool incompatible_pc{false};
  std::string reason;
};

struct CatalogueScanDiagnostic {
  std::string code;     // e.g. "io_error", "not_directory", "skipped_non_catalogue", "invalid_version", "missing_product_id"
  std::string message;
  std::filesystem::path path;
};

class CatalogueRegistry {
 public:
  // Recursively scans `root_dir` read-only. Returns false if `root_dir` does not exist or is not a directory.
  bool scan_directory(const std::filesystem::path& root_dir,
                      std::vector<CatalogueScanDiagnostic>* diagnostics = nullptr);

  // Inspects one XML file header read-only; returns entry if recognized as FC or PC.
  static std::optional<InstalledCatalogueEntry> inspect_catalogue_xml_file(
      const std::filesystem::path& xml_path,
      CatalogueScanDiagnostic* diagnostic = nullptr);

  // Adds a single entry (deduplicating by product_id + kind + version, keeping deterministic path order).
  void add_entry(const InstalledCatalogueEntry& entry);

  // Deterministic sorted list by (product_id, kind, version).
  const std::vector<InstalledCatalogueEntry>& entries() const;

  // FC-PC cross-pairing summary grouped by (product_id, edition, revision).
  std::vector<CataloguePairingStatus> pairing_summary() const;

  // S-98 §20.2 & Appendix B compatibility evaluation.
  DatasetCompatibilityResult evaluate_compatibility(const DatasetProductSpec& spec) const;
};

std::string format_catalogue_registry_text(
    const CatalogueRegistry& registry,
    const std::vector<DatasetCompatibilityResult>& checks = {});
```

---

## 3. 核心业务规则（MUST）

### 3.1 版本号与 `INT.IHO.[S-XXX].A.B[.C]` 解析
1. `parse_catalogue_version`：
   - 裁剪首尾空白，支持 `A.B.C`（`has_clarification = true`）与 `A.B`（`has_clarification = false`，`clarification = 0`）；
   - 各段须为非负十进制整数，拒绝空段、负号、非数字字符、超过 3 段或不足 2 段，并返回明确 `error`。
2. `parse_dataset_product_spec`：
   - 裁剪首尾空白，支持 `INT.IHO.S-101.2.0.0`、`INT.IHO.S-101.1.4`（容错大小写，如 `int.iho.s-101.2.0.1` → `product_id = "S-101"`）；
   - 要求前两段为 `INT.IHO`、第三段匹配 `S-<digits>`（如 `S-101`/`S-102`/`S-104`/`S-111`/`S-124`）、剩余段合法解析为 `CatalogueVersion`；非法格式返回 `std::nullopt` 并填充 `error`。

### 3.2 轻量只读 XML 头部嗅探（兼容真实 `catalogues/`）
1. 只读打开 XML 文件并仅扫描头部足够字节（如前 64 KiB，无需解析整棵要素/Lua 树）；
2. **必须**容错处理：
   - UTF-8 BOM（`0xEF 0xBB 0xBF`，如仓库真实 `catalogues/S-104/S-104_FC_2.0.0.xml`）；
   - `<?xml ...?>` 与 `<?xml-model ...?>` 处理指令；
   - 单行及多行 `<!-- ... -->` 注释（如仓库真实 `catalogues/S-111/PC_2.0.0/portrayal_catalogue.xml`）；
   - 任意 XML 命名空间前缀（如 `S100FC:`、`pc:` 或无前缀）及多行起始标签属性。
3. 识别规则：
   - **Feature Catalogue**：根元素本地名为 `S100_FC_FeatureCatalogue` → 读取子元素本地名 `productId`（兼容 `productid`）、`versionNumber`、`versionDate`、`name`；
   - **Portrayal Catalogue**：根元素本地名为 `portrayalCatalog` 或 `portrayalCatalogue` → 读取根元素属性 `productId`（兼容 `productid`）与 `version`；
   - 其它 XML（如 `AlertCatalog-S101.xml`、`colorProfile.xml`、`Symbols/*.svg`）安全跳过，不崩溃。
4. 递归扫描目录树（按路径排序遍历以保证跨平台确定性），按 `(product_id, kind, version)` 去重并稳定排序。

### 3.3 S-98 §20.2 兼容性判定与 `SSE 131` / `SSE 133`
对每个 `DatasetProductSpec`（`product_id`, `spec.version`）：
1. 收集该 `product_id` 下全部已安装 FC 与 PC；
2. 若该 `product_id` **没有任何 FC** 或 **没有任何 PC** → `code = Sse131MissingCatalogue`（设置 `missing_fc` / `missing_pc` 并给出清晰 `reason`，如 `"SSE 131: missing Portrayal Catalogue for S-104"`）；
3. 否则在 FC 与 PC 中分别查找满足 `is_edition_revision_compatible(installed.version, spec.version)` 的条目，并在兼容集合中**优先选用最高 `clarification`**；
4. 若 FC 侧或 PC 侧（或两侧）无同 `Edition.Revision` 匹配 → `code = Sse133IncompatibleVersion`（设置 `incompatible_fc` / `incompatible_pc`，并在 `reason` 中列出冲突侧与已安装版本）；
5. 若两侧均有匹配 → `code = Compatible`，填充 `matched_fc`、`matched_pc` 及 `cross_clarification_fc` / `cross_clarification_pc`（如数据集 `2.0.1` 命中 `2.0.0` 时标记跨 Clarification 兼容）。

### 3.4 确定性文本报告（`format_catalogue_registry_text`）
包含三个清晰分段：
1. **Installed Catalogues**：汇总 `Total: <N> (FC: <F>, PC: <P>)`，按 `(product_id, kind, version)` 稳定列出每项 `Product | Kind | Version | Date | Path`；
2. **FC-PC Pairing**：按 `(product_id, edition.revision)` 列出 `PAIRED` 或 `UNPAIRED (missing FC/PC)`；
3. **Dataset Compatibility Checks**（当 `checks` 非空时）：逐行输出 `<raw_spec> | OK / SSE 131 / SSE 133 | FC=<ver|none> PC=<ver|none> | <reason>`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--catalogue-root <dir>`（可重复）：只读扫描一个或多个目录根；缺失参数、目录不存在或非目录时写明确错误到 `stderr` 并以退码 **`2`** 退出。
- `--check-dataset-spec <spec>`（可重复）：解析并核验数据集产品规范串；缺失参数或规范串非法时写 `stderr` 并以退码 **`2`** 退出。
- `--dump-catalogues`：将 `format_catalogue_registry_text(...)` 输出到 `stdout` 并以退码 **`0`** 退出（若任一 `--catalogue-root` 或 `--check-dataset-spec` 非法仍以退码 `2` 退出）。

### 4.2 右侧默认折叠 `Catalogues` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+C`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  - **Installed Catalogues**：紧凑表格展示 `Product`、`Kind`（`FC`/`PC`）、`Version`（`A.B.C`）、`Pairing`；
  - **Compatibility / SSE Checks**：紧凑表格展示 `Dataset Spec`、`Status`（`OK` / `SSE 131` / `SSE 133`）、`Detail`。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#190 一次双绿经验）
- `Catalogues` 面板及其**全部子控件**（含 `QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式调用 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表，杜绝 Windows 原生 `QWindows11Style` 亮白背景或表头溢出。
- 面板 `setVisible(true)` 时必须**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`，保证右侧面板贴紧右缘无白边。
- **Day / Dusk / Night 亮度分级断言**：
  - `dusk_panel_luma < day_panel_luma - 20.0`；
  - `night_panel_luma < dusk_panel_luma`；
  - `night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_catalogue_registry`
覆盖：
1. `parse_catalogue_version` 与 `parse_dataset_product_spec`（`A.B.C`、`A.B`、大小写容错、非法输入拒绝）；
2. 只读扫描仓库真实 `catalogues/` 目录树：验证 S-101 `2.0.0`、S-102 `3.0.0`、S-111 `2.0.0`、S-124 `2.0.0` 均含 FC+PC 且 `Compatible`（含跨 Clarification `INT.IHO.S-101.2.0.1` → `Compatible` + `cross_clarification`），**S-104 `2.0.0` 因缺 PC 天然触发 `SSE 131`**，**`INT.IHO.S-101.1.4.0` 触发 `SSE 133`**；
3. 合成多版本目录树测试：同 `2.0` 下安装 `2.0.0` 与 `2.0.2` 时优选最高 Clarification `2.0.2`；仅缺 FC 触发 `SSE 131`；仅 PC 版本不兼容触发 `SSE 133`；UTF-8 BOM / 多行注释 / 非目录 XML 安全跳过；
4. `pairing_summary()` 与 `format_catalogue_registry_text()` 确定性输出断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_catalogue_registry`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_catalogue_registry$"`。
- CLI `--dump-catalogues` 退码 `0`（`stdout` 含 `S-101`、`S-104`、`OK`/`Compatible`、`SSE 131`、`SSE 133`）与非法 `--catalogue-root` / `--check-dataset-spec` 退码 `2`（`stderr` 非空）。
- 截图导出环境变量：**`S100_VIEWER_CATALOGUES_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `cat_default_off.png`：默认折叠基线（零回归）；
  2. `cat_day_panel.png`：Day 调色板展开 `Catalogues` 面板（显示多产品 FC/PC 清单 + `OK` / `SSE 131` / `SSE 133` 核验行）；
  3. `cat_dusk_panel.png`：Dusk 调色板展开 `Catalogues` 面板；
  4. `cat_night_panel.png`：Night 调色板展开 `Catalogues` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
