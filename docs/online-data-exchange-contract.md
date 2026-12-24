# `IHO-S100-ONLINE-EXCHANGE` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S100-ONLINE-EXCHANGE`
- **规范依据**：**IHO S-100 Ed 5.2.0（June 2024）Part 14 — *Online Data Exchange***（§14-1 至 §14-9 及 Appendix 14-A / 14-B / 14-C：`S100_OC_ServiceMetaData` / `S100_OC_Requirement` / `S100_OC_StatusType`、`S100_SV_ServiceIdentification` 资源 `operatedDataset` vs `operatesOn` 互斥校核、`S100_OC_ServiceInterface` / `S100_OC_Operation` / `S100_OC_ParameterBinding` 参数级编码覆写与回调接口校验、`SessionOriented` / `SessionLess` / `MessageStream` 通信模式，以及 §14-9.1 `StartSession` / `KeepAlive` / `GetMetaData` / `InvokeOperation` / `EndSession` 离线确定性会话生命周期审计与 ITU-T Rec X.667 UUID / URN 校核）
- **基线提交**：`origin/main` = `677e209602743d1627d57fa7c286afe0ed29eee1`（`IHO-S100-LANGUAGE-PACKS` 正式 Closed，CI #210 `51545142790` 双绿：Ubuntu 123/123、Windows 118/118）
- **输入 BRIEF**：`/workspace/research/iho-s100-online-data-exchange/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 离线确定性定位
- 本刀严格聚焦 S-100 Part 14 应用层/表示层离线合规建模与会话状态机仿真，**严禁引入任何真实网络 I/O、Socket 或 HTTP 客户端依赖**，确保 Ubuntu / Windows 双平台 CTest 100% 离线确定性可复现。

### 1.2 新增文件（仅限本刀）
- 纯 C++17 核心模块（零 Qt、零外部/网络依赖）：
  - `include/s100/online_data_exchange.hpp`
  - `src/core/online_data_exchange.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用 `da0a899` 的扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_online_data_exchange.cpp` → CTest **`s100_online_data_exchange`**（原生）
  - `tests/test_viewer_online_data_exchange.cpp` → CTest **`viewer_online_data_exchange`**（Qt6 离屏）
  - `CMakeLists.txt`（注册核心源文件与双 CTest）
  - `.github/workflows/ci.yml`（Windows CI 窄口精确放开 `-R "^viewer_online_data_exchange$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型绘制逻辑；
- **不得修改** `language_packs.*`、`interoperability_catalogue.*`、`language_selection.*`、`dataset_updating.*`、`display_controls.*`、`manual_update_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`update_review.*`、`update_status_report.*`、`sysdb.*`、`sysdb_overlays.*`、`exchange_set.*`、`catalogue_registry.*`、`alerts.*`、`pick.*` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 123 项 CTest 零回归**，双平台（Ubuntu + Windows）MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/online_data_exchange.hpp`）

所有符号置于 `namespace s100` 下，零 Qt / 零外部与网络依赖：

```cpp
enum class OdxCommMode : std::uint8_t {
  SessionOriented = 1,
  SessionLess = 2,
  MessageStream = 3
};

enum class OdxServiceTechnology : std::uint8_t {
  Soap = 1,
  Rest = 2,
  Corba = 3,
  Custom = 4
};

enum class OdxStatusType : std::uint8_t {
  Provisional = 1,
  Released = 2,
  Deprecated = 3,
  Deleted = 4
};

enum class OdxExchangePattern : std::uint8_t {
  OneWay = 1,
  RequestResponse = 2,
  RequestCallback = 3,
  PublishSubscribe = 4,
  Broadcast = 5
};

enum class OdxDirectionKind : std::uint8_t {
  In = 1,
  Out = 2,
  InOut = 3,
  Return = 4
};

enum class OdxEventType : std::uint8_t {
  StartSession = 1,
  KeepAlive = 2,
  GetMetaData = 3,
  InvokeOperation = 4,
  EndSession = 5
};

enum class OdxSessionState : std::uint8_t {
  Active = 1,
  Closed = 2,
  Expired = 3,
  Failed = 4
};

enum class OdxEventDisposition : std::uint8_t {
  Ok = 1,
  LoginFailed = 2,
  InvalidRequesterUrn = 3,
  InvalidSessionUuid = 4,
  ServiceDeleted = 5,
  UnknownSession = 6,
  SessionExpired = 7,
  SessionClosed = 8,
  UnknownOperation = 9,
  EmptyExchangeSetMetadata = 10
};

enum class OdxVerdict : std::uint8_t {
  Pass = 1,
  Degraded = 2,
  SessionRejected = 3,
  ServiceInvalid = 4
};

struct OdxRequirement {
  std::string id;
  std::string name;      // Single-line required
  std::string text;      // Required
  std::string rationale; // Required
  std::string reference; // Optional
  std::string author;    // Optional
};

struct OdxParameterBinding {
  std::string name;
  OdxDirectionKind direction{OdxDirectionKind::In};
  int min_occurs{1};
  int max_occurs{1};     // -1 denotes unbounded (*)
  std::string encoding;  // Empty inherits interface encoding, then technology default
};

struct OdxOperation {
  std::string name;
  std::vector<OdxParameterBinding> parameters;
};

struct OdxConsumerInterface {
  std::string name;
  std::string description;
  std::vector<std::string> operations;
};

struct OdxServiceInterface {
  std::string interface_id;
  OdxServiceTechnology technology{OdxServiceTechnology::Rest};
  std::string custom_technology;
  std::vector<std::string> interface_descriptions; // >= 1 non-empty URL
  OdxExchangePattern exchange_pattern{OdxExchangePattern::RequestResponse};
  std::string encoding;                            // Interface-level default encoding
  bool has_consumer_interface{false};
  OdxConsumerInterface consumer_interface;
  std::vector<OdxOperation> operations;
};

struct OdxServiceIdentification {
  std::string service_type;
  std::string service_type_version;
  std::string service_standard;
  std::string profile;
  std::vector<std::string> operated_datasets;
  std::vector<std::string> operates_on;
};

struct OdxServiceMetaData {
  std::string service_id;
  std::string name;        // Single-line required
  std::string version;     // (name, version) unique
  std::string description;
  std::vector<std::string> keywords;
  std::string feature_catalogue_url;
  OdxStatusType status{OdxStatusType::Released};
  OdxCommMode comm_mode{OdxCommMode::SessionOriented};
  OdxServiceIdentification identification;
  std::vector<OdxRequirement> requirements;
  std::vector<OdxServiceInterface> interfaces;
};

struct OdxSessionEvent {
  std::int64_t timestamp_sec{0};
  OdxEventType type{OdxEventType::StartSession};
  std::string service_id;
  std::string requester_urn;   // StartSession
  std::string session_id;      // Returned by StartSession, or input for others
  std::string operation_name;  // InvokeOperation
  std::string exchange_set_ref;// GetMetaData
  std::string message;         // Optional login failure / detail
};

struct OdxValidationIssue {
  std::string service_id;
  std::string code;            // e.g. DuplicateServiceVersion, MissingRequirement, OperatedResourceConflict,
                               // MissingInterfaceDescription, MissingConsumerInterface, MissingSessionOperation,
                               // InvalidMultiplicity, ServiceDeprecated, ServiceProvisional, ServiceDeleted
  bool blocking{true};         // true => ServiceInvalid; false => Degraded warning
  std::string detail;
};

struct OdxResolvedParameter {
  std::string service_id;
  std::string interface_id;
  std::string operation_name;
  std::string parameter_name;
  OdxDirectionKind direction{OdxDirectionKind::In};
  std::string effective_encoding;
  bool overridden{false};
};

struct OdxEventResult {
  std::int64_t timestamp_sec{0};
  OdxEventType type{OdxEventType::StartSession};
  std::string service_id;
  std::string session_id;
  std::string operation_name;
  OdxEventDisposition disposition{OdxEventDisposition::Ok};
  OdxSessionState resulting_state{OdxSessionState::Active};
  std::vector<std::string> effective_encodings;
  std::string detail;
};

struct OdxSessionSummary {
  std::string session_id;
  std::string service_id;
  std::string requester_urn;
  OdxSessionState state{OdxSessionState::Active};
  std::int64_t started_at_sec{0};
  std::int64_t last_activity_sec{0};
  std::int64_t expires_at_sec{0};
  std::size_t keep_alive_count{0};
  std::size_t operation_count{0};
};

struct OnlineDataExchangeSpec {
  std::int64_t session_timeout_sec{300}; // Must be > 0
  std::vector<OdxServiceMetaData> services;
  std::vector<OdxSessionEvent> events;
};

struct OnlineDataExchangeReport {
  OdxVerdict verdict{OdxVerdict::Pass};
  bool service_valid{true};
  std::int64_t session_timeout_sec{300};
  std::size_t total_services{0};
  std::size_t blocking_issue_count{0};
  std::size_t warning_issue_count{0};
  std::size_t total_events{0};
  std::size_t ok_event_count{0};
  std::size_t rejected_event_count{0};
  std::vector<OdxValidationIssue> issues;
  std::vector<OdxResolvedParameter> resolved_parameters;
  std::vector<OdxEventResult> event_results;
  std::vector<OdxSessionSummary> sessions;
};

bool is_valid_x667_uuid(std::string_view value);
bool is_valid_urn(std::string_view value);

OnlineDataExchangeReport evaluate_online_data_exchange(const OnlineDataExchangeSpec& spec);

bool parse_online_data_exchange_ini(std::string_view text,
                                    OnlineDataExchangeSpec* out,
                                    std::string* error = nullptr);
bool load_online_data_exchange_spec(const std::filesystem::path& path,
                                    OnlineDataExchangeSpec* out,
                                    std::string* error = nullptr);

std::string format_online_data_exchange_text(const OnlineDataExchangeReport& report);
```

---

## 3. 核心业务规则（MUST）

### 3.1 服务元数据、状态与互斥校验（§14-8.1–§14-8.3）
- **唯一 `(name, version)`**：出现重复 `(name, version)` 记录阻断项 `DuplicateServiceVersion`；`name` 不得含换行。
- **需求完整性**：每项服务至少 1 条有效 `OdxRequirement`（`id`/`name`/`text`/`rationale` 非空，`name` 无换行），否则阻断项 `MissingRequirement`。
- **资源互斥红线（§14-8.3.1）**：同一资源同时出现在 `operated_datasets` 与 `operates_on` 中 → 阻断项 `OperatedResourceConflict`。
- **服务状态（§14-8.2.3）**：`Deprecated` / `Provisional` 记非阻断告警 `ServiceDeprecated` / `ServiceProvisional`（触发 `Degraded`）；`Deleted` 服务禁止新建会话（`StartSession` 返回 `ServiceDeleted`）。
- **接口与参数校验**：至少 1 个接口与至少 1 个操作；接口缺 `interface_descriptions` → 阻断项 `MissingInterfaceDescription`；`RequestCallback` / `PublishSubscribe` 缺有效 `consumer_interface`（`name`/`description`/`operations` 非空）→ 告警 `MissingConsumerInterface`；参数 `min_occurs < 0` 或有界时 `max_occurs < min_occurs` → 阻断项 `InvalidMultiplicity`；参数级 `encoding` 非空时覆写接口级 `encoding`（`overridden = true`），否则回退接口级，若皆空则取技术栈默认（`Soap`→`XML`、`Rest`→`JSON`、`Corba`→`CDR`、`Custom`→`XML`）。
- **`SessionOriented` 最小管理操作（§14-9.1）**：`comm_mode == SessionOriented` 时，该服务接口集合必须暴露 `StartSession`、`EndSession`、`GetMetaData`、`KeepAlive` 全部 4 项，缺任一项记阻断项 `MissingSessionOperation`。

### 3.2 URN / X.667 UUID 与会话时间轴仿真（§14-9.1）
- `is_valid_urn(v)`：大小写无关以 `urn:` 开头，后接非空 NID（字母数字/连字符）+ `:` + 非空 NSS。
- `is_valid_x667_uuid(v)`：允许可选 `urn:uuid:` 前缀，主体严格匹配 `8-4-4-4-12` 十六进制字符。
- 事件按 `(timestamp_sec, original_index)` 稳定排序后逐条仿真：
  - `StartSession`：服务为 `Deleted` → `ServiceDeleted`；`!is_valid_urn(requester_urn)` → `InvalidRequesterUrn`；`session_id` 为空 → `LoginFailed`；`!is_valid_x667_uuid(session_id)` → `InvalidSessionUuid`；合法则创建 `Active` 会话，`expires_at_sec = timestamp_sec + session_timeout_sec`。
  - `KeepAlive`：校验 UUID/会话存在/未关闭/未超时（`timestamp_sec > expires_at_sec` 则会话转 `Expired` 并返 `SessionExpired`）；通过则刷新 `last_activity_sec = timestamp_sec`、`expires_at_sec = timestamp_sec + session_timeout_sec`、`keep_alive_count++`。
  - `GetMetaData`：同上校验活跃未超时；`exchange_set_ref` 为空返 `EmptyExchangeSetMetadata`；合法则刷新活跃时间与 `expires_at_sec` 并返 `Ok`。
  - `InvokeOperation`：校验操作名存在（否则 `UnknownOperation`）；`SessionOriented` 校验活跃未超时并刷新活跃时间，同时收集该操作各参数的 `effective_encodings`。
  - `EndSession`：校验 UUID/会话存在/未关闭/未超时；活动会话置 `Closed` 并返 `Ok`。

### 3.3 确定性 `OdxVerdict` 优先级
`ServiceInvalid`（`blocking_issue_count > 0`）> `SessionRejected`（`rejected_event_count > 0`）> `Degraded`（`warning_issue_count > 0`）> `Pass`。

### 3.4 轻量 UTF-8 INI 语法（零外部依赖）
- `[odx]`（可选）：`session_timeout_sec`（正整数，默认 `300`）；
- `[service.<id>]`（至少 1 节）：`name`、`version`、`description`、`keywords`、`feature_catalogue_url`、`status`、`comm_mode`、`service_type`、`service_type_version`、`service_standard`、`profile`、`operated_datasets`、`operates_on`；
- `[requirement.<id>]`、`[interface.<id>]`、`[operation.<id>]`、`[param.<id>]`、`[event.<id>]`；
- 缺失文件、非正 `session_timeout_sec`、非法枚举/整数、悬空引用或未知节名返回 `false` 并填充 `error`。

---

## 4. Qt6 Viewer 接线与跨平台 UI 约束（`src/viewer/main.cpp`）

### 4.1 Opt-in CLI（默认启动行为 100% 不变；扁平 `if (...) { ... continue; }` 防 MSVC `C1061`）
- `--odx-spec <file>`：加载并评估 Part 14 INI；缺失参数、文件不存在或格式非法时写错误至 `stderr` 并以退码 **`2`** 退出。
- `--dump-odx`：输出 `format_online_data_exchange_text(...)` 至 `stdout` 并以退码 **`0`** 退出（未提供有效 `--odx-spec` 时写 `stderr` 并以退码 **`2`** 退出）。

### 4.2 右侧默认折叠 `Online Data Exchange` 面板
- **默认折叠**（`setVisible(false)`），顶栏零增宽，严格 `1280×800`。
- **快捷键**：**`Ctrl+Shift+Y`**（已核实 `src/viewer/main.cpp` 空闲）。
- **面板宽度**：`<= 320 px`（固定/上限 `320 px`）。
- **内容两区**：
  1. **Service & Metadata Summary**：Service Name/Version、Status、Comm Mode、Technology/Exchange Pattern、Overall Verdict、Validation Issues & Warnings 计数；
  2. **Sessions & Operations Table**：精简列宽展示会话事件/操作时间轴、UUID 缩写、有效编码与判定结果，无滚动条、无裁切。

### 4.3 跨平台 Windows Night 布局硬约束
- `Online Data Exchange` 面板及其**全部子控件**显式使用 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与样式表；
- `setVisible(true)` 时**立即**及通过 `QTimer::singleShot(0, ...)` 调用 `split->setSizes(...)`；
- 亮度断言：`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。

---

## 5. 双 CTest 与 4 场景截图门禁（Ubuntu + Windows MUST NOT SKIP）

### 5.1 核心原生 CTest：`s100_online_data_exchange`
覆盖：服务元数据/唯一版本/需求完整性校验、`operatedDataset` vs `operatesOn` 互斥、状态（`Released`/`Deprecated`/`Provisional`/`Deleted`）、接口/回调告警/参数编码覆写与 multiplicity、`SessionOriented` 4 项最小管理操作、X.667 UUID 与 URN 校验、会话建连/保活续期/超时失效/取元数据/调用操作/关闭后拒调、INI 合法/非法路径与 `format_online_data_exchange_text` 断言。

### 5.2 离屏 Qt6 Viewer CTest：`viewer_online_data_exchange`
- Windows CI `.github/workflows/ci.yml` 窄口同步放开 `-R "^viewer_online_data_exchange$"`。
- CLI `--dump-odx` 退码 `0`，非法/缺失 `--odx-spec` 写 `stderr` 并退码 `2`。
- 截图导出环境变量：**`S100_VIEWER_ODX_OUT_DIR`**，导出 4 张严格 `1280×800` PNG：
  1. `odx_default_off.png`（默认折叠基线）；
  2. `odx_day_panel.png`（Day 调色板展开面板）；
  3. `odx_dusk_panel.png`（Dusk 调色板展开面板）；
  4. `odx_night_panel.png`（Night 调色板展开面板，贴紧右缘无白边）。
- 像素与亮度断言：`diff12 > 0`、`diff23 > 0`、`diff34 > 0`、`dusk_panel_luma < day_panel_luma - 20.0`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60.0`。
- Failure face = bare CHECK。
