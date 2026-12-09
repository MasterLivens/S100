# S100 项目计划

更新日期：2026-12-09（Asia/Shanghai）。本文区分**已批准 / 已完成**、**当前 Active**与**仅提议**的工作。`IHO-S101-FONT-UNIT` 已 Closed（单位决定 points + 文字绘制纠正已落地）。`IHO-S101-FONT-SIZE` 已 Closed，不得重开。当前无 Active。

项目总览与基线证据见 [`PROJECT_HANDOFF.md`](PROJECT_HANDOFF.md)。构建与代码入口见 [`engineering-handoff.md`](engineering-handoff.md)。当前负责人、进度与移交日志见可变快照 [`PROJECT_STATUS.md`](PROJECT_STATUS.md)。

## 1. 当前状态（已核对）

| 项 | 状态 |
|----|------|
| 已核对远端 `main`（Eng tip-truth，Closed 基线） | `629ed9d2ad7a61ab98a7eece56c74d53f00944f3`。Eng CI [48204264379](https://github.com/MasterLivens/S100/actions/runs/48204264379) Ubuntu+Win 双绿（09:25:39 / 09:27:15 Asia/Shanghai）。本 Closed 文档在其后另提交。 |
| 最近 Closed | **`IHO-S101-FONT-UNIT`**（2026-12-09，points 文字字号；Eng `629ed9d`）。前序 **`IHO-S101-FONT-SIZE`**（2026-12-05）与 **`S102-GRID-SHIM-RETIRE`**（`33509ef`）均不得重开。 |
| 登记队列 | **空**。Backlog 中仅余已转向 Closed 的 `IHO-S101-SCAMIN` → `IHO-SCAMIN-FILTER`、`IHO-S101-DRAW-PRIORITY` → `IHO-DISPLAY-PRIORITY`，**不要重开**。 |
| 下一项 | **TBD**。须由项目所有者点名，再由规划 / 架构 BRIEF 并 Open freeze。不得自行指定。 |
| Active | **无**。 |

## 2. 已批准且已完成的轨道（摘要）

以下为仓库合同已标 Closed / Done 的研发切片，属于 Track A（产品研发）。它们批准的是当时那一刀的 MUST，而不是“该国际标准已全部实现”或 Track B 认证。

大致时间线（均为已关闭，细节以各合同为准）：

- S-101 加载、图层、拾取、描绘与视觉回归（含文字/点标注碰撞、显示对照）。
- S-101 `FontSize` / TextScale 单位调查与现状记录（`IHO-S101-FONT-SIZE`；未改绘制，规范单位仍 unresolved）。
- S-101 `FontSize` 单位决定与文字绘制（`IHO-S101-FONT-UNIT`；points，工作绑定 1 pt = 1/72 in；`FontSize:10` @96 DPI 应用值 13）。
- S-102 覆盖、多格网、不确定度、QoBC，以及 `grid()` 兼容层退役。
- S-104 / S-111 多帧打开与采样，S-124 航警列表，111/124 PC 接线，时间轴 UI。
- 交换集更新链、cancel/reissue、edition harden。
- Part 15 **签名验证**相关切片（不是加密/许可全链路）。
- 目录完整性、会话拾取、SCAMIN、显示优先级、开机自检与安装前缀。

完整登记见 [`testing/iho-ctest-case-ids.md`](testing/iho-ctest-case-ids.md)。不要把“已 Closed”理解成可以顺手改其 tip-truth 预言。

## 3. 已 Closed：`IHO-S101-FONT-UNIT`

**状态：Closed / Done（2026-12-09）。** 合同 [`font-unit-contract.md`](font-unit-contract.md)。CTest 已钉为 **`s101_font_unit`**，他人不得另造名称。

前序 **`IHO-S101-FONT-SIZE`** 已 Closed（合同 [`font-size-contract.md`](font-size-contract.md)；CTest `s101_font_size` 现状应用值 38），**不得重开**，也不得改写该预言。

### 3.1 单位决定（本 tip 冻结）

- **A（采用）：** FontSize 为 **points**（S-100 Part 9a）。实现换算采用工作绑定 **1 pt = 1/72 in**（CSS 2.1；邻近参考，不宣称 S-100 明文写死该长度）。
- 不采用 B（继续把 FontSize 当毫米）作为本 tip 合同。
- `LocalOffset` 仍为 mm，继续走 `mm_to_px`。

### 3.2 Eng tip-truth（已落地）

1. 只改文字 FontSize→像素路径：`pt * dpi / 72`；`font_size <= 0` 用 10；`max(8, lround(...))`；`FontSize:10` @96 DPI 应用值 **13**。
2. 不要改 LocalOffset / 符号 / 线划的 `mm_to_px`。
3. 新增 native CTest **`s101_font_unit`**；保留 `s101_font_size`。
4. 推送前由 Tester 出修正前后截图。

## 4. 分阶段路线图（请看清“提议”与“已批准”）

| 阶段 | 性质 | 内容 |
|------|------|------|
| Track A 已落地切片 | **已批准且已 Closed** | 第 2 节所述 S-101/102/104/111/124、更新链、签名验证、描绘与安装等研发刀次。 |
| `IHO-S101-FONT-SIZE` | **已批准且已 Closed** | 调查与现状记录，未改绘制；不得重开。 |
| `IHO-S101-FONT-UNIT` | **已批准且已 Closed** | 单位决定 A + 文字绘制纠正已落地。 |
| 符号 / 线划 mm 换算 | **不在本 tip** | 保持 `mm_to_px`。 |
| 描绘与产品补全（S-98 互操作、更完整的官方描绘、更多产品深度等） | **长期提议，未排期** | 可见于架构“未来模块”与认证差距，**不是**登记中的 Active。接手者不得自行挑选开工。 |
| Track B 认证计划 | **未启动** | MSC.530 + IEC 61174 等路径见 `docs/certification/`。无所有者明确立项前，不宣称认证工作已经开始。 |
| S-57 双燃料 / 传感器 / 航线 / BAM | **已决定暂缓** | 不是当前计划项，除非所有者撤销该决策。 |

README 中仍保留早期 P0/P1/P2 范围表述，部分能力已超出当初 MVP 措辞；规划以合同与本文件为准，不要只按 README 的旧阶段表推断“下一步必须是 P2”。

## 5. 立即下一步

1. 等待项目所有者点名下一项；不要发明下一项 case-id。
2. 不要重开已 Closed 的 `IHO-S101-FONT-UNIT` / `IHO-S101-FONT-SIZE`，也不要改 LocalOffset / 符号 / 线划的 `mm_to_px`。
3. 本 Closed 文档推送仍须针对该次提交的验收批准与 CTest 证明。不得把 Eng CI `48204264379` 说成是本 Closed 文档提交的测试。
