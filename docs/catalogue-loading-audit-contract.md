# `IHO-S164-CATALOGUE-LOADING` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-CATALOGUE-LOADING`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 2.1 – Catalogue Loading and System Initialisation**（`§2.1.1 InitialCatalogues`、`§2.1.2 InvalidCatalogues`、`§2.1.3 InvalidPC`、`§2.1.4 OutOfSequenceCatalogues`、`§2.1.5 UpdateCatalogues`、`§2.1.6 NewCatalogues`，lines 407–608；援引 **IHO S-98 Annex C C-21.1**）
- **基线提交**：`origin/main` = `3b502c4f4a046fc67bc7c05ef16a290a0ddc1780`（`IHO-S164-SENC-PERMIT-LIFECYCLE` 正式 Closed，CI #257 `52956973612` 双绿：Ubuntu 213/213、Windows 208/208）
- **输入 BRIEF**：`/workspace/research/iho-s164-catalogue-loading/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `catalogue_registry.*`、`feature_catalogue.*`、`portrayal_catalogue.*`、`interoperability_catalogue.*`、`senc_permit_lifecycle.*` 及 `catalogues/` 目录**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/catalogue_loading_audit.hpp`
  - `src/core/catalogue_loading_audit.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_catalogue_loading_audit.cpp` → CTest **`s164_catalogue_loading_audit`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_catalogue_loading_audit.cpp` → CTest **`viewer_catalogue_loading_audit`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_catalogue_loading_audit$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`catalogue_registry.*`、`feature_catalogue.*`、`portrayal_catalogue.*`、`senc_permit_lifecycle.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 213 项 CTest 零回归**（Ubuntu 213 / Windows 208），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/catalogue_loading_audit.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class ClaIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class ClaVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class ClaCatalogueKind : std::uint8_t { FeatureCatalogue = 1, PortrayalCatalogue = 2 };
enum class ClaRejectReason : std::uint8_t { InvalidFc = 1, InvalidPc = 2, OutOfSequence = 3 };

struct ClaInitialCatalogueCheck {
  std::string check_id;
  std::string product_id;             // e.g. "S-101"
  ClaCatalogueKind kind{ClaCatalogueKind::FeatureCatalogue};
  std::string expected_version;       // e.g. "1.1.0"
  std::string observed_version;
  std::string expected_issue_date;    // YYYY-MM-DD
  std::string observed_issue_date;
  bool reported_at_startup{true};
};

struct ClaRejectedLoadCheck {
  std::string check_id;
  std::string product_id;             // e.g. "S-101"
  ClaCatalogueKind kind{ClaCatalogueKind::FeatureCatalogue};
  ClaRejectReason reason{ClaRejectReason::InvalidFc};
  bool install_rejected{true};        // Must be true
  bool user_error_reported{true};     // Must be true
  bool existing_catalogue_preserved{true}; // Zero corruption / rollback guaranteed
};

struct ClaUpdateCoexistenceCheck {
  std::string check_id;
  std::string product_id;             // e.g. "S-101" (upgrade) or "S-102"/"S-104"/"S-111"/"S-124" (new)
  ClaCatalogueKind kind{ClaCatalogueKind::FeatureCatalogue};
  bool is_new_product{false};
  std::string expected_active_version;
  std::string observed_active_version;
  std::string expected_effective_date;// YYYY-MM-DD
  std::string observed_effective_date;
  bool companion_dataset_loaded{true};// New-version data loads after upgrade
  bool existing_s101_unaffected{true};// Required true when is_new_product == true
};

struct ClaScenario {
  std::string scenario_name;
  std::vector<ClaInitialCatalogueCheck> initial_checks;
  std::vector<ClaRejectedLoadCheck> rejected_checks;
  std::vector<ClaUpdateCoexistenceCheck> update_coexistence_checks;
};

struct ClaValidationIssue {
  ClaIssueSeverity severity{ClaIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct CatalogueLoadingAuditReport {
  ClaVerdict verdict{ClaVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int initial_check_count{0};
  int rejected_check_count{0};
  int update_coexistence_check_count{0};
  int rejected_preserved_count{0};
  int upgraded_catalogue_count{0};
  int new_product_coexisting_count{0};
  std::vector<ClaValidationIssue> issues;
};

const char* cla_verdict_name(ClaVerdict v);
const char* cla_catalogue_kind_name(ClaCatalogueKind k);
const char* cla_reject_reason_name(ClaRejectReason r);
ClaScenario builtin_s164_catalogue_loading_scenario();
CatalogueLoadingAuditReport evaluate_catalogue_loading_audit(const ClaScenario& scenario);
bool parse_catalogue_loading_audit_ini(std::string_view text, ClaScenario& out, std::string& error);
bool load_catalogue_loading_audit_file(const std::string& path, ClaScenario& out, std::string& error);
std::string format_catalogue_loading_audit_summary(const CatalogueLoadingAuditReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `product_id`；非法 ISO 日期（非 `YYYY-MM-DD`）。
2. **`InitialCatalogueBaselineViolation`**（§2.1.1）：`!reported_at_startup`、`expected_version.empty()`、`observed_version != expected_version`、或 `observed_issue_date != expected_issue_date`。
3. **`InvalidOrOutOfSeqNotRejected`**（§2.1.2–§2.1.4）：`!install_rejected`、`!user_error_reported`、或 `!existing_catalogue_preserved`。
4. **`CatalogueUpgradeViolation`**（§2.1.5）：`!is_new_product` 时，若 `observed_active_version != expected_active_version`、`observed_effective_date != expected_effective_date`、或 `!companion_dataset_loaded`，判 `Invalid`。
5. **`NewProductCoexistenceViolation`**（§2.1.6）：`is_new_product == true` 时，若 `observed_active_version != expected_active_version`、`observed_effective_date != expected_effective_date`、或 `!existing_s101_unaffected`，判 `Invalid`。

### 3.2 冻结的三类 `Warning` 规则
1. **`InvalidOrOutOfSeqCatalogueRejected`（`Warning`）**：损坏 FC、损坏 PC 或乱序目录已被合规拒载、向用户报错且既有目录零破坏回滚（§2.1.2–§2.1.4）。
2. **`CatalogueUpgradedAndDataLoaded`（`Warning`）**：合法目录更新已升级生效并成功加载配套新版数据集（§2.1.5）。
3. **`NewProductCatalogueCoexisting`（`Warning`）**：新产品规范目录（如 `S-102`/`S-104`/`S-111`/`S-124`）已注册并与既有 `S-101` 目录并行共存（§2.1.6）。

### 3.3 内置参考套件
`builtin_s164_catalogue_loading_scenario()` 覆盖 §2.1.1–§2.1.6 全部 6 项：
- `S-101` 初始 FC/PC 版本与发行日期核验；
- 损坏 FC（§2.1.2）、损坏 PC（§2.1.3）、乱序旧版目录（§2.1.4）拒载且既有目录零破坏；
- `S-101` 合法目录更新至新版本并加载配套新版数据（§2.1.5）；
- 新产品 `S-102` / `S-104` / `S-111` / `S-124` 目录注册并与 `S-101` 并行共存（§2.1.6）；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_catalogue_loading_audit` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[initial]`、`[rejected]`、`[update_coexistence]`；
- 未知节名或非法枚举/布尔/日期返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--catalogue-loading-audit <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-catalogue-loading-audit`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Catalogue Loading (S-164 §2.1)`；快捷键 **`Ctrl+Shift+Alt+G`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_catalogue_loading_audit$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_CATALOGUE_LOADING_AUDIT_OUT_DIR`** 导出 4 张 `1280×800` PNG：`cla_default_off.png`、`cla_day_panel.png`、`cla_dusk_panel.png`、`cla_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_catalogue_loading_audit` 覆盖 §2.1.1–§2.1.6 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_catalogue_loading_audit` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **215/215 Passed**，既有 213 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
