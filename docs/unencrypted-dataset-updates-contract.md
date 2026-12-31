# `IHO-S164-UNENCRYPTED-DATASET-UPDATES` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-UNENCRYPTED-DATASET-UPDATES`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 2.2 & 2.3**（`§2.2.1 InitialPowerUp`、`§2.2.2 PowerUp`、`§2.2.3 AdditionalCell`、`§2.2.4 RemoveCell`、`§2.2.5 CorruptData`、`§2.3.1 CorruptUpdate`、`§2.3.2 SequentialUpdate`、`§2.3.3 InvalidSequence`、`§2.3.4 NewerEdition`、`§2.3.5 OlderEdition`、`§2.3.6 ReIssue`、`§2.3.7 UpdateRejection`，lines 595–1081；援引 **IEC 61174 / 4.4.1, 4.4.2, 6.8.16.1**）
- **基线提交**：`origin/main` = `c4cb590583b6dce24dab965a06d94060cffbfb05`（`IHO-S164-CATALOGUE-LOADING` 正式 Closed，CI `52964668640` 双绿：Ubuntu 215/215、Windows 210/210）
- **输入 BRIEF**：`/workspace/research/iho-s164-unencrypted-dataset-updates/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，收官 S-164 第 2 章 100% 闭环；直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `dataset_updating.*`、`catalogue_loading_audit.*`、`manual_updates_audit.*`、`senc_permit_lifecycle.*`、`sysdb.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/unencrypted_dataset_updates.hpp`
  - `src/core/unencrypted_dataset_updates.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_unencrypted_dataset_updates.cpp` → CTest **`s164_unencrypted_dataset_updates`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_unencrypted_dataset_updates.cpp` → CTest **`viewer_unencrypted_dataset_updates`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_unencrypted_dataset_updates$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`dataset_updating.*`、`catalogue_loading_audit.*`、`manual_updates_audit.*`、`senc_permit_lifecycle.*`、`sysdb.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 215 项 CTest 零回归**（Ubuntu 215 / Windows 210），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/unencrypted_dataset_updates.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class UduIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class UduVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class UduLoadAction : std::uint8_t { InitialPowerUp = 1, SysDbMetadata = 2, AdditionalCell = 3, RemoveCell = 4, CorruptData = 5 };
enum class UduUpdateKind : std::uint8_t { CorruptUpdate = 1, Sequential = 2, InvalidSequence = 3, NewerEdition = 4, OlderEdition = 5, ReIssue = 6 };

struct UduDatasetLoadCheck {
  std::string check_id;
  std::string dataset_id;             // e.g. "101AA00X0001.000", "102AA00X0001.h5", "124AA00X01NE.gml"
  std::string product_id;             // e.g. "S-101", "S-102", "S-104", "S-111", "S-124", "S-129"
  UduLoadAction action{UduLoadAction::SysDbMetadata};
  bool powerup_config_ready{true};    // §2.2.1 (8m contour/depth, pos 32°29.66'S 060°55.86'E, hdg 234.0°)
  int expected_edtn{1};
  int observed_edtn{1};
  int expected_updn{0};
  int observed_updn{0};
  std::string expected_uadt;          // YYYY-MM-DD
  std::string observed_uadt;
  std::string expected_isdt;          // YYYY-MM-DD
  std::string observed_isdt;
  bool coverage_synced{true};         // §2.2.3 / §2.2.4
  bool warning_shown{false};          // Required true for CorruptData
  bool install_rejected{false};       // Required true for CorruptData
};

struct UduAutoUpdateCheck {
  std::string check_id;
  std::string dataset_id;
  UduUpdateKind kind{UduUpdateKind::Sequential};
  int applied_count{0};               // e.g. 5 for Sequential, 3 for InvalidSequence
  int expected_applied_count{0};
  int rejected_count{0};              // e.g. 2 for InvalidSequence
  int expected_rejected_count{0};
  bool base_chart_preserved{true};    // Must stay true on CorruptUpdate / rejected updates
  bool summary_5_fields_complete{true}; // §2.3.2: authority, updn, dataset, edtn/date, total count
  bool date_range_reviewable{true};   // §2.3.2
  bool permanent_not_up_to_date_shown{false}; // §2.3.3 / §2.3.4 before recovery
  bool recovered_and_cleared{false};  // §2.3.4 after Ed.2 base+update loaded
  bool edition_mismatch_reported{false}; // §2.3.5 e.g. "Incorrect Edition Number 1: expecting 2"
  bool warning_or_error_reported{false};
};

struct UduManualRejectionCheck {
  std::string check_id;
  std::string dataset_id;             // e.g. "101AA00X01SW.001"
  std::string feature_label;
  bool auto_update_loaded{true};
  bool hard_deleted_silently{false};  // Must be false
  bool feature_retained_visible{true};// Must be true
  bool manual_delete_annotated{true}; // Must be true
};

struct UduScenario {
  std::string scenario_name;
  std::vector<UduDatasetLoadCheck> load_checks;
  std::vector<UduAutoUpdateCheck> update_checks;
  std::vector<UduManualRejectionCheck> rejection_checks;
};

struct UduValidationIssue {
  UduIssueSeverity severity{UduIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct UnencryptedDatasetUpdatesReport {
  UduVerdict verdict{UduVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int load_check_count{0};
  int update_check_count{0};
  int rejection_check_count{0};
  int corrupt_or_rejected_count{0};
  int permanent_outdated_active_count{0};
  int manual_rejection_annotated_count{0};
  std::vector<UduValidationIssue> issues;
};

const char* udu_verdict_name(UduVerdict v);
const char* udu_load_action_name(UduLoadAction a);
const char* udu_update_kind_name(UduUpdateKind k);
UduScenario builtin_s164_unencrypted_dataset_updates_scenario();
UnencryptedDatasetUpdatesReport evaluate_unencrypted_dataset_updates(const UduScenario& scenario);
bool parse_unencrypted_dataset_updates_ini(std::string_view text, UduScenario& out, std::string& error);
bool load_unencrypted_dataset_updates_file(const std::string& path, UduScenario& out, std::string& error);
std::string format_unencrypted_dataset_updates_summary(const UnencryptedDatasetUpdatesReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：3 类检查数组均为空；空/重复 `check_id`；空 `dataset_id`/`product_id`/`feature_label`；负的 `edtn`/`updn`/计数字段。
2. **`DatasetLoadOrSysDbViolation`**（§2.2.1–§2.2.5）：
   - `InitialPowerUp`：`!powerup_config_ready`；
   - `SysDbMetadata`：`observed_edtn != expected_edtn || observed_updn != expected_updn || observed_uadt != expected_uadt || observed_isdt != expected_isdt`；
   - `AdditionalCell` / `RemoveCell`：`!coverage_synced`；
   - `CorruptData`：`!warning_shown || !install_rejected`。
3. **`SequentialOrReissueUpdateViolation`**（§2.3.2 & §2.3.6）：
   - `Sequential`：`applied_count != expected_applied_count || rejected_count != 0 || !summary_5_fields_complete || !date_range_reviewable`；
   - `ReIssue`：`applied_count != expected_applied_count || rejected_count != 0 || permanent_not_up_to_date_shown`。
4. **`FaultyOrOutOfOrderUpdateViolation`**（§2.3.1, §2.3.3, §2.3.4, §2.3.5）：
   - `CorruptUpdate`：`!base_chart_preserved || !warning_or_error_reported || rejected_count != expected_rejected_count`；
   - `InvalidSequence`：`applied_count != expected_applied_count || rejected_count != expected_rejected_count || !base_chart_preserved || (!recovered_and_cleared && !permanent_not_up_to_date_shown)`；
   - `NewerEdition`：`!base_chart_preserved || !warning_or_error_reported || (recovered_and_cleared ? permanent_not_up_to_date_shown : !permanent_not_up_to_date_shown)`；
   - `OlderEdition`：`!base_chart_preserved || rejected_count != expected_rejected_count || !edition_mismatch_reported`。
5. **`ManualUpdateRejectionViolation`**（§2.3.7）：`!auto_update_loaded || hard_deleted_silently || !feature_retained_visible || !manual_delete_annotated`。

### 3.2 冻结的三类 `Warning` 规则
1. **`CorruptOrEditionMismatchRejected`（`Warning`）**：损坏数据集/损坏更新/旧版更新已被合规拦截、报错并保全底图（§2.2.5 / §2.3.1 / §2.3.5）。
2. **`ChartNotUpToDateIndicatorActive`（`Warning`）**：乱序或新版更新拒载后，系统合规持续展示永久指示 `"Chart information not up-to-date"`（§2.3.3 / §2.3.4）。
3. **`AutoUpdateRejectedWithManualAnnotation`（`Warning`）**：船员手工否决自动更新要素后，要素合规保留显示并附带人工更新删除标注（§2.3.7）。

### 3.3 内置参考套件
`builtin_s164_unencrypted_dataset_updates_scenario()` 覆盖 §2.2.1–§2.2.5 与 §2.3.1–§2.3.7 全部 12 项：
- PowerUp（8 m 安全等深线/水深、`32°29.66'S, 060°55.86'E`、`234.0°`）、多产品（`S-101`/`S-102`/`S-104`/`S-111`/`S-124`/`S-129`）系统数据库元数据核验、增量新增、移除 `101AA00X0001.000`、损坏数据拒载；
- 损坏更新中止、`.001`–`.005` 顺序更新 + 5 项必填摘要与日期审阅、乱序更新（装 3 拒 2 + 永久过时指示）、新版更新拒载与安装 Ed.2 后清除指示、旧版更新拒载与版次原因上报、`Upd.1 → Re-issue(Upd.3) → Upd.4` 重发衔接；
- `101AA00X01SW.001` 人工否决保留显示并带删除标注；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_unencrypted_dataset_updates` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[load]`、`[update]`、`[manual_rejection]`；
- 未知节名或非法枚举/布尔/整数返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--unencrypted-dataset-updates <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-unencrypted-dataset-updates`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Unencrypted Updates (S-164 §2.2–§2.3)`；快捷键 **`Ctrl+Shift+Alt+H`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_unencrypted_dataset_updates$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_UNENCRYPTED_DATASET_UPDATES_OUT_DIR`** 导出 4 张 `1280×800` PNG：`udu_default_off.png`、`udu_day_panel.png`、`udu_dusk_panel.png`、`udu_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_unencrypted_dataset_updates` 覆盖 §2.2.1–§2.2.5 & §2.3.1–§2.3.7 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_unencrypted_dataset_updates` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **217/217 Passed**，既有 215 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
