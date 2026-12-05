# S100 项目计划

更新日期：2026-12-05（Asia/Shanghai）。本文区分**已批准 / 已完成**、**当前 Active**与**仅提议**的工作。`IHO-S101-FONT-SIZE` 已 Closed（调查与现状记录，未改绘制）。当前无 Active。

项目总览与基线证据见 [`PROJECT_HANDOFF.md`](PROJECT_HANDOFF.md)。构建与代码入口见 [`engineering-handoff.md`](engineering-handoff.md)。当前负责人、进度与移交日志见可变快照 [`PROJECT_STATUS.md`](PROJECT_STATUS.md)。

## 1. 当前状态（已核对）

| 项 | 状态 |
|----|------|
| 已核对远端 `main`（Eng tip-truth，Closed 基线） | `a2fc864d2f2675b69090ba0aa3fe46fec5ac040f`。Eng CI [47491695585](https://github.com/MasterLivens/S100/actions/runs/47491695585) Ubuntu+Win 双绿（15:02 / 15:02 Asia/Shanghai）。本 Closed 文档在其后另提交。 |
| 最近 Closed | **`IHO-S101-FONT-SIZE`**（2026-12-05，调查与现状记录；Eng `a2fc864`）。此前实现 Closed 仍为 **`S102-GRID-SHIM-RETIRE`**（`33509ef`）。均不得重开。 |
| 登记队列 | **空**。`testing/iho-ctest-case-ids.md` Backlog 中仅余已转向 Closed 的 `IHO-S101-SCAMIN` → `IHO-SCAMIN-FILTER`、`IHO-S101-DRAW-PRIORITY` → `IHO-DISPLAY-PRIORITY`，**不要重开**。 |
| 下一项 | **TBD**。须由项目所有者点名，再由规划 / 架构 BRIEF 并 Open freeze。单位纠正不得自行立项。 |
| Active | **无**。 |

## 2. 已批准且已完成的轨道（摘要）

以下为仓库合同已标 Closed / Done 的研发切片，属于 Track A（产品研发）。它们批准的是当时那一刀的 MUST，而不是“该国际标准已全部实现”或 Track B 认证。

大致时间线（均为已关闭，细节以各合同为准）：

- S-101 加载、图层、拾取、描绘与视觉回归（含文字/点标注碰撞、显示对照）。
- S-101 `FontSize` / TextScale 单位调查与现状记录（`IHO-S101-FONT-SIZE`；未改绘制，规范单位仍 unresolved）。
- S-102 覆盖、多格网、不确定度、QoBC，以及 `grid()` 兼容层退役。
- S-104 / S-111 多帧打开与采样，S-124 航警列表，111/124 PC 接线，时间轴 UI。
- 交换集更新链、cancel/reissue、edition harden。
- Part 15 **签名验证**相关切片（不是加密/许可全链路）。
- 目录完整性、会话拾取、SCAMIN、显示优先级、开机自检与安装前缀。

完整登记见 [`testing/iho-ctest-case-ids.md`](testing/iho-ctest-case-ids.md)。不要把“已 Closed”理解成可以顺手改其 tip-truth 预言。

## 3. 已 Closed：`IHO-S101-FONT-SIZE`

**状态：Closed / Done（2026-12-05）。** 合同 [`font-size-contract.md`](font-size-contract.md)。CTest **`s101_font_size`** 已落地（`FontSize:10` @96 DPI 应用值为 38）。

本 tip 完成了仓库内条款核对与现状记录，**没有**改 `mm_to_px` 或文字/符号/线划绘制。从仓库内来源，`FontSize` / `LocalOffset` 规范单位仍为 unresolved。第三方对照不能替代标准条款。单位纠正属后续、未立项。

### 3.1 已报告现象 ≠ 已确认的规范语义

已记录的视觉线索（见 `architecture.md` 软 Backlog 与 `src/viewer/main.cpp` 中 `mm_to_px`）：本 viewer 把 PC `FontSize:10` 当作毫米，按设备 `logicalDpiX`（缺省 96）换算为约 38 px；历史对照称 EncDotNet 对同类值的观感约为 10 px，大约差 3–4 倍。`docs/portrayal-engine.md` 亦写“font size from mm”，这只说明**当前实现假设**，不能单独当作标准已裁定的证据。

上述笔记**不能证明**标准单位写错，也不能证明应把毫米全局改成像素。必须区分：

- 报告的视觉差异（本实现 vs 某一软对照）；
- 现行 S-100 / S-101 描绘目录与相关标准中，`FontSize`、偏移（同样走 `mm_to_px`）、符号缩放与 TextScale 的规范语义。

### 3.2 已完成的调查顺序（历史；不要重做本 tip）

不要一上来把毫米替换为像素，或用 3.8 这类经验系数做全局缩放。本 tip 的顺序：

1. **先查标准与源数据单位**：针对仓库实际使用的 PC 版本（S-101 PC 2.0.0 等）核对 `FontSize` / TextScale / 局部偏移的单位与适用范围；对照 `src/core/drawing_instructions.cpp` 的解析与 viewer 的 DPI 换算、像素下限，写出明确的单位合同草案。第三方 viewer（EncDotNet、NIWC 等）只作辅助对照，**不能替代**标准条款。
2. **在固定条件下复现现状**：同一单元格、比例尺、DPI、字体、调色板与截图尺寸，记录本 viewer 与对照的像素结果；标明哪些是实现差异、哪些仍未在标准中确认。
3. **再选择修复策略**（须写进获批合同）：单位纠正、显式 TextScale、或其它经合同允许的缩放；限定在文字绘制与合同写明的范围，不顺手改符号、碰撞、栅格采样或已 Closed 的 tip-truth。
4. **本 tip 验收**：完成单位合同草案与 `s101_font_size` 现状记录，经 Tester 审核，并在 Linux + Windows CI 上按合同执行。不要发明与现有流程冲突的失败前缀或第二个 CTest 名称。任何单位纠正的实现属于**后续 tip**（id TBD，不得现编），不在本刀。

未完成第 1–2 步就改绘制，视为偏离本计划。本 tip 已 Closed 后，仍不得在未另经批准的情况下改绘制。

## 4. 分阶段路线图（请看清“提议”与“已批准”）

| 阶段 | 性质 | 内容 |
|------|------|------|
| Track A 已落地切片 | **已批准且已 Closed** | 第 2 节所述 S-101/102/104/111/124、更新链、签名验证、描绘与安装等研发刀次。 |
| `IHO-S101-FONT-SIZE` | **已批准且已 Closed** | 调查与现状记录，未改绘制。 |
| 单位纠正的实现 | **未批准（后续 TBD）** | 须另经点名与 freeze 后才能改 `mm_to_px` / 文字绘制；id 不得现编。 |
| 下一项 tip | **未批准（TBD）** | 须所有者点名。 |
| 描绘与产品补全（S-98 互操作、更完整的官方描绘、更多产品深度等） | **长期提议，未排期** | 可见于架构“未来模块”与认证差距，**不是**登记中的 Active。接手者不得自行挑选开工。 |
| Track B 认证计划 | **未启动** | MSC.530 + IEC 61174 等路径见 `docs/certification/`。无所有者明确立项前，不宣称认证工作已经开始。 |
| S-57 双燃料 / 传感器 / 航线 / BAM | **已决定暂缓** | 不是当前计划项，除非所有者撤销该决策。 |

README 中仍保留早期 P0/P1/P2 范围表述，部分能力已超出当初 MVP 措辞；规划以合同与本文件为准，不要只按 README 的旧阶段表推断“下一步必须是 P2”。

## 5. 立即下一步

1. 等待项目所有者点名下一项；不要发明单位纠正的 case-id，也不要改 `mm_to_px` 或文字绘制。
2. 任何推送仍须针对该次提交的验收批准与 CTest 证明。
