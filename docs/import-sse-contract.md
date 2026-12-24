# `IHO-S100-IMPORT-SSE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-IMPORT-SSE`
- **规范依据**：IHO S-98 Ed 2.0.0 Appendix B（Table B-1 全量 31 项标准化错误码 `SSE 101–135` 与消息模板；§B.2 & Figures 5–9 五阶段 Exchange Set 安装裁决流：Stage 1 `CATALOG.SIGN`/SA 信任链、Stage 2 Permit/时钟/CRC/解密/30 天到期预警与 `SSE 125` 永久禁航提示、Stage 3 多签名全通过校验、Stage 4 Schema/SA 直签目录与版本门禁、Stage 5 更新序贯性 `SSE 123` 与现势性 `SSE 127`/`130`）
- **基线提交**：`origin/main` = `1cfd523199f877ecd49d72bfd16a424643a75d40`（`IHO-S100-CHECK-AREA-EXT` 正式 Closed，CI #201 `51499836298` 双绿：Ubuntu 107/107、Windows 102/102）
- **输入 BRIEF**：`/workspace/research/iho-s100-import-sse/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖）：
  - `include/s100/import_sse.hpp`
  - `src/core/import_sse.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_import_sse.cpp` → CTest **`s100_import_sse`**（原生）
  - `tests/test_viewer_import_sse.cpp` → CTest **`viewer_import_sse`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_import_sse$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/` 下任何文件；
- **不得修改** `security/`、全局 `mm_to_px`、符号/线型绘制、`exchange_set.*`、`catalogue_registry.*`、`powerup.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`water_level_adjustment.*`、`enhanced_safety_contour.*`、`pick_governance.*`、`data_limits.*`、`official_priority.*`、`imo_legend.*`、`pick.*`、`sysdb.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 107 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不改写 `security/` 下 OpenSSL/X.509 底层密码学验签、不改动 `open_cell_series`、不实现交互式证书导入向导。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/import_sse.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class SseCode : int {
  SSE101 = 101, SSE102 = 102, SSE103 = 103, SSE104 = 104, SSE105 = 105,
  SSE106 = 106, SSE107 = 107, SSE108 = 108, SSE109 = 109, SSE110 = 110,
  SSE111 = 111, /* 112 undefined */
  SSE113 = 113, SSE114 = 114, SSE115 = 115, /* 116 undefined */
  SSE117 = 117, SSE118 = 118, /* 119 undefined */
  SSE120 = 120, SSE121 = 121, SSE122 = 122, SSE123 = 123, /* 124 undefined */
  SSE125 = 125, SSE126 = 126, SSE127 = 127, SSE128 = 128, SSE129 = 129,
  SSE130 = 130, SSE131 = 131, SSE132 = 132, SSE133 = 133, SSE134 = 134,
  SSE135 = 135
};

enum class SseScope : std::uint8_t {
  EcdisClient = 1,
  DataServerOrSa = 2
};

enum class SseDisposition : std::uint8_t {
  RejectImport = 1,        // Halts whole Exchange Set / gate
  RejectResource = 2,      // Rejects individual dataset / file / catalogue
  PermanentNavWarning = 3, // Non-dismissible primary-navigation prohibition/warning (123, 125, 127)
  Warning = 4              // Advisory warning (120, 130)
};

enum class ImportStage : std::uint8_t {
  None = 0,
  Stage1_CatalogAndSaTrust = 1,
  Stage2_PermitAndClock = 2,
  Stage3_ResourceMultiSig = 3,
  Stage4_SchemaAndCatalogue = 4,
  Stage5_UpdateAndCurrency = 5
};

enum class ExchangeSetVerdict : std::uint8_t {
  Accepted = 1,
  ViewWithPermanentWarning = 2,
  Rejected = 3
};

struct SseSpec {
  SseCode code{SseCode::SSE101};
  const char* canonical_code{"SSE 101"};
  const char* message_template{""};
  SseScope scope{SseScope::EcdisClient};
  SseDisposition disposition{SseDisposition::RejectResource};
};

struct SseMessageContext {
  std::string name;               // <name> / <dataset name> / <dataset>
  std::string file_name;          // <file name>
  std::string catalogue;          // <catalogue>
  std::string catalogue_version;  // <catalogue version>
  std::string product;            // <product>
};

struct ExchangeSetTrustSpec {
  std::string id;
  bool sa_cert_available{true};
  bool sa_cert_valid_format{true};
  bool sa_or_dc_cert_expired{false};
  bool sa_root_anchored{true};
  bool cert_chain_valid{true};
  bool dc_cert_valid{true};
  bool ds_cert_available{true};
  bool catalog_sign_valid{true};
  bool permit_sign_valid{true};
  bool system_clock_valid{true};
};

struct PermitEntrySpec {
  std::string dataset_id;
  bool ds_permit_available{true};
  bool dataset_permit_available{true};
  bool crc_valid{true};
  bool decryption_key_valid{true};
  int subscription_days_remaining{365}; // < 0 => SSE 115; 0..30 => SSE 120
  bool stored_expired_permit{false};    // true => SSE 125 viewable with permanent warning
};

struct CatalogueImportSpec {
  std::string id;
  std::string product;
  std::string version;
  bool direct_sa_authenticated{true};   // false => SSE 129
  bool schema_valid{true};              // false => SSE 128
};

struct ResourceImportSpec {
  std::string id;
  std::string file_name;
  std::string product;
  bool is_support_file{false};
  std::size_t signature_count{1};       // 0 => SSE 103
  std::size_t valid_signature_count{1}; // < signature_count => SSE 109
  bool all_signatures_sa_anchored{true};// false => SSE 132
  bool dc_cert_valid{true};             // false => SSE 126
  bool schema_valid{true};              // false => SSE 128
  bool required_catalogue_installed{true}; // false => SSE 131
  std::string required_catalogue_name;
  std::string required_catalogue_version;
  bool catalogue_version_compatible{true}; // false => SSE 133
  bool is_update{false};
  int installed_update_number{0};
  int update_number{0};                 // != installed + 1 => SSE 123
  bool missing_new_edition_or_reissue{false}; // true => SSE 127
  bool out_of_date_warning{false};      // true => SSE 130
};

struct ImportSseScenario {
  ExchangeSetTrustSpec exchange_set;
  std::vector<PermitEntrySpec> permits;
  std::vector<CatalogueImportSpec> catalogues;
  std::vector<ResourceImportSpec> resources;
};

struct ImportSseDiagnostic {
  ImportStage stage{ImportStage::Stage1_CatalogAndSaTrust};
  SseCode code{SseCode::SSE101};
  SseDisposition disposition{SseDisposition::RejectResource};
  std::string target;
  std::string formatted_message;
};

struct ImportSseReport {
  std::string exchange_set_id;
  ExchangeSetVerdict verdict{ExchangeSetVerdict::Accepted};
  ImportStage halted_at_stage{ImportStage::None};
  bool exchange_set_accepted{true};
  std::size_t accepted_count{0};
  std::size_t viewable_with_warning_count{0};
  std::size_t rejected_count{0};
  std::size_t permanent_warning_count{0};
  std::size_t warning_count{0};
  std::vector<std::string> permanent_warning_banners;
  std::vector<ImportSseDiagnostic> diagnostics;
};

// Complete 31-code S-98 Appendix B Table B-1 registry (ascending order, size == 31).
const std::vector<SseSpec>& all_sse_specs();

// Lookup by integer code; returns std::nullopt for undefined codes (112, 116, 119, 124, etc.).
std::optional<SseSpec> lookup_sse_spec(int code);
SseSpec get_sse_spec(SseCode code);

// Substitutes <name>, <dataset name>, <file name>, <dataset>, <catalogue>, <catalogue version>, <product>.
std::string format_sse_message(SseCode code, const SseMessageContext& ctx);

// Runs the 5-stage Figures 5–9 Exchange Set installation decision flow.
ImportSseReport evaluate_import_sse(const ImportSseScenario& scenario);

// Zero-dependency UTF-8 INI loader for [exchange_set], [permit], [catalogue], [resource].
bool parse_import_sse_spec_text(const std::string& text,
                                ImportSseScenario* out,
                                std::string* error = nullptr);
bool load_import_sse_spec_file(const std::filesystem::path& path,
                               ImportSseScenario* out,
                               std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-import-sse & CTest.
std::string format_import_sse_text(const ImportSseReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 Table B-1 全量 31 项注册表与消息模板
- 必须完整注册 31 项标准代码：`101–111, 113–115, 117–118, 120–123, 125–135`；
- 未定义码（`112, 116, 119, 124` 及越界值）`lookup_sse_spec` 必须返回 `std::nullopt`；
- `SSE 125` 官方永久禁航提示模板必须包含：`"The permit for dataset <name> has expired. This dataset may be out of date and MUST NOT be used for Primary NAVIGATION"`；
- `format_sse_message` 对缺省占位符使用确定性回退 `"<unknown>"`，不留未替换尖括号。

### 3.2 五阶段安装裁决流（Figures 5–9）
1. **Stage 1（`CATALOG.SIGN` & SA 信任链，Fig 5）**：依次检查 `sa_cert_available`（`SSE 105`）、`sa_cert_valid_format`（`SSE 108`）、`sa_or_dc_cert_expired`（`SSE 122`）、`sa_root_anchored`（`SSE 132`）、`dc_cert_valid`（`SSE 126`）、`cert_chain_valid`（`SSE 106`）、`ds_cert_available`（`SSE 107`）、`catalog_sign_valid`（`SSE 134`）。任一失败即**整包熔断**（`exchange_set_accepted = false`、`verdict = Rejected`、`halted_at_stage = Stage1`，不安装任何目录或资源）。
2. **Stage 2（Permit/时钟/CRC/解密/到期，Fig 7）**：检查 `permit_sign_valid`（`SSE 135`）、`system_clock_valid`（`SSE 114`）；对每条 `[permit]` 检查 DS/数据集 permit（`SSE 110`/`111`）、CRC（`SSE 113`）、解密密钥（`SSE 121`）、订阅到期（`days < 0` → `SSE 115` 拒载；`0 <= days <= 30` → `SSE 120` 预警仍可装）、已存储过期 permit（`stored_expired_permit == true` → `SSE 125` 永久禁航提示且保留可查看状态 `viewable_with_warning_count++`）。
3. **Stage 3（资源多签名全通过，Fig 8）**：对每个 `[resource]`，要求 `signature_count >= 1`（否则 `SSE 103`）、`valid_signature_count == signature_count`（否则 `SSE 109`）、`dc_cert_valid`（否则 `SSE 126`）、`all_signatures_sa_anchored`（否则 `SSE 132`）；任一签名无效即拒载该资源。
4. **Stage 4（Schema 与 SA 直签目录门禁，Fig 9）**：对每个 `[catalogue]` 检查 `direct_sa_authenticated`（`SSE 129`）与 `schema_valid`（`SSE 128`）；对每个 `[resource]` 检查 `schema_valid`（`SSE 128`）、`required_catalogue_installed`（`SSE 131`）、`catalogue_version_compatible`（`SSE 133`）。
5. **Stage 5（更新序贯性与现势性，Fig 9）**：若 `is_update == true && update_number != installed_update_number + 1` → 发出 `SSE 123`（`PermanentNavWarning`）并终止该数据集更新；`missing_new_edition_or_reissue == true` → 发出 `SSE 127`（`PermanentNavWarning`）；`out_of_date_warning == true` → 发出 `SSE 130`（`Warning`）。

### 3.3 轻量 UTF-8 INI 场景语法（零外部依赖）
- `[exchange_set]`（必填）：`id` 及 Stage 1/2 布尔开关；
- `[permit]`（可多节）：`dataset_id`、`ds_permit`、`dataset_permit`、`crc_valid`、`decryption_valid`、`days_remaining`、`stored_expired`；
- `[catalogue]`（可多节）：`id`、`product`、`version`、`direct_sa`、`schema_valid`；
- `[resource]`（可多节）：`id`、`file_name`、`product`、`support_file`、`sig_count`、`valid_sig_count`、`sa_anchored`、`dc_valid`、`schema_valid`、`cat_installed`、`cat_name`、`cat_version`、`cat_compatible`、`is_update`、`installed_update`、`update_number`、`missing_ne`、`out_of_date`。
- 缺失文件、缺 `[exchange_set]`、非法整数/布尔值或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--import-sse-spec <file>`：加载并评估场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-import-sse`：输出 `format_import_sse_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--import-sse-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Import SSE Gate` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+X`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Import Gate Summary**：Exchange Set 裁决状态（`ACCEPTED` / `VIEW_WITH_WARNING` / `REJECTED`）、中止阶段（若有）、计数（`Installed`、`ViewWarn`、`Rejected`、`Perm-Warn`、`Warn`）与活动永久禁航提示条；
  2. **SSE Diagnostics Table**：精简列宽展示 `Code`（`SSE 1xx`）、`Stage`、`Disp`（`REJECT`/`PERM_WARN`/`WARN`）、`Target` 与消息摘要，零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#201 一次双绿经验）
- `Import SSE Gate` 面板及其**全部子控件**必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_import_sse`
覆盖：
1. 全部 31 项 Table B-1 代码注册完整，`lookup_sse_spec` 拒绝未定义码（`112, 116, 119, 124`）；
2. 消息模板占位符替换与缺省回退；
3. Stage 1 `CATALOG.SIGN`/SA 信任链/过期证书（`SSE 105/108/122/134`）整包熔断；
4. Stage 2 Permit 时钟/CRC/解密/到期（`SSE 113/114/115/120` `<= 30d` 边界及 `SSE 125` 保留可看 + 永久禁航提示）；
5. Stage 3 多签名全通过（`SSE 103/109/132`）；
6. Stage 4 Schema 与 SA 直签目录门禁（`SSE 128/129/131/133`）；
7. Stage 5 非序贯更新（`SSE 123`）与现势性（`SSE 127`/`130`）；
8. INI 合法/非法解析路径与 `format_import_sse_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_import_sse`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_import_sse$"`。
- CLI `--dump-import-sse` 退码 `0`，非法/缺失 `--import-sse-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_IMPORT_SSE_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `sse_default_off.png`：默认折叠基线（零回归）；
  2. `sse_day_panel.png`：Day 调色板展开 `Import SSE Gate` 面板；
  3. `sse_dusk_panel.png`：Dusk 调色板展开 `Import SSE Gate` 面板；
  4. `sse_night_panel.png`：Night 调色板展开 `Import SSE Gate` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
