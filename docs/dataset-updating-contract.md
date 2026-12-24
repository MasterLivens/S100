# `IHO-S100-DATASET-UPDATING` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-DATASET-UPDATING`
- **规范依据**：IHO S-98 Ed 2.0.0 **§20.4**（*Updating Datasets on ECDIS*：§20.4.2.3 Update Log File 4 项必填字段与严格按 `(edition_number, update_number)` 判序；§20.4.3.1 SECOM (IEC 63173-2) 离线服务注册表选择/订阅管理/数据集接收确认；§20.4.3.2–§20.4.3.5 顺序连续性、Part 15 认证/完整性优先门禁与用户消息合并但全量落日志、非 SysDB 图幅丢弃与按发证机构汇总的 5 项必填 Summary Report）及 **§20.5**（`S100_Purpose` 全生命周期：`NewDataset`/`NewEdition`/`Update`/`Reissue`/`Cancellation`/`Termination`，在用图幅失败永久指示 `"Chart information not up to date"`，取消图幅加载报告与 OEM 双策略 `BlockView` / `ViewWithWarning` 标准原文警示）
- **基线提交**：`origin/main` = `c26a015968295b26c6613bd3e7ea407fe8c76eac`（`IHO-S100-DISPLAY-CONTROLS` 正式 Closed，CI #206 `51522347618` 双绿：Ubuntu 117/117、Windows 112/112）
- **输入 BRIEF**：`/workspace/research/iho-s100-dataset-updating/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部依赖、零真实网络访问）：
  - `include/s100/dataset_updating.hpp`
  - `src/core/dataset_updating.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`
- 双 CTest 与构建/CI 接线：
  - `tests/test_dataset_updating.cpp` → CTest **`s100_dataset_updating`**（原生）
  - `tests/test_viewer_dataset_updating.cpp` → CTest **`viewer_dataset_updating`**（Qt6 离屏）
  - `CMakeLists.txt`（注册上述核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_dataset_updating$"`）

### 1.2 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`exchange_set.*`、`alerts.*`、`pick.*`、`pick_governance.*`、`data_limits.*`、`official_priority.*`、`language_selection.*`、`dual_fuel.*`、`projected_data.*`、`dataset_overlaps.*`、`context_parameters.*`、`catalogue_registry.*`、`tidal_stream_panel.*`、`support_files.*`、`host_adapter.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 117 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

### 1.3 Out of Scope
- 不发起任何真实 HTTP/SECOM 网络请求、不改动既有 `sysdb.*` / `exchange_set.*` 底层 ISO 8211 更新路径。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/dataset_updating.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部依赖：

```cpp
enum class UpdateApplicationType : std::uint8_t {
  Automatic = 1,
  Manual = 2
};

enum class DatasetPurpose : std::uint8_t {
  NewDataset = 1,
  NewEdition = 2,
  Update = 3,
  Reissue = 4,
  Cancellation = 5,
  Termination = 6
};

enum class UpdateDisposition : std::uint8_t {
  Applied = 1,
  RejectedAuthIntegrity = 2,
  RejectedSequenceGap = 3,
  RejectedDuplicateOrStale = 4,
  DiscardedNotInSysdb = 5,
  CancelledBlocked = 6,
  CancelledViewWithWarning = 7
};

enum class CancelledDatasetPolicy : std::uint8_t {
  BlockView = 1,        // §20.5 option (1): cancelled dataset cannot be viewed
  ViewWithWarning = 2   // §20.5 option (2): viewable with verbatim mandatory warning
};

enum class SecomSubscriptionStatus : std::uint8_t {
  Unsubscribed = 1,
  Pending = 2,
  Active = 3,
  Suspended = 4,
  Expired = 5
};

enum class DatasetUpdatingVerdict : std::uint8_t {
  Pass = 1,
  PassWithNotices = 2,
  AttentionRequired = 3
};

struct SecomServiceEntry {
  std::string service_id;
  std::string service_name;
  std::string product_spec;       // e.g. "S-101", "S-124", "S-129"
  std::string issuing_authority;
  bool selected{false};
  SecomSubscriptionStatus subscription_status{SecomSubscriptionStatus::Unsubscribed};
  std::string endpoint_uri;       // Pure offline metadata
};

struct SecomReceiptAck {
  std::string service_id;
  std::string dataset_id;
  int edition_number{0};
  int update_number{0};
  std::string acknowledged_at;
  bool acknowledged{false};
};

struct SysdbDatasetState {
  std::string dataset_id;
  std::string product_spec;
  std::string issuing_authority;
  int edition_number{1};
  int update_number{0};
  std::string issue_date;
  bool in_use_displayed{false};
  bool in_use_largest_scale_alert{false};
  bool sequential_updating{true};
  bool cancelled{false};
  bool terminated{false};
};

struct DatasetUpdateEvent {
  std::string applied_at;         // Required ISO-8601 date (time optional)
  std::string dataset_id;
  std::string product_spec;
  std::string issuing_authority;
  DatasetPurpose purpose{DatasetPurpose::Update};
  int edition_number{1};
  int update_number{0};
  std::string issue_date;
  UpdateApplicationType application_type{UpdateApplicationType::Automatic};
  bool auth_integrity_passed{true};
  std::string sse_code;           // Optional e.g. "SSE 06", "SSE 26"
  std::string anomaly_detail;     // Optional detail
  std::string secom_service_id;   // Optional SECOM origin
};

struct UpdateLogEntry {
  std::string applied_at;         // §20.4.2.3.1
  std::string dataset_id;         // §20.4.2.3.2
  std::string product_spec;       // §20.4.2.3.2
  int edition_number{0};          // §20.4.2.3.2
  int update_number{0};           // §20.4.2.3.2
  std::vector<std::string> anomalies; // §20.4.2.3.3 (every anomaly logged verbatim)
  UpdateApplicationType application_type{UpdateApplicationType::Automatic}; // §20.4.2.3.4
  DatasetPurpose purpose{DatasetPurpose::Update};
  UpdateDisposition disposition{UpdateDisposition::Applied};
  bool applied{false};
};

struct AffectedDatasetSummary {
  std::string dataset_id;         // §20.4.3.5.3
  int edition_number{0};          // §20.4.3.5.4
  std::string issue_date;         // §20.4.3.5.4
  std::size_t update_count{0};    // §20.4.3.5.5
  std::vector<int> update_numbers;
};

struct AuthoritySummaryReport {
  std::string issuing_authority;  // §20.4.3.5.1
  std::vector<int> update_numbers;// §20.4.3.5.2
  std::vector<AffectedDatasetSummary> affected_datasets; // §20.4.3.5.3–.5
};

struct CancelledDatasetNotice {
  std::string dataset_id;
  bool viewable{false};
  std::string warning_message;    // Verbatim S-98 §20.5 text when ViewWithWarning
};

struct DatasetUpdatingSpec {
  CancelledDatasetPolicy cancelled_policy{CancelledDatasetPolicy::BlockView};
  bool combine_auth_integrity_notices{true};
  std::vector<SysdbDatasetState> initial_sysdb;
  std::vector<DatasetUpdateEvent> events;
  std::vector<SecomServiceEntry> secom_services;
};

struct DatasetUpdatingReport {
  CancelledDatasetPolicy cancelled_policy{CancelledDatasetPolicy::BlockView};
  DatasetUpdatingVerdict verdict{DatasetUpdatingVerdict::Pass};
  std::size_t applied_count{0};
  std::size_t rejected_count{0};
  std::size_t discarded_count{0};
  std::size_t cancelled_count{0};
  bool not_up_to_date_indication{false};
  std::string not_up_to_date_text; // "Chart information not up to date" when active
  std::vector<std::string> not_up_to_date_datasets;
  std::string combined_auth_integrity_notice;
  std::vector<CancelledDatasetNotice> cancelled_notices;
  std::vector<UpdateLogEntry> log_entries;
  std::vector<AuthoritySummaryReport> authority_summaries;
  std::size_t secom_total_services{0};
  std::size_t secom_selected_services{0};
  std::size_t secom_active_subscriptions{0};
  std::vector<SecomReceiptAck> secom_receipt_acks;
  std::vector<SysdbDatasetState> final_sysdb;
};

// Evaluates S-98 §20.4 & §20.5 dataset updating governance.
DatasetUpdatingReport evaluate_dataset_updating(const DatasetUpdatingSpec& spec);

// Zero-dependency UTF-8 INI loader for [policy], [sysdb.<id>], [event.<id>], [secom.<id>].
bool parse_dataset_updating_ini(std::string_view text,
                                DatasetUpdatingSpec* out,
                                std::string* error = nullptr);
bool load_dataset_updating_spec(const std::filesystem::path& path,
                                DatasetUpdatingSpec* out,
                                std::string* error = nullptr);

// Deterministic plain-text report for CLI --dump-dataset-updating & CTest.
std::string format_dataset_updating_text(const DatasetUpdatingReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 认证/完整性优先门禁与日志全量落账（§20.4.2.3 & §20.4.3.3）
- `!auth_integrity_passed` 的更新**严禁应用**（`RejectedAuthIntegrity`，不修改 `SysdbDatasetState`）；
- 当多条事件认证/完整性失败且 `combine_auth_integrity_notices == true` 时，可汇总为单条 `combined_auth_integrity_notice` 防刷屏，但 **`log_entries` 中每条失败必须独立逐条记录全部异常（4 项必填字段齐全）**；
- 目标图幅处于在用状态（`in_use_displayed || in_use_largest_scale_alert`）且更新失败时，触发永久指示 `not_up_to_date_indication = true`、`not_up_to_date_text = "Chart information not up to date"` 并登记至 `not_up_to_date_datasets`。

### 3.2 适用性与按 `(edition_number, update_number)` 判序（§20.4.3.2 & §20.4.3.4）
- `purpose == Update` 且目标图幅不在当前 SysDB 中 → `DiscardedNotInSysdb`（落日志，不触发 `"Chart information not up to date"`）；
- **严禁用 `issue_date` 判序**：同日多条连续更新（如 `UPD 2` 与 `UPD 3` 同为 `"2026-12-24"`）必须按 `(edition_number, update_number)` 正常通过；
- `sequential_updating == true` 且 `edition_number == cur.edition_number`：`update_number == cur.update_number + 1` 应用；`update_number > cur.update_number + 1` 判 `RejectedSequenceGap`（在用图幅触发 `"Chart information not up to date"`）；`update_number <= cur.update_number` 判 `RejectedDuplicateOrStale`；已 `terminated` 图幅拒绝后续普通 `Update`。

### 3.3 `S100_Purpose` 全生命周期与取消图幅双策略（§20.5）
- `NewDataset`：新增至 SysDB；
- `NewEdition`：替换旧 Edition 及历史更新，重置至新 `edition_number`/`update_number`；
- `Reissue`：替换原图幅及截至发布日的历史更新，允许后续更新自该 `Reissue` 的 `update_number` 连续递增；
- `Cancellation`：标记 `cancelled = true` 并生成 `CancelledDatasetNotice`：
  - `BlockView`：`disposition = CancelledBlocked`，`viewable = false`；
  - `ViewWithWarning`：`disposition = CancelledViewWithWarning`，`viewable = true`，`warning_message` 必须严格等于：
    `"Dataset <name> has been cancelled and may not be up to date. Under no circumstances should it be used for primary navigation"`；
- `Termination`：标记 `terminated = true`，拒绝后续普通更新。

### 3.4 Issuing Authority 5 项摘要报告与 SECOM 离线管理（§20.4.3.1 & §20.4.3.5）
- 按 `issuing_authority` 字典序汇总已应用/收到的更新，完整输出 5 项必填字段（发证机构、更新号列表、受影响图幅 ID、Edition & `issue_date`、更新条数）；
- SECOM 离线模型统计注册表服务总数、已选服务数、Active 订阅数，并对来自已选且 `Active` 的 SECOM 服务且被接收的事件生成 `SecomReceiptAck`（零网络请求）。

### 3.5 轻量 UTF-8 INI 语法（零外部依赖）
- `[policy]`（可选）：`cancelled_policy`（`block_view`/`view_with_warning`）、`combine_auth_notices`（bool）；
- `[sysdb.<id>]`（可多节）：`dataset_id`、`product_spec`、`issuing_authority`、`edition_number`、`update_number`、`issue_date`、`in_use_displayed`、`in_use_largest_scale_alert`、`sequential_updating`、`cancelled`；
- `[event.<id>]`（至少 1 节）：`applied_at`（必填）、`dataset_id`（必填）、`product_spec`、`issuing_authority`、`purpose`、`edition_number`、`update_number`、`issue_date`、`application_type`（`automatic`/`manual`）、`auth_integrity_passed`、可选 `sse_code`/`anomaly_detail`/`secom_service_id`；
- `[secom.<id>]`（可多节）：`service_id`、`service_name`、`product_spec`、`issuing_authority`、`selected`、`subscription_status`、`endpoint_uri`。
- 缺失文件、非法枚举/整数、缺必填字段、无 `[event.*]` 或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变）
- `--dataset-updating-spec <file>`：加载并评估场景 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-dataset-updating`：输出 `format_dataset_updating_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--dataset-updating-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Dataset Updating` 面板
- **默认折叠**（`setVisible(false)`），顶栏不新增按钮（**顶栏零增宽**），主窗口严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+U`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Updating Governance Summary**：Verdict、Applied/Rejected/Discarded 计数、Permanent Indication（`"Chart information not up to date"` 状态）、Cancelled Policy & Notices、SECOM Selected/Active/Acks 摘要；
  2. **Update Log & Authority Summary Table**：精简列宽展示更新日志条目（图幅/Ed/Upd、类型 Auto/Manual、结果与异常）及发证机构 5 项摘要要点，零截断、零水平滚动条。

### 4.3 跨平台 Windows Night 布局硬约束（沿用 CI #186–#206 一次双绿经验）
- `Dataset Updating` 面板及其**全部子控件**必须显式 `QStyleFactory::create("Fusion")` 并套用显式 Day / Dusk / Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度分级断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_dataset_updating`
覆盖：
1. Update Log File 4 项必填字段与同日多条更新按 `(edition, update)` 判序；
2. Part 15 认证/完整性失败拦截（不修改 SysDB）、合并用户提示但逐条落日志；
3. 序列断裂（`RejectedSequenceGap`）、重复/过时（`RejectedDuplicateOrStale`）与非 SysDB 图幅丢弃（`DiscardedNotInSysdb`）；
4. 5 字段 Issuing Authority Summary Report 字典序确定性汇总；
5. SECOM 服务选择、订阅状态计数与 `SecomReceiptAck` 接收确认；
6. `S100_Purpose` 全 6 种生命周期、在用图幅失败永久提示 `"Chart information not up to date"`、取消图幅 `BlockView` 与 `ViewWithWarning` 标准原文警示；
7. INI 合法/非法路径与 `format_dataset_updating_text` 确定性断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_dataset_updating`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_dataset_updating$"`。
- CLI `--dump-dataset-updating` 退码 `0`，非法/缺失 `--dataset-updating-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_DATASET_UPDATING_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `du_default_off.png`：默认折叠基线（零回归）；
  2. `du_day_panel.png`：Day 调色板展开 `Dataset Updating` 面板；
  3. `du_dusk_panel.png`：Dusk 调色板展开 `Dataset Updating` 面板；
  4. `du_night_panel.png`：Night 调色板展开 `Dataset Updating` 面板（`night_panel_luma < 60` 且严格低于 Dusk，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
