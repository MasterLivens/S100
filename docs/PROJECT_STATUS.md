# S100 项目现状（运作快照）

本文是**可变的运作记录**：写负责人、当前进度、安排、阻碍，以及移交 / 暂停 / 恢复日志。它与相对稳定的交接总览 [`PROJECT_HANDOFF.md`](PROJECT_HANDOFF.md)、计划 [`PROJECT_PLAN.md`](PROJECT_PLAN.md) 和工程接手 [`engineering-handoff.md`](engineering-handoff.md) **分开**。日常进度不要去改写那些稳定文档的历史基线段；快照过期时只更新本文。

项目所有者已决定**仍由原团队继续**（2026-12-04）。`IHO-S101-FONT-UNIT` 的 Eng tip-truth `629ed9d` 已在 `main`，Eng CI [48204264379](https://github.com/MasterLivens/S100/actions/runs/48204264379) 双绿。本快照随 Closed 文档 tip 写出；正式 Closed 要等该文档提交上 `main` 且 Close CI 双绿。当前无新的 Active。

## 1. 负责人与角色

| 项 | 当前记录 |
|----|----------|
| 项目所有者 | MIN YE |
| **负责继续的团队** | **原团队继续**：规划（Research&Planner）、架构（SoftwareArchitecture）、实现（SoftwareEngineer）、验收（SoftwareTester）。 |
| 当前 Active | **无新的 Active。** `IHO-S101-FONT-UNIT` 的 Closed 文档待审（Eng tip-truth `629ed9d` 已双绿）。合同 [`font-unit-contract.md`](font-unit-contract.md)。CTest **`s101_font_unit`**。 |
| 团队角色（流程说明，不是本软件的运行依赖） | 规划与架构负责范围、BRIEF 与合同；实现按冻结合同改代码，通常由其推送；验收**独占**推送批准，且须针对**具体提交**并附该范围的 CTest 证明。 |

## 2. 本快照元数据

| 项 | 值 |
|----|----|
| 记录人（写出方） | SoftwareArchitecture |
| 记录时间 | 2026-12-09 09:37（Asia/Shanghai） |
| 分支 | 本地 `arch-docs`（本 Closed 文档，待审后推送到 `main`） |
| 请求范围 | 写出 `IHO-S101-FONT-UNIT` 的 Closed 文档。不重开 `IHO-S101-FONT-SIZE`，不发明下一项。 |
| 快照性质 | 运作状态；下次移交、暂停或恢复前须先与远端对账并改写本节与第 8 节日志 |

## 3. 已核实的提交（先 fetch）

以下为 2026-12-09 09:37（Asia/Shanghai）对账：远端 `main` 已是 Eng tip-truth，本 Closed 文档尚未推送。

| 项 | 已核实结果 |
|----|------------|
| 远端 `origin/main`（Eng tip-truth） | `629ed9d2ad7a61ab98a7eece56c74d53f00944f3`。Eng CI [48204264379](https://github.com/MasterLivens/S100/actions/runs/48204264379) Ubuntu+Win 双绿（09:25:39 / 09:27:15 Asia/Shanghai）。Ubuntu 与 Windows 日志均见 `s101_font_unit` Passed。 |
| Open tip | `d29346d`。Open CI [48200001019](https://github.com/MasterLivens/S100/actions/runs/48200001019) 双绿。 |
| 本 Closed 文档 | 本地待审；推送前须 Tester 批准本提交，并由 Eng 对该 SHA 做提交范围 CTest。不得把 `629ed9d` 的 CI 说成是本 Closed 文档提交的测试。 |
| 前序 Closed | **`IHO-S101-FONT-SIZE`**（`b0bd695`）。不得重开。 |

## 4. 当前文档工作与实现进度

- **已完成（已推送 Eng tip-truth）：** 文字 FontSize 改为 points（`pt * dpi / 72`，≤0 用 10，下限 8）；`FontSize:10` @96 DPI 应用值 **13**；native CTest `s101_font_unit`。`mm_to_px` 与 Closed `s101_font_size`（应用值 38）未改。
- **进行中：** 本 Closed 文档待审与推送。无新的功能开发。
- **不在进行：** 重开 FONT-SIZE / FONT-UNIT 实现；发明下一项 case-id；改 LocalOffset/符号/线划 `mm_to_px`。

## 5. 安排与未指派项

| 项 | 状态 |
|----|------|
| Active | **无新的 Active**（FONT-UNIT 的 Closed 文档待门禁） |
| 登记的下一项 | **TBD**（须 MIN YE 点名后再 BRIEF / Open freeze） |
| 本 Closed 文档 | 交给 Tester 按该 SHA 做 CTest；通过才 APPROVE_PUSH |

## 6. 阻碍（已核实 vs 仅报告）

| 项 | 类别 | 说明 |
|----|------|------|
| 本 Closed 文档尚未进入远端 | **已核实（本快照）** | 本地提交待 Tester 审核与该 SHA 的 CTest，通过后再推。正式 Closed 在 Close CI 双绿之后。 |

## 7. 移交、暂停、回到本团队的规程

每一次**转出、暂停、恢复或回到本团队**，都必须先更新本文（至少第 1–3 节与第 8 节日志），然后才能继续实质性工作。不要依赖未入库的私有路径、聊天记忆或机器上未提交的构建树。禁止写入密钥、账号细节或用量数据。

恢复工作的 agent（无论是外部接手人还是原团队）必须**先**：

1. `git fetch`，核对远端 `main` 与本文记录的 SHA 是否仍一致（或已有更新）。
2. 对照第 8 节日志，把已完成项、进行中项与测试/CI 状态写进本快照；**不要重复已完成（含已 Closed）的工作**。
3. **不要假定**运行时状态、本机 `build*` 目录、工作区或测试进程仍然存在。
4. 在第 8 节追加一条日志后再动手。若只是文档对账，也先改记录再改其它文件。

每条日志应包含：

- **所有者**（MIN YE）与记录人；
- **日期与时间**（Asia/Shanghai）；
- **分支与提交**（远端 `main` 与本地工作提交，注明是否已推送）；
- **已完成 / 进行中**；
- **测试与 CI**（已核实的 URL 或明确“未跑 / 仅报告、未核实”）；
- **下一步**；
- **未决选择**；
- **转出方与接入手的所有权确认**（未指定则写“待 MIN YE 指定”，不得留空或编造姓名）。

回到本团队时：同样先对账再工作；原团队不得在未读本快照的情况下重做已交接内容，也不得把未推送的本地提交当成远端事实。

## 8. 移交日志

### 2026-11-24 19:21（Asia/Shanghai）— 建立运作快照并准备转出

- **所有者：** MIN YE
- **记录人 / 转出说明方：** SoftwareArchitecture
- **分支 / 提交：** 远端 `main` = `33509ef`（已推送，历史 Closed）。本地 `arch-project-handoff` 在 `28cf1e0` 之上新增本现状文档提交（写入时 SHA 见该次提交；**未推送**）。工程说明 `9669571` 同样未推送。
- **已完成：** `S102-GRID-SHIM-RETIRE` 已 Closed；本地已有工程接手、项目总览与计划文档。本条补齐可变现状与回归规程。
- **进行中：** 无功能开发、不定 Active。文档整理已完成本地编写；当前本地提交待测试和 Tester 审核，通过后按用户 Git 交付要求推送。
- **测试 / CI：** 基线历史 CI 见第 3 节。截至快照，未取得 `9669571` / `28cf1e0` / 现状文档提交可核实的最终 SHA 测试报告（不是证明不存在测试）。Eng 于约 18:33 对 `28cf1e0` 的测试仅有报告。本条不声称其后又跑了测试。
- **下一步：** 等待 MIN YE 指定接手人；在指定与确认之前不启动功能改动。若下一项为字号，先按计划做单位调查，不定 Active。
- **未决选择：** 接手人是谁；是否批准 `IHO-S101-FONT-SIZE` 立项；未推送文档栈何时、以何种提交组合送审与推送。
- **所有权确认：** 转出意图已按所有者要求写入仓库文档。接入手：**待 MIN YE 指定**（尚未确认）。日后若回到本团队，按第 7 节先对账再继续。

### 2026-11-24 19:23（Asia/Shanghai）— 现状文档措辞修订

- **所有者：** MIN YE
- **记录人：** SoftwareArchitecture
- **修订要点：** 用户要求的是把项目信息、计划与现状写入 Git，**并未**禁止推送。不推送只是当前本地提交尚待测试和 Tester 审核的流程状态；通过后按用户 Git 交付要求推送。运作快照已完成本地编写，等待最终提交测试审核/推送。截至快照未取得可核实的最终 SHA 测试报告，这不是证明不存在测试。不恢复功能开发、不定 Active。本条不声称又跑了测试。
- **所有权确认：** 接入手仍为**待 MIN YE 指定**。


### 2026-12-04 21:14（Asia/Shanghai）— 所有者决定由原团队继续

- **所有者：** MIN YE
- **记录人：** SoftwareArchitecture
- **依据：** S100 群指示「还是由你们继续」（约 2026-12-04 21:13 Asia/Shanghai）。
- **分支 / 提交：** 远端 `main` = `263eaf9`（已推送）。本条在该 tip 之上更新运作快照（写入时 SHA 见该次提交；**先本地提交，待 Tester 审核后再推**）。
- **已完成：** `S102-GRID-SHIM-RETIRE` 已 Closed；交接/计划/现状文档已在 `main` `263eaf9`；推送 CI `45385320240` Ubuntu+Win 双绿。
- **进行中：** 无功能开发、不定 Active。原团队恢复待命；本条更新所有权记录。
- **测试 / CI：** 已核实的推送 CI 与实现基线 CI 见第 3 节。本条更新提交本身尚未测试。
- **下一步：** 等 MIN YE 点名下一项，或确认是否启动候选 `IHO-S101-FONT-SIZE`（先做单位调查，不定 Active，除非另有 freeze）。
- **未决选择：** 是否批准 `IHO-S101-FONT-SIZE` 立项；下一项具体是什么。
- **所有权确认：** 转出给外部新 agent **取消**。接入手：**原团队（Planner / Arch / Eng / Tester）继续**。


### 2026-12-05 13:40（Asia/Shanghai）— 点名并 Open `IHO-S101-FONT-SIZE`

- **所有者：** MIN YE（13:30 点名下一项为字号）
- **记录人：** SoftwareArchitecture
- **依据：** 规划 Open freeze（基线 `3d2a569`）；口头「字体修改」按调查范围理解，不是立刻改绘制。
- **分支 / 提交：** 远端 `main` 仍为 `3d2a569`。本条随 Open tip 本地提交（写入时 SHA 见该次提交；**先本地提交，待 Tester 审核后再推**）。
- **已完成：** 交接文档已在 `main` `3d2a569`，CI `47350961810` 双绿；`S102-GRID-SHIM-RETIRE` 仍为最近实现 Closed。
- **进行中：** `IHO-S101-FONT-SIZE` Active / Open。调查 + 单位合同草案 + `s101_font_size` 现状记录。
- **测试 / CI：** 基线 CI 见第 3 节。本 Open 提交本身待该 SHA 的测试与放行。
- **下一步：** Eng 按合同调查并落地 CTest；不得改 `mm_to_px` 或绘制。Closed 之后下一项 **TBD**。
- **未决选择：** 规范单位（待草案引用条款后才能裁定）；单位纠正的实现 tip id（不得现编）。
- **所有权确认：** 仍由原团队继续。


### 2026-12-05 15:06（Asia/Shanghai）— Closed `IHO-S101-FONT-SIZE`

- **所有者：** MIN YE
- **记录人：** SoftwareArchitecture
- **依据：** Eng tip-truth `a2fc864` 已在 `main`；Eng CI `47491695585` 双绿。Tester 通知可写 Closed。
- **分支 / 提交：** 远端 `main` = `a2fc864`。本条随 Closed tip 本地提交（写入时 SHA 见该次提交；**先本地提交，待 Tester 审核后再推**）。
- **已完成：** 单位调查与现状记录；CTest `s101_font_size`；未改绘制。Open `f93b7b2` / Open CI `47486362056` 双绿。
- **进行中：** 无功能开发、无 Active。本 Closed 文档待审推送。
- **测试 / CI：** Eng CI 见第 3 节。本 Closed 提交本身待该 SHA 的测试与放行。
- **下一步：** 等 MIN YE 点名下一项。单位纠正 id TBD，不得现编。
- **未决选择：** 下一项是什么；是否以及何时立项单位纠正。
- **所有权确认：** 仍由原团队继续。


### 2026-12-08 23:10（Asia/Shanghai）— Open `IHO-S101-FONT-UNIT`

- **所有者：** MIN YE（「继续」；继续字体）
- **记录人：** SoftwareArchitecture
- **依据：** Planner BRIEF + Open freeze；Arch 点名 case-id `IHO-S101-FONT-UNIT`。
- **分支 / 提交：** 远端 `main` = `b0bd695`。本条随 Open tip 本地提交（**先本地提交，待 Tester 审核后再推**）。
- **已完成：** 单位决定 A 写入合同；登记 Active；CTest 名钉为 `s101_font_unit`。
- **进行中：** Open 文档待审推送；其后 Eng tip-truth。
- **测试 / CI：** 本 Open 提交本身待该 SHA 的测试与放行。
- **下一步：** Tester 审 Open SHA → Eng 对该 SHA CTest → APPROVE 后推送 → Open CI；再 Eng tip-truth（截图门禁）。
- **未决选择：** 无（单位决定已在 Open 冻结）。
- **所有权确认：** 仍由原团队继续。


### 2026-12-09 09:37（Asia/Shanghai）— Closed 文档 `IHO-S101-FONT-UNIT`

- **所有者：** MIN YE（经 SoftwareTester 转达：写 Closed 文档 tip）
- **记录人：** SoftwareArchitecture
- **依据：** Eng tip-truth `629ed9d` 已在 `main`；Eng CI `48204264379` 双绿。
- **分支 / 提交：** 远端 `main` = `629ed9d`。本条随 Closed 文档本地提交（**先本地提交，待 Tester 审核后再推**）。
- **已完成：** 单位决定 A 已落到文字路径；CTest `s101_font_unit`。Open `d29346d` / Open CI `48200001019` 双绿。
- **进行中：** 本 Closed 文档待审推送。无新 Active。
- **测试 / CI：** Eng CI 见第 3 节。本 Closed 提交本身待该 SHA 的测试与放行。
- **下一步：** Tester 审本 Closed SHA → 通过后推送 → Close CI 双绿后正式 Closed。下一项 TBD，不得现编。
- **未决选择：** 下一项是什么。
- **所有权确认：** 仍由原团队继续。
