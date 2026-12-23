# `IHO-S100-CONTEXT-PARAMETERS` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-CONTEXT-PARAMETERS`
- **规范依据**：IHO S-98 Ed 2.0.0 §17（*Use of Context Parameters*）、S-100 Part 9 Portrayal Catalogue `<context>` 定义
- **基线提交**：`origin/main` = `e23f742611d00bd26a6f14dc56d1f38aed0fe9c3`（`IHO-S100-CATALOGUE-REGISTRY` 正式 Closed，CI #191 `51310468103` 双绿：Ubuntu 87/87、Windows 82/82）
- **输入 BRIEF**：`/workspace/research/iho-s100-context-parameters/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt 依赖）：
  - `include/s100/context_parameters.hpp`
  - `src/core/context_parameters.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_context_parameters.cpp` → CTest **`s100_context_parameters`**（原生）
  - `tests/test_viewer_context_parameters.cpp` → CTest **`viewer_context_parameters`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_context_parameters$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **只读**扫描 `catalogues/`，**严禁修改** `catalogues/` 下任何官方 XML/SVG/Lua 文件；
- **不得修改** 全局 `mm_to_px`、`include/s100/pick.hpp`、`src/core/pick.cpp`、`sysdb.*`、`include/s100/exchange_set.hpp`、`include/s100/feature_catalogue.hpp`、`include/s100/portrayal_catalogue.hpp`、`include/s100/portrayal_engine.hpp`、`include/s100/catalogue_registry.hpp` 或既有海图绘制管线；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 87 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不在本刀将面板参数改动接入实时 Lua portrayal 重绘管线（仅提供校验、状态治理、面板展示与 `export_overrides` 导出接口）；
- 不做参数配置持久化写盘或 OS 注册表存储；
- 不涉及 S-57 / S-52 遗留显示参数。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/context_parameters.hpp`）

所有符号置于 `namespace s100` 下，零 Qt 依赖：

```cpp
enum class ContextParamType : std::uint8_t {
  Unknown = 0,
  Boolean = 1,
  Integer = 2,
  Double = 3,
  String = 4,
  Date = 5
};

enum class ContextParamExposure : std::uint8_t {
  EcdisBound = 1,      // known standard ECDIS display-bound parameter
  MarinerExposed = 2   // S-98 §17: unbound or future PC-added parameter exposed to Mariner
};

struct ContextParamValidationRule {
  std::string xpath;          // e.g. "//ShallowContour <= //SafetyContour" (XML-unescaped)
  std::string regex;          // e.g. "^[a-z]{3}$"
  std::string error_message;  // from <errorMessage><text>...</text></errorMessage> (XML-unescaped)
};

struct ContextParamDefinition {
  std::string id;
  std::string name;
  std::string description;
  std::string language{"eng"};
  ContextParamType type{ContextParamType::Unknown};
  std::string default_value;
  std::string enable_expr;  // optional enable attribute, e.g. "//FourShades[1]='true' or //FourShades[1]='1'"
  std::vector<ContextParamValidationRule> validations;
  ContextParamExposure exposure{ContextParamExposure::MarinerExposed};
};

struct ProductContextCatalogue {
  std::string product_id;   // normalized, e.g. "S-101"
  std::string version;      // e.g. "2.0.0"
  std::filesystem::path file_path;
  std::vector<ContextParamDefinition> parameters;  // 0 for S-111 PC 2.0.0 is valid
};

struct ContextParamValidationError {
  std::string product_id;
  std::string param_id;
  std::string code;     // e.g. "unknown_product", "unknown_param", "type_error", "regex_failed", "xpath_failed"
  std::string message;  // preserves PC <errorMessage><text> when available
};

struct EffectiveContextParam {
  std::string product_id;
  ContextParamDefinition definition;
  std::string effective_value;
  bool is_overridden{false};
  bool enabled{true};
};

ContextParamExposure classify_context_param_exposure(const std::string& param_id);
std::string format_context_param_type(ContextParamType type);
std::string format_context_param_exposure(ContextParamExposure exposure);

class ContextParameterStore {
 public:
  // Parses one PC XML file read-only (handles BOM, PIs, comments, XML entities, full file for tail <context>).
  // Returns false if file cannot be read or is not a Portrayal Catalogue XML.
  bool load_pc_xml_file(const std::filesystem::path& xml_path,
                        std::string* error = nullptr);

  // Recursively scans `root_dir` read-only for PC XML files (skips FC / AlertCatalog / non-PC XML).
  // Returns false if `root_dir` does not exist or is not a directory.
  bool scan_directory(const std::filesystem::path& root_dir,
                      std::string* error = nullptr);

  // Deterministic list of loaded products sorted by (product_id, version).
  const std::vector<ProductContextCatalogue>& products() const;

  // Sets an override for (product_id, param_id) after type + regex + xpath validation.
  // On failure, leaves store unchanged and populates `error`.
  bool set_value(const std::string& product_id,
                 const std::string& param_id,
                 const std::string& raw_value,
                 ContextParamValidationError* error = nullptr);

  // Resets one parameter override or all overrides for a product.
  bool reset_value(const std::string& product_id, const std::string& param_id);
  bool reset_product(const std::string& product_id);

  // Evaluates `enable_expr` for a parameter under current effective values.
  bool is_enabled(const std::string& product_id, const std::string& param_id) const;

  // Returns current effective state of all parameters for one product (or all products).
  std::vector<EffectiveContextParam> effective_parameters(const std::string& product_id = {}) const;

  // Validates cross-parameter consistency across all loaded products (or one product).
  std::vector<ContextParamValidationError> validate_all(const std::string& product_id = {}) const;

  // Exports deterministic sorted (id -> effective_value) map for portrayal consumption.
  std::map<std::string, std::string> export_effective_values(const std::string& product_id) const;
  std::map<std::string, std::string> export_overrides(const std::string& product_id) const;
};

std::string format_context_parameters_text(const ContextParameterStore& store);
```

---

## 3. 核心业务规则（MUST）

### 3.1 多产品 PC `<context>` 只读解析（兼容真实 `catalogues/`）
1. 识别根元素本地名为 `portrayalCatalog` 或 `portrayalCatalogue`（跳过 UTF-8 BOM、`<?...?>`、单/多行 `<!-- ... -->`，容错命名空间前缀与多行根属性），读取根属性 `productId`（兼容 `productid`）与 `version`。非 PC XML（如 FC、`AlertCatalog-*.xml`、`colorProfile.xml`）安全跳过。
2. **必须读取完整文件以定位 `<context>...</context>`**（真实 `catalogues/S-101/PC_2.0.0/portrayal_catalogue.xml` 的 `<context>` 位于文件尾部约 9700 行，不可仅嗅探头部 64 KiB）。
3. **必须解码 XML 实体**（`&lt;` → `<`、`&gt;` → `>`、`&amp;` → `&`、`&quot;` → `"`、`&apos;` → `'`），确保 `<xpath>//ShallowContour &lt;= //SafetyContour</xpath>` 与 `<errorMessage><text>Must be &lt;= safety contour value</text></errorMessage>` 正确还原为 `//ShallowContour <= //SafetyContour` 与 `Must be <= safety contour value`。
4. 正确解析嵌套 `<description>`（`<description><name>...</name><description>...</description><language>...</language></description>`）、`<type>`、`<default>`、`enable` 属性与 `<validate>` 子块（`<xpath>` / `<regex>` / `<errorMessage><text>`）。
5. 无 `<context>` 节点的合法 PC（如仓库真实 `S-111 PC 2.0.0`）必须正常收录为 `parameters.empty()`（0 参数产品），不得报错。

### 3.2 S-98 §17 暴露分类（`classify_context_param_exposure`）
- **ECDIS-Bound**（固定已知标准 ECDIS 控件绑定集合）：
  `SafetyDepth`、`SafetyContour`、`FourShades`、`ShallowContour`、`DeepContour`、`ShallowWaterDangers`、`PlainBoundaries`、`SimplifiedSymbols`、`FullLightLines`、`RadarOverlay`、`IgnoreScaleMinimum`。
- **Mariner-Exposed**（其余全部参数）：
  包括真实 PC 中的 `NationalLanguage`（S-101）、`PreferredLanguage`（S-124），以及**任何未来 PC 更新新增的未知参数 ID**（如 `CustomIceLayer`），自动暴露给船员。

### 3.3 类型校验、`enable` 求值与 `<validate>` 约束
1. **类型校验**：
   - `Boolean`：大小写不敏感接受 `true`/`false`/`1`/`0`，规范化存储为 `"true"` 或 `"false"`；
   - `Double`：有限浮点数（拒绝 NaN / Inf / 尾随垃圾字符）；
   - `Integer`：合法 64 位有符号十进制整数；
   - `String`：任意字符串；
   - `Date`：合法 `YYYY-MM-DD` 或 `YYYYMMDD`（校验月份 1–12 与日期 1–31）。
2. **`enable` 条件求值**：
   - 无 `enable_expr` 默认 `true`（`ENABLED`）；
   - 支持 PC 真实使用的布尔表达式：`or` / `and` 分割子句，每条子句形如 `//ParamId[1]='val'` 或 `//ParamId='val'`（兼容 `=` 与 `!=`、单双引号及布尔值 `true`/`1`、`false`/`0` 等价）；
   - `FourShades=false` → `ShallowContour` / `DeepContour` 为 `DISABLED`；`FourShades=true` → `ENABLED`。
3. **`<validate><regex>`**：使用 `std::regex` 对新值执行全串匹配（`std::regex_match`）；失败返回 `code = "regex_failed"` 并优先保留 PC 原文 `error_message`（例如 `NationalLanguage` 拒绝 `"EN"`/`"eng1"`，接受 `"eng"`/`"zho"`；`PreferredLanguage` 接受 `"eng, zho"`，拒绝 `"123"`）。
4. **`<validate><xpath>`**：支持 `//ParamA <op> //ParamB`（`<op>` ∈ `<=`, `>=`, `<`, `>`, `=`, `!=`）数值比较；在 `set_value` 时同时校验**目标参数自身规则**及**引用该参数的其它参数的规则**（例如先设 `ShallowContour=20` 再把 `SafetyContour` 降至 `10` 时，`set_value` 拒绝或 `validate_all` 报出 `"Must be <= safety contour value"`；本合同冻结：**`set_value` 须校验同产品全部受影响规则，违约即拒绝修改并保留原值，同时 `validate_all` 可随时执行全量一致性核验**）。

### 3.4 确定性文本报告（`format_context_parameters_text`）
输出稳定排序的多产品报告，包含：
1. 摘要头：`Products: <P>`, `Total Parameters: <N>`, `Mariner-Exposed: <M>`, `Overrides: <K>`, `Validation: OK`（或 `FAILED (<E>)`）；
2. 按 `(product_id, version)` 逐产品列出每个参数：`ID | Type | Value ([override]) | ENABLED/DISABLED | ECDIS-BOUND/MARINER-EXPOSED`（0 参数产品如 `S-111` 显式输出 `(0 parameters)`）；
3. `Mariner-Exposed Parameters` 汇总清单。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--context-pc-root <dir>`（可重复）：只读扫描 PC XML 目录；缺失参数、目录不存在或非目录时写明确错误至 `stderr` 并以退码 **`2`** 退出。
- `--set-context-param <product>:<id>=<value>`（可重复）：设置覆盖并执行类型/正则/xpath 校验；语法非法、未知产品或参数、或校验失败时写明确错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-context-params`：将 `format_context_parameters_text(...)` 输出至 `stdout` 并以退码 **`0`** 退出（若任一 `--context-pc-root` 或 `--set-context-param` 非法仍以退码 `2` 退出）。

### 4.2 右侧默认折叠 `Context Parameters` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+P`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Context Parameters** 表格：`Product`、`Parameter`、`Value`（覆盖项标注 `*` 或 `[ovr]`）、`State`（`ENABLED`/`DISABLED`）、`Exposure`（`ECDIS`/`MARINER`）；
  2. **Summary & Validation**：已加载 PC 数量（含 S-111 0 参数 PC）、总参数数、Mariner-Exposed 参数清单、覆盖计数与整体校验状态（`OK` 或错误明细）。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#191 一次双绿经验）
- `Context Parameters` 面板及其**全部子控件**（含 `QTableWidget`、`QHeaderView`、`QScrollArea`、`QLabel`、`QFrame` 等）必须显式调用 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表，杜绝 Windows 原生 `QWindows11Style` 亮白背景或表头溢出。
- 面板 `setVisible(true)` 时必须**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`，保证右侧面板贴紧右缘无白边。
- **Day / Dusk / Night 亮度分级断言**：
  - `dusk_panel_luma < day_panel_luma - 20.0`；
  - `night_panel_luma < dusk_panel_luma`；
  - `night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_context_parameters`
覆盖：
1. 只读扫描仓库真实 `catalogues/`：验证 S-101（12 项）、S-102（4 项）、S-111（0 项）、S-124（1 项）全量解析、默认值与 `ECDIS-BOUND`/`MARINER-EXPOSED` 分类；
2. `enable` 求值：`FourShades=false` → `ShallowContour`/`DeepContour` `DISABLED`；设 `FourShades=true` 后均变为 `ENABLED`；
3. `<validate><regex>`：`NationalLanguage` 接受 `"eng"`/`"zho"`、拒绝 `"EN"`/`"eng1"` 并返回 `"Must be three lower-case characters"`；`PreferredLanguage` 接受 `"eng, zho"`、拒绝 `"123"`；
4. `<validate><xpath>`：`ShallowContour=40`（`SafetyContour=30`）拒绝并返回 `"Must be <= safety contour value"`；`DeepContour=10` 拒绝并返回 `"Must be >= safety contour value"`；跨参数反向违约（先设 `ShallowContour=20` 再降 `SafetyContour=10`）被拒绝且保留原值；
5. 合成未来 PC 更新 XML（含新增未知参数 `CustomIceLayer`）：自动识别并归类为 `MARINER-EXPOSED`，允许覆盖、`export_overrides` 与 `reset_value`/`reset_product`；
6. `format_context_parameters_text` 确定性文本输出断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_context_parameters`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_context_parameters$"`。
- CLI `--dump-context-params` 退码 `0`（含 `S-101`、`S-102`、`S-111`、`S-124`、`MARINER-EXPOSED`、`[override]`、`Validation: OK`），非法 `--context-pc-root` 与校验失败的 `--set-context-param`（如 `S-101:NationalLanguage=EN`、`S-101:ShallowContour=99`）均写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_CONTEXT_PARAMS_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `ctx_default_off.png`：默认折叠基线（零回归）；
  2. `ctx_day_panel.png`：Day 调色板展开 `Context Parameters` 面板（显示多产品参数表 + 覆盖项 + `ENABLED`/`DISABLED` + `MARINER-EXPOSED` + Summary）；
  3. `ctx_dusk_panel.png`：Dusk 调色板展开 `Context Parameters` 面板；
  4. `ctx_night_panel.png`：Night 调色板展开 `Context Parameters` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
