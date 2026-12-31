# `IHO-S164-MANUAL-UPDATES` 架构合同（rev 1，Open）

- **Case-ID**：`IHO-S164-MANUAL-UPDATES`
- **规范依据**：**IHO S-164 Edition 1.0.0（March 2023）Section 2.4 – Manual Updates**（`ManualUpdates`，lines 1084–1246；援引 **IEC 61174 / 6.8.17** 与 **S-98**）
- **基线提交**：`origin/main` = `e47bf81a4b2f2b4a871cd92796f911e3702dbaff`（`IHO-S164-MULTI-PROVIDER-PERMITS` 正式 Closed，CI #255 `52944338748` 双绿：Ubuntu 209/209、Windows 204/204）
- **输入 BRIEF**：`/workspace/research/iho-s164-manual-updates/BRIEF.md`
- **状态**：Open（一刀一推本地冻结，直接交 SoftwareEngineer 合并代码 + 测试，经 SoftwareTester 审核与 4 场景截图门禁后一次推送 `main`）
- **再下一项**：**TBD**

---

## 1. 模块边界与不动红线

### 1.1 正交边界
- 本刀为纯 C++17 只读合规审计模块，与既有的 `manual_update_catalogue.*`、`update_review.*`、`date_dependent_display.*`、`multi_provider_permits.*` 及全部已闭环模块**完全正交**；
- **严禁修改**全局 `mm_to_px`、画布实际绘制、符号/线型/文字光栅化、`catalogues/`、`security/` 及任何已闭环模块；
- **零 Qt、零外部依赖、零网络 I/O**。

### 1.2 新增文件（仅限本刀白名单，7 个文件）
- 纯 C++17 核心模块：
  - `include/s100/manual_updates_audit.hpp`
  - `src/core/manual_updates_audit.cpp`
- Qt6 Viewer 接入（全 opt-in，零默认回归）：
  - `src/viewer/main.cpp`（**CLI 解析务必沿用扁平 `if (...) { ... continue; }` 写法，严禁加深 `else if` 嵌套以防 Windows MSVC `C1061`**）
- 双 CTest 与构建/CI 接线：
  - `tests/test_manual_updates_audit.cpp` → CTest **`s164_manual_updates_audit`**（**强制使用 Release 生效的 `check(bool cond, const char* msg)`，严禁 `<cassert>` / `assert(...)`；临时文件必须使用 `std::filesystem::temp_directory_path()`，严禁硬编码 `/tmp`**）
  - `tests/test_viewer_manual_updates_audit.cpp` → CTest **`viewer_manual_updates_audit`**（Qt6 离屏）
  - `CMakeLists.txt`
  - `.github/workflows/ci.yml`（Windows CI 窄口通过 `Invoke-CTest` 精确放开 `-R "^viewer_manual_updates_audit$"`）

### 1.3 硬红线（MUST NOT TOUCH）
- **严禁修改** `catalogues/`、`security/`、全局 `mm_to_px`、符号/线型/文字画布绘制逻辑、`manual_update_catalogue.*`、`update_review.*`、`date_dependent_display.*`、`multi_provider_permits.*`、`product.hpp` 及所有已闭环模块；
- **不得增宽** Viewer 顶栏或主窗口（严格 `1280×800`）；
- **既有 209 项 CTest 零回归**（Ubuntu 209 / Windows 204），双平台 MUST NOT SKIP。

---

## 2. 纯 C++17 核心数据结构与公开 API（`include/s100/manual_updates_audit.hpp`）

所有符号置于 `namespace s100` 下：

```cpp
enum class MuaIssueSeverity : std::uint8_t { Invalid = 1, Warning = 2 };
enum class MuaVerdict : std::uint8_t { Valid = 1, Warning = 2, Invalid = 3 };
enum class MuaOperation : std::uint8_t { Insert = 1, Modify = 2, Move = 3, Delete = 4 };

struct MuaEntryCheck {
  std::string check_id;
  std::string action_code;              // e.g. "a".."j"
  std::string feature_label;            // e.g. "Wreck", "CardinalBuoy", "RestrictedArea", "CautionArea", "Sounding15m", "FogSignal"
  MuaOperation operation{MuaOperation::Insert};
  bool distinguishable_from_official{true};
  bool reviewable_on_demand{true};
  std::string textual_description;      // Must be non-empty and searchable
  bool has_effective_window{false};
  std::string effective_start_iso;      // Optional YYYY-MM-DD (inclusive)
  std::string effective_end_iso;        // Optional YYYY-MM-DD (inclusive)
  std::string viewing_date_iso;         // YYYY-MM-DD when has_effective_window
  bool observed_visible{true};
};

struct MuaRetentionCheck {
  std::string check_id;
  std::string feature_label;
  bool removed_from_display{true};
  int days_since_removal{0};            // <= 90 days must stay retained_for_review && reviewable_on_demand
  bool retained_for_review{true};
  bool reviewable_on_demand{true};
};

struct MuaScenario {
  std::string scenario_name;
  std::vector<MuaEntryCheck> entry_checks;
  std::vector<MuaRetentionCheck> retention_checks;
};

struct MuaValidationIssue {
  MuaIssueSeverity severity{MuaIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct ManualUpdatesAuditReport {
  MuaVerdict verdict{MuaVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  std::string scenario_name;
  int entry_check_count{0};
  int retention_check_count{0};
  int date_gated_hidden_count{0};
  int retained_removed_count{0};
  int archived_post_retention_count{0};
  std::vector<MuaValidationIssue> issues;
};

const char* mua_verdict_name(MuaVerdict v);
const char* mua_operation_name(MuaOperation op);
MuaScenario builtin_s164_manual_updates_scenario();
ManualUpdatesAuditReport evaluate_manual_updates_audit(const MuaScenario& scenario);
bool parse_manual_updates_audit_ini(std::string_view text, MuaScenario& out, std::string& error);
bool load_manual_updates_audit_file(const std::string& path, MuaScenario& out, std::string& error);
std::string format_manual_updates_audit_summary(const ManualUpdatesAuditReport& report);
```

---

## 3. 审计与校验规则冻结

总判优先级：**`Invalid` > `Warning` > `Valid`**。

### 3.1 `Invalid` 硬性规则
1. **`InvalidScenarioConfig`**：2 类检查数组均为空；空/重复 `check_id`；空 `feature_label`；`days_since_removal < 0`；非法 ISO 日期格式（非 `YYYY-MM-DD`）或 `effective_start_iso > effective_end_iso`。
2. **`OfficialDistinguishabilityViolation`**（§2.4 Results 2–6）：`!distinguishable_from_official`。
3. **`TextDescriptionOrReviewViolation`**（§2.4 Results 7–8）：`textual_description` 去除空白后为空，或 `!reviewable_on_demand`。
4. **`EffectiveDateVisibilityViolation`**（§2.4 `2022-02-20` 切换）：
   - `has_effective_window == true` 时，`viewing_date_iso` 不能为空，且 `in_window = (effective_start_iso.empty() || viewing_date_iso >= effective_start_iso) && (effective_end_iso.empty() || viewing_date_iso <= effective_end_iso)`；
   - 非 `Delete` 操作的期望可见性 `expected_visible = in_window`（`Delete` 操作期望 `expected_visible = false`）；若 `observed_visible != expected_visible` 判 `Invalid`。
5. **`RetentionPolicyViolation`**（§2.4 Result 9）：
   - `removed_from_display && days_since_removal <= 90` 时，必须 `retained_for_review == true && reviewable_on_demand == true`；否则判 `Invalid`。

### 3.2 冻结的三类 `Warning` 规则
1. **`DateWindowManualUpdateHidden`（`Warning`）**：带有效起止日期的手工更新在当前查看日期下位于有效期外并合规隐藏（§2.4 `2022-02-20` 切换）。
2. **`RemovedUpdateRetainedWithin90Days`（`Warning`）**：已从显示移除的手工更新在 90 天（3 个月）保留期内合规保留在册且可按需复核（§2.4 Result 9）。
3. **`RemovedUpdateArchivedAfter90Days`（`Warning`）**：超过 90 天保留期的已移除手工更新已按策略归档清理（`days_since_removal > 90 && !retained_for_review`）。

### 3.3 内置参考套件
`builtin_s164_manual_updates_scenario()` 覆盖 §2.4 全部要点：
- `Insert`（危险沉船、方位浮标及顶标、禁航区 `2022-02-20` 起生效、警戒区至 `2022-02-20` 止、15 m 水深）、`Modify`（向西扩展禁航区）、`Move`（移动方位浮标）、`Delete`（删除雾号/警戒区）；
- `2022-02-19`（生效前隐藏）与 `2022-02-21`（生效后显示/过期后隐藏）日期切换；
- 移除后 45 天保留复核（`<= 90` 天）与移除后 120 天归档清理（`> 90` 天）；
- 内置场景无 `Invalid`，3 类冻结 `Warning` 均可见（全部 5 类 `Invalid` 负例在 `s164_manual_updates_audit` 单元测试中全覆盖）。

---

## 4. UTF-8 INI

- 纯 C++17 逐行解析，剥离 UTF-8 BOM，忽略空行与 `#` / `;` 注释；
- 支持 `[scenario]` 与可重复 `[entry]`、`[retention]`；
- 未知节名或非法枚举/布尔/整数返回 `false` 并写入可读 `error`。

---

## 5. Qt6 Viewer、快捷键与 4 场景截图门禁

- **CLI（扁平 `if (...) { ... continue; }`）**：
  - `--manual-updates-audit <path>`：非法或缺失文件退出码 **`2`**。
  - `--dump-manual-updates-audit`：输出摘要并退出 `0`；未传文件时评估内置套件；传入无效文件退出 `2`。
- **右侧默认折叠只读面板**：标题 `Manual Updates (S-164 §2.4)`；快捷键 **`Ctrl+Shift+Alt+E`**（已核查空闲）；宽 `<= 320 px`，默认隐藏，顶栏零增宽，主窗口 `1280×800`。
- 面板及子控件显式 `QStyleFactory::create("Fusion")` + Day/Dusk/Night `QPalette` 与 QSS；`setVisible(true)` 时立即并在 `QTimer::singleShot(0, ...)` 中调用 `split->setSizes(...)`。
- Windows CI 通过 **`Invoke-CTest`** 放开 `-R "^viewer_manual_updates_audit$"`，双平台 MUST NOT SKIP。
- 环境变量 **`S100_VIEWER_MANUAL_UPDATES_AUDIT_OUT_DIR`** 导出 4 张 `1280×800` PNG：`mua_default_off.png`、`mua_day_panel.png`、`mua_dusk_panel.png`、`mua_night_panel.png`。
- 断言：`diff12 > 5000`、`diff23 > 5000`、`diff34 > 5000`、`dusk_panel_luma < day_panel_luma - 20`、`night_panel_luma < dusk_panel_luma`、`night_panel_luma < 60`。

---

## 6. 验收门禁

1. `s164_manual_updates_audit` 覆盖 §2.4 全部正例与 5 类 `Invalid` 负例、3 类冻结 `Warning` 与 UTF-8 INI；**严禁 `<cassert>` / `assert(...)`**（全部使用 Release 生效的 `check(...)`），临时文件走 `std::filesystem::temp_directory_path()`；
2. `viewer_manual_updates_audit` 在 Ubuntu 与 Windows 均通过，4 张截图经 Tester 目检达标；
3. 全量 Release CTest **211/211 Passed**，既有 209 项零回归，红线零触碰；
4. Tester `APPROVE_PUSH`（同步唤醒 Eng）→ Eng 单次快进推送 → Tester 核验双平台 CI 后宣告 Closed。
