# S100 项目现状（运作快照）

本文是**可变的运作记录**：写负责人、当前进度、安排、阻碍，以及移交 / 暂停 / 恢复日志。它与相对稳定的交接总览 [`PROJECT_HANDOFF.md`](PROJECT_HANDOFF.md)、计划 [`PROJECT_PLAN.md`](PROJECT_PLAN.md) 和工程接手 [`engineering-handoff.md`](engineering-handoff.md) **分开**。日常进度不要去改写那些稳定文档的历史基线段；快照过期时只更新本文。

项目所有者已决定**仍由原团队继续**（2026-12-04）。`IHO-S102-TILING-GOVERNANCE` 已正式 Closed（`8b6db6b` + CI [53097578241](https://github.com/MasterLivens/S100/actions/runs/53097578241) 双绿，路线 1 第 4 刀闭环）。按 MIN YE 2027-01-01 拍板的**路线 1**推进第 5 刀（S-104 ✓ → S-111 ✓ → S-124 ✓ → S-102 ✓ → S-101），沿用**一刀一推精简流程**。当前 Active 为 **`IHO-S101-PS-GOVERNANCE`**（S-101 Ed. 2.0.0 数据集体积/`S100_Purpose`/`S100_TemporalExtent`、多 `DataCoverage` 与显示比例尺区间/MSVS 超比例尺、Level 3a 几何与 Skin of the Earth 拼铺只读审计核心与按需检查面板，含 4 场景截图门禁）。

## 1. 负责人与角色

| 项 | 当前记录 |
|----|----------|
| 项目所有者 | MIN YE |
| **负责继续的团队** | **原团队继续**：规划（Research&Planner）、架构（SoftwareArchitecture）、实现（SoftwareEngineer）、验收（SoftwareTester）。 |
| 当前 Active | **`IHO-S101-PS-GOVERNANCE`**（合同已冻结，待 Eng 基于本地 `arch-docs` SHA 合并实现代码+测试一次交付；含 Tester 对比截图门禁）。合同 [`s101-ps-governance-contract.md`](s101-ps-governance-contract.md)。CTest **`s101_ps_governance`** + **`viewer_s101_ps_governance`**。 |
| 团队角色（流程说明，不是本软件的运行依赖） | 规划与架构负责范围、BRIEF 与合同；实现按冻结合同改代码，通常由其推送；验收**独占**推送批准，且须针对**具体提交**并附该范围的 CTest 证明。 |

## 2. 本快照元数据

| 项 | 值 |
|----|----|
| 记录人（写出方） | SoftwareArchitecture |
| 记录时间 | 2027-01-01 14:19（Asia/Shanghai） |
| 分支 | 本地 `arch-docs`（`IHO-S101-PS-GOVERNANCE` Open 合同，按一刀一推流程直接交 Eng 合并实现） |
| 请求范围 | 依据 Planner BRIEF `/workspace/research/iho-s101-ed2-ps-governance/BRIEF.md` 冻结 `IHO-S101-PS-GOVERNANCE` 合同并同步 3 份核心文档（同时补录 `IHO-S102-TILING-GOVERNANCE` 正式 Closed）。不重开已 Closed 项，不提前起再下一项 case-id。 |
| 快照性质 | 运作状态；下次移交、暂停或恢复前须先与远端对账并改写本节与第 8 节日志 |

## 3. 已核实的提交（先 fetch）

以下为 2027-01-01 14:19（Asia/Shanghai）对账：远端 `main` 现为 `8b6db6b`（`IHO-S102-TILING-GOVERNANCE` 正式 Closed，CI `53097578241` 双绿）。本 Open 合同基于 `8b6db6b` 本地提交，按一刀一推流程直接交 Eng 合并代码+测试，不单独推送。

| 项 | 已核实结果 |
|----|------------|
| 远端 `origin/main` | `8b6db6b7a286bd1ce854a2635272790cd255158f`（`IHO-S102-TILING-GOVERNANCE` 合同+代码+测试+CI 合并交付）。CI [53097578241](https://github.com/MasterLivens/S100/actions/runs/53097578241) Ubuntu+Win 双绿（2027-01-01 14:16:41 / 14:16:24 Asia/Shanghai；Ubuntu 225/225，Windows 220/220，均含 `s102_tiling_governance` 与 `viewer_s102_tiling_governance` Passed）。 |
| FONT-UNIT Open tip（历史） | `d29346d`。Open CI [48200001019](https://github.com/MasterLivens/S100/actions/runs/48200001019) 双绿。 |
| 本 Open 合同 | 本地 `arch-docs` 提交（基于 `bc000f5`，未推送），直接交 Eng 基于该 SHA 实现代码+测试后一并交 Tester 审核、CTest 与对比截图。 |
| 前序 Closed | **`IHO-S124-GML-GOVERNANCE`**（`bc000f5`）。**`IHO-S111-DCF-VALIDATION`**（`fd81dc7`）。**`IHO-S104-DCF-VALIDATION`**（`1cb41ba`）。**`IHO-S164-UNENCRYPTED-DATASET-UPDATES`**（`4a93b29`）。**`IHO-S164-CATALOGUE-LOADING`**（`c4cb590`）。**`IHO-S164-SENC-PERMIT-LIFECYCLE`**（`3b502c4`）。**`IHO-S164-MANUAL-UPDATES`**（`4177d3b`）。**`IHO-S164-MULTI-PROVIDER-PERMITS`**（`e47bf81`）。**`IHO-S164-DATA-SERVICES-STATUS`**（`51576eb`）。**`IHO-S164-ENC-VIEWING-GROUPS`**（`1d44898`）。**`IHO-S164-DISPLAY-SETTINGS-EXTRAS`**（`3cb51e9`）。**`IHO-S164-DATE-DEPENDENT-DISPLAY`**（`bdd0354`）。**`IHO-S164-DISPLAY-PRIORITIES`**（`a33dbdc`）。**`IHO-S164-DUAL-FUEL-DISPLAY-PICK`**（`1cab8e5`）。**`IHO-S164-INTEROP-PORTRAYAL`**（`d96705a`）。**`IHO-S164-NAV-HAZARDS-BASIC`**（`bb33bb4`）。**`IHO-S164-RADAR-OVERLAY-CHART1`**（`9dd0416`）。**`IHO-S164-FEATURE-INFO-PICK`**（`0453964`）。**`IHO-S164-SYMBOLS-REDRAW-LEGEND`**（`82d685c`）。**`IHO-S164-MODE-ORIENTATION-BARS`**（`49c0a34`）。**`IHO-S164-WLA-DISPLAY-OPERATION`**（`86e8df5`）。**`IHO-S164-SCALE-NAV-PURPOSE`**（`0f5fa04`）。**`IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS`**（`685e7d8`）。**`IHO-S164-SAFETY-CONTOUR-DISPLAY`**（`65f8bd2`）。**`IHO-S164-MARINER-SELECTIONS`**（`98904fa`）。**`IHO-S164-SAFETY-CONTOUR-WLA`**（`e0fb93e`）。**`IHO-S164-DUAL-FUEL-TESTING`**（`00541aa`）。**`IHO-S164-SAFETY-CONTOUR-DETECTION`**（`c1bc87a`）。**`IHO-S164-SPECIAL-CONDITIONS`**（`1e92322`）。**`IHO-S164-POLAR-REGIONS`**（`3ee618a`）。**`IHO-S164-LARGEST-SCALE-HAZARDS`**（`bb69edd`）。**`IHO-S164-INVALID-FEATURES`**（`c685f1a`）。**`IHO-S164-GEODETIC-ACCURACY`**（`484715a`）。**`IHO-S100-HARMONISED-PORTRAYAL`**（`f474d73`）。**`IHO-S100-MAINTENANCE-PROCEDURES`**（`f74804c`）。**`IHO-S100-PORTRAYAL-REGISTER`**（`1e9de50`）。**`IHO-S100-CONCEPT-DATA-DICTIONARY`**（`3319711`）。**`IHO-S100-REGISTER-MANAGEMENT`**（`37c8bc5`）。**`IHO-S100-PRODUCT-SPECIFICATIONS`**（`82d994e`）。**`IHO-S100-CONCEPTUAL-SCHEMA`**（`16829a6`）。**`IHO-S100-IMAGERY-GRIDDED-DATA`**（`3011078`）。**`IHO-S100-GFM`**（`e7daeb5`）。**`IHO-S100-SPATIAL-SCHEMA`**（`7bddf7b`）。**`IHO-S100-CORE-METADATA`**（`9c95677`）。**`IHO-S100-IMAGERY-GRIDDED-METADATA`**（`d527be5`）。**`IHO-S100-GML-DATA-FORMAT`**（`a4acf88`）。**`IHO-S100-DATA-PROTECTION-PERMITS`**（`fe6be7f`）。**`IHO-S100-CRS`**（`f6a3fa8`）。**`IHO-S100-DATA-QUALITY`**（`96fa7fc`）。**`IHO-S100-ONLINE-EXCHANGE`**（`862fe95`）。**`IHO-S100-LANGUAGE-PACKS`**（`677e209`）。**`IHO-S100-INTEROP-CATALOGUE`**（`5a75ceb`）。**`IHO-S100-DATASET-UPDATING`**（`da0a899`）。**`IHO-S100-DISPLAY-CONTROLS`**（`c26a015`）。**`IHO-S100-MANUAL-UPDATES`**（`d989716`）。**`IHO-S100-PHYSICAL-DISPLAY`**（`fb621d5`）。**`IHO-S100-COLOUR-TOLERANCE`**（`23a5234`）。**`IHO-S100-IMPORT-SSE`**（`3ed50ae`）。**`IHO-S100-CHECK-AREA-EXT`**（`1cfd523`）。**`IHO-S100-WLA-ROUTE`**（`a3e7fa7`）。**`IHO-S100-PICK-GOVERNANCE`**（`c28243e`）。**`IHO-S100-DATA-LIMITS`**（`21428a1`）。**`IHO-S100-OFFICIAL-PRIORITY`**（`87d73f9`）。**`IHO-S100-LANGUAGE-SELECTION`**（`3803ddb`）。**`IHO-S100-DUAL-FUEL`**（`0e0f6ae`）。**`IHO-S100-PROJECTED-DATA`**（`1ec8048`）。**`IHO-S100-DATASET-OVERLAPS`**（`ad5b844`）。**`IHO-S100-CONTEXT-PARAMETERS`**（`8308478`）。**`IHO-S100-CATALOGUE-REGISTRY`**（`e23f742`）。**`IHO-S100-TIDAL-STREAM-PANEL`**（`7270fc4`）。**`IHO-S100-SUPPORT-FILES`**（`f1626a5`）。**`IHO-S100-DISPLAY-CALIBRATION`**（`09b91e7`）。**`IHO-S100-ALERTS-ROUTE-CHECK`**（`2d2a6b2`）。**`IHO-S100-GRAPHICAL-INDEX`**（`24dcc5f`）。**`IHO-S100-UPDATE-REVIEW`**（`aa0f756`）。**`IHO-S100-UPDATE-STATUS-REPORT`**（`9ef8aba`）。**`IHO-S100-IMO-LEGEND`**（`e79375d`）。**`IHO-S100-NAVWARN-MGMT`**（`3024624`）。**`IHO-S100-GRIDDED-TEMPORAL-THINNING`**（`df5f8aa`）。**`IHO-S100-DATE-DEPENDENT`**（`26e1931`）。**`IHO-S100-PICK-REPORT`**（`cb9481d`）。**`IHO-S100-WATER-LEVEL-ADJUSTMENT`**（`1f348b2`）。**`IHO-S100-ENHANCED-SAFETY-CONTOUR`**（`4692d83`）。**`IHO-S100-SYSDB-OVERLAYS`**（`5900103`）。**`IHO-S100-OVERSCALE-NODATA`**（`088f090`）。**`IHO-S100-VIEWER-ANNEX-E`**（`9f8e066`）。**`IHO-S100-ANNEX-E-RENDER`**（`a314729`）。**`IHO-S100-ANNEX-E-MASKS`**（`1353194`）。**`IHO-S100-ANNEX-E-SELECT`**（`93a261f`）。**`IHO-S100-COVERAGE-SCALE`**（`6d1764d`）。**`IHO-S100-SYSDB-IMPORT`**（`d054426`）。**`IHO-S101-FONT-UNIT`**（`180d6f2`）。**`IHO-S101-FONT-SIZE`**（`b0bd695`）。均不得重开。 |

## 4. 当前文档工作与实现进度

- **已完成（已推送 Eng tip-truth）：** 文字 FontSize 改为 points（`pt * dpi / 72`，≤0 用 10，下限 8）；`FontSize:10` @96 DPI 应用值 **13**；native CTest `s101_font_unit`。`mm_to_px` 与 Closed `s101_font_size`（应用值 38）未改。
- **已完成（流程）：** `IHO-S101-FONT-UNIT` 正式 Closed（`180d6f2` + Close CI 48207319148 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-SYSDB-IMPORT`（Eng `eb4e137` + Closed 文档 `d054426` + Close CI 50606132663 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-COVERAGE-SCALE`（Eng `1769996` + Closed 文档 `6d1764d` + Close CI 50616638135 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-ANNEX-E-SELECT`（Eng `18dd3f9` + Closed 文档 `93a261f` + Close CI 50627898000 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-ANNEX-E-MASKS`（Eng `83ac90e` + Closed 文档 `1353194` + Close CI 50640732822 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-ENHANCED-SAFETY-CONTOUR`（合并交付 `4692d83` + CI 50736774128 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-WATER-LEVEL-ADJUSTMENT`（合并交付 `1f348b2` + CI 50746904764 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-PICK-REPORT`（合并交付 `cb9481d` + CI 50806748612 双绿）、`IHO-S100-DATE-DEPENDENT`（合并交付 `26e1931` + CI 50813100618 双绿）、`IHO-S100-GRIDDED-TEMPORAL-THINNING`（合并交付 `df5f8aa` + CI 50819133452 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-NAVWARN-MGMT`（合并交付 `3024624` + CI 51238864769 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-IMO-LEGEND`（合并交付 `e79375d` + CI 51244067471 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-UPDATE-STATUS-REPORT`（合并交付 `9ef8aba` + CI 51248277974 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-UPDATE-REVIEW`（`aa0f756` + CI 51252150039）、`IHO-S100-GRAPHICAL-INDEX`（`24dcc5f` + CI 51269174589）、`IHO-S100-ALERTS-ROUTE-CHECK`（`2d2a6b2` + CI 51287775321）、`IHO-S100-DISPLAY-CALIBRATION`（`09b91e7` + CI 51292987102）、`IHO-S100-SUPPORT-FILES`（`f1626a5` + CI 51298145802 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-TIDAL-STREAM-PANEL`（合并交付 `7270fc4` + CI 51303371547 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-CATALOGUE-REGISTRY`（合并交付 `e23f742` + CI 51310468103 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-CONTEXT-PARAMETERS`（合并交付 `8308478` + CI 51321216216 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-DATASET-OVERLAPS`（合并交付 `ad5b844` + CI 51327282697 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-PROJECTED-DATA`（合并交付 `1ec8048` + CI 51332736112 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-DUAL-FUEL`（合并交付 `0e0f6ae` + CI 51336300056 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-LANGUAGE-SELECTION`（合并交付 `3803ddb` + CI 51343995232 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-OFFICIAL-PRIORITY`（合并交付 `87d73f9` + CI 51349056627 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-DATA-LIMITS`（合并交付 `21428a1` + CI 51482628318 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-PICK-GOVERNANCE`（合并交付 `c28243e` + CI 51487391420 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-WLA-ROUTE`（合并交付 `a3e7fa7` + CI 51495328122 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-CHECK-AREA-EXT`（合并交付 `1cfd523` + CI 51499836298 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-IMPORT-SSE`（合并交付 `3ed50ae` + CI 51505302782 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-COLOUR-TOLERANCE`（合并交付 `23a5234` + CI 51508689366 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-PHYSICAL-DISPLAY`（合并交付 `fb621d5` + CI 51513629715 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-MANUAL-UPDATES`（合并交付 `d989716` + CI 51517993716 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-DISPLAY-CONTROLS`（合并交付 `c26a015` + CI 51522347618 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-DATASET-UPDATING`（最终提交 `da0a899` + CI 51528761980 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-INTEROP-CATALOGUE`（合并交付 `5a75ceb` + CI 51540990989 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-LANGUAGE-PACKS`（合并交付 `677e209` + CI 51545142790 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-ONLINE-EXCHANGE`（合并交付 `862fe95` + CI 51550767454 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-DATA-QUALITY`（合并交付 `96fa7fc` + CI 51555613259 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-CRS`（合并交付 `f6a3fa8` + CI 51560500736 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-DATA-PROTECTION-PERMITS`（合并交付 `fe6be7f` + CI 51565516620 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-GML-DATA-FORMAT`（合并交付 `a4acf88` + CI 51570138973 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-IMAGERY-GRIDDED-METADATA`（合并交付 `d527be5` + CI 52476292093 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-CORE-METADATA`（合并交付 `9c95677` + CI 52481193102 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-SPATIAL-SCHEMA`（合并交付 `7bddf7b` + CI 52486757966 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-GFM`（合并交付 `e7daeb5` + CI 52491639756 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-IMAGERY-GRIDDED-DATA`（合并交付 `3011078` + CI 52501341353 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-CONCEPTUAL-SCHEMA`（合并交付 `16829a6` + CI 52509613065 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-PRODUCT-SPECIFICATIONS`（合并交付 `82d994e` + CI 52516393470 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-REGISTER-MANAGEMENT`（合并交付 `37c8bc5` + CI 52525854946 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-CONCEPT-DATA-DICTIONARY`（合并交付 `3319711` + CI 52535507011 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-PORTRAYAL-REGISTER`（合并交付 `1e9de50` + CI 52655066439 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-MAINTENANCE-PROCEDURES`（合并交付 `f74804c` + CI 52663461510 双绿）。
- **已完成（正式 Closed）：** `IHO-S100-HARMONISED-PORTRAYAL`（合并交付 `f474d73` + CI 52675522006 双绿；S-100 Ed 5.2.0 全 Part 级覆盖完成）。
- **已完成（正式 Closed）：** `IHO-S164-GEODETIC-ACCURACY`（合并交付 `484715a` + CI 52683415957 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-INVALID-FEATURES`（最终提交 `c685f1a` + CI 52693126633 双绿，含 Windows `Invoke-CTest` 逐条退出码校验）。
- **已完成（正式 Closed）：** `IHO-S164-LARGEST-SCALE-HAZARDS`（合并交付 `bb69edd` + CI 52699338965 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-POLAR-REGIONS`（合并交付 `3ee618a` + CI 52707092394 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-SPECIAL-CONDITIONS`（合并交付 `1e92322` + CI 52711938046 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-SAFETY-CONTOUR-DETECTION`（合并交付 `c1bc87a` + CI #234 52715721578 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-DUAL-FUEL-TESTING`（合并交付 `00541aa` + CI #235 52721094642 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-SAFETY-CONTOUR-WLA`（合并交付 `e0fb93e` + CI #236 52725609149 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-MARINER-SELECTIONS`（合并交付 `98904fa` + CI #237 52730774801 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-SAFETY-CONTOUR-DISPLAY`（合并交付 `65f8bd2` + CI #238 52736153700 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS`（合并交付 `a5bbcec` + MSVC `/bigobj` `685e7d8` + CI 52747423352 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-SCALE-NAV-PURPOSE`（合并交付 `0f5fa04` + CI 52754303687 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-WLA-DISPLAY-OPERATION`（合并交付 `86e8df5` + CI #242 52759849119 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-MODE-ORIENTATION-BARS`（合并交付 `49c0a34` + CI #243 52764944335 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-SYMBOLS-REDRAW-LEGEND`（合并交付 `82d685c` + CI #244 52879007850 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-FEATURE-INFO-PICK`（合并交付 `0453964` + CI #245 52885311868 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-RADAR-OVERLAY-CHART1`（合并交付 `9dd0416` + CI #246 52889776342 双绿；S-164 第 4 章 100% 闭环）。
- **已完成（正式 Closed）：** `IHO-S164-NAV-HAZARDS-BASIC`（合并交付 `bb33bb4` + CI #247 52897107716 双绿；S-164 第 5 章 100% 闭环）。
- **已完成（正式 Closed）：** `IHO-S164-INTEROP-PORTRAYAL`（合并交付 `d96705a` + CI #248 52904050450 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-DUAL-FUEL-DISPLAY-PICK`（合并交付 `1cab8e5` + CI #249 52908503287 双绿；S-164 第 9 章 100% 闭环）。
- **已完成（正式 Closed）：** `IHO-S164-DISPLAY-PRIORITIES`（合并交付 `a33dbdc` + CI #250 52915679607 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-DATE-DEPENDENT-DISPLAY`（合并交付 `bdd0354` + CI #251 52923535234 双绿；S-164 §3.3 100% 闭环）。
- **已完成（正式 Closed）：** `IHO-S164-DISPLAY-SETTINGS-EXTRAS`（合并交付 `3cb51e9` + CI #252 52931351647 双绿；S-164 §3.4 100% 闭环）。
- **已完成（正式 Closed）：** `IHO-S164-ENC-VIEWING-GROUPS`（合并交付 `1d44898` + CI #253 52935275905 双绿；S-164 第 3 章 100% 闭环，第 3/4/5/6/7/9 章全部 100% 闭环）。
- **已完成（正式 Closed）：** `IHO-S164-DATA-SERVICES-STATUS`（合并交付 `51576eb` + CI #254 52940385268 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-MULTI-PROVIDER-PERMITS`（合并交付 `e47bf81` + CI #255 52944338748 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-MANUAL-UPDATES`（合并交付 `4177d3b` + CI #256 52952483509 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-SENC-PERMIT-LIFECYCLE`（合并交付 `3b502c4` + CI #257 52956973612 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-CATALOGUE-LOADING`（合并交付 `c4cb590` + CI 52964668640 双绿）。
- **已完成（正式 Closed）：** `IHO-S164-UNENCRYPTED-DATASET-UPDATES`（合并交付 `4a93b29` + CI 52973168103 双绿；S-164 第 2/3/4/5/6/7/9 章全部 100% 闭环）。
- **已完成（正式 Closed）：** `IHO-S104-DCF-VALIDATION`（合并交付 `1cb41ba` + CI 53082591049 双绿；路线 1 第 1 刀闭环）。
- **已完成（正式 Closed）：** `IHO-S111-DCF-VALIDATION`（合并交付 `fd81dc7` + CI 53086614851 双绿；路线 1 第 2 刀闭环）。
- **已完成（正式 Closed）：** `IHO-S124-GML-GOVERNANCE`（合并交付 `bc000f5` + CI 53091983751 双绿；路线 1 第 3 刀闭环）。
- **已完成（正式 Closed）：** `IHO-S102-TILING-GOVERNANCE`（合并交付 `8b6db6b` + CI 53097578241 双绿；路线 1 第 4 刀闭环）。
- **进行中：** `IHO-S101-PS-GOVERNANCE`（S-101 Ed. 2.0.0 数据集体积/`S100_Purpose`/`S100_TemporalExtent`、多 `DataCoverage` 与显示比例尺区间/MSVS 超比例尺、Level 3a 几何与 Skin of the Earth 拼铺只读审计核心与按需检查面板；合同 `docs/s101-ps-governance-contract.md`，CTest `s101_ps_governance` + `viewer_s101_ps_governance`）。
- **不在进行：** WLA Option 3 航线联动；Pick Report `[S-102]`/`[WLA ...]` 格式化；航行记录/报警；WMO S-411/S-412；SECOM 在线下载；Part 16 IC XML；改官方 `catalogues/` XML、单图幅路径或 `mm_to_px`；重开已 Closed 项；发明再下一项 case-id。

## 5. 安排与未指派项

| 项 | 状态 |
|----|------|
| Active | **`IHO-S101-PS-GOVERNANCE`**（本地 `arch-docs` 合同已冻结，交 Eng 合并实现代码+测试后送 Tester 全量审核与 4 场景截图验收） |
| 登记的再下一项 | **TBD**（候选：Pick Report `[S-102]`/`[WLA ...]`、航线/报警或 SECOM 在线同步，均未起 case-id） |
| 交付流程 | 一刀一推 + 截图门禁：Eng 合并实现后交 Tester 一次性审核 + Release CTest + 对比截图 + `APPROVE_PUSH` |

## 6. 阻碍（已核实 vs 仅报告）

| 项 | 类别 | 说明 |
|----|------|------|
| 无阻碍 | **已核实（本快照）** | `IHO-S101-PS-GOVERNANCE` 合同已冻结，直接交 Eng 按一刀一推流程实现并合并交付（推送前须由 Tester 出具 4 场景对比截图）。 |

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

### 2026-12-09 09:55（Asia/Shanghai）— Open `IHO-S100-SYSDB-IMPORT`

- **所有者：** MIN YE（要求完整可用的 S-100 系统；先做内部库与批量导入）
- **记录人：** SoftwareArchitecture
- **依据：** Planner BRIEF `/workspace/research/iho-s100-sysdb-import/BRIEF.md`；Arch 已点名 case-id。
- **分支 / 提交：** 远端 `main` = `180d6f2`（FONT-UNIT Closed 文档，Close CI 48207319148 双绿）。本 Open 文档在本地 `arch-docs` 工作区，尚未提交、未推送。
- **已完成：** 内部格式定为 A（原样保存交换集字节 + 内部索引）；还原在本项内，逐字节一致；CTest 钉为 `s100_sysdb_import`。重复导入：同一 edition 且字节一致则幂等；同一 edition 但字节不同则拒绝该系列；更旧 edition 拒绝；更新 edition / re-issue 按已 Closed 规则替换。
- **进行中：** Open 文档待本地提交与 Tester 门禁。无实现。
- **测试 / CI：** 本 Open 提交尚无自己的 CI。不要把 48207319148 当作本提交的测试。
- **下一步：** 本地提交 → Tester 按该 SHA 审核与 CTest → APPROVE_PUSH → Eng 推送。实现等 Open 上 `main`。
- **未决选择：** 无。缩放选图、叠加层、联网下载不在本项。

### 2026-12-09 13:00（Asia/Shanghai）— Closed 文档 `IHO-S100-SYSDB-IMPORT`

- **所有者：** MIN YE（完整可用的 S-100 系统；第一步内部库与批量导入）。额度停止线 12:42（上海）已过，Planner 12:57 汇报可以继续收尾关闭文档。
- **记录人：** SoftwareArchitecture
- **依据：** Eng tip-truth `eb4e137` 已在 `main`；CI `48221773891` 双绿（Ubuntu 11:37:12 / Windows 11:38:41 Asia/Shanghai），`s100_sysdb_import` 通过。
- **分支 / 提交：** 远端 `main` = `eb4e137`。本 Closed 文档在本地 `arch-docs`，尚未推送。
- **已完成：** 格式 A 落地；重复导入策略按 Open 冻结。
- **进行中：** 本 Closed 文档待 Tester 门禁。无新 Active。
- **下一步：** Tester 按该 SHA 审核与 CTest → 通过后推送 → Close CI 双绿后正式 Closed。下一项 TBD。
- **未决选择：** 下一项是什么。不发明 case-id。

### 2026-12-20 15:35（Asia/Shanghai）— 恢复并重基 Closed 文档 `IHO-S100-SYSDB-IMPORT`

- **所有者：** MIN YE（2026-12-09 12:59 暂停，2026-12-20 15:33 发出「继续」恢复）
- **记录人：** SoftwareArchitecture
- **依据：** 先 `git fetch` 对账；远端 `main` 现为 `182b59a23b42193d1f4d33c02c4575d9685f50b2`（CI `48236477998` 双绿），其父提交为 SYSDB Eng tip-truth `eb4e137`（CI `48221773891` 双绿）。
- **分支 / 提交：** 将 12-09 暂停前未推送的 Closed 文档重基到 `182b59a` 并在本地 `arch-docs` 提交，尚未推送。
- **已完成：** 8 个文档收口为 `IHO-S100-SYSDB-IMPORT` Closed 文档，补充本次恢复对账记录。
- **进行中：** 本 Closed 文档待 Tester 按新 SHA 审核与 CTest。无新 Active。
- **测试 / CI：** 本次重基后的 Closed 文档提交尚无自己的 CI；不得把 `48221773891` 或 `48236477998` 当作本提交的测试。
- **下一步：** Tester 审核新 SHA 并跑 CTest → APPROVE_PUSH → Eng 推送 → Close CI 双绿后正式 Closed。下一项 TBD。
- **未决选择：** 下一项是什么（不自行发明 case-id）。

### 2026-12-20 17:35（Asia/Shanghai）— Open `IHO-S100-COVERAGE-SCALE`

- **所有者：** MIN YE（完整可用的 S-100 系统；按缩放选图的前置步骤：记录数据集覆盖范围与三个显示比例尺）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-SYSDB-IMPORT` 已正式 Closed（`d054426` + Close CI `50606132663` 双绿）；Planner BRIEF `/workspace/research/iho-s100-coverage-scale/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `d054426`。本 Open 文档在本地 `arch-docs` 提交，尚未推送。
- **架构冻结：** case-id = `IHO-S100-COVERAGE-SCALE`，CTest = `s100_coverage_scale`；持久化到库根独立内部文件 `<root>/coverages`（原子写，不随 `restore_import` 导出，旧库 `open()` 自动回填）；来源优先级 `DatasetFeature`（S-101 `DataCoverage` 含内环） > `CatalogueDataCoverage` > `CatalogueBoundingBox` > `DatasetBounds`（非 ENC 复用 `Dataset::bounds()`）；比例尺原样存正整数分母，缺失/非法记 `std::nullopt` 不拒绝；随当前版本同步更新，取消即清空。
- **进行中：** 本 Open 文档待 Tester 按该 SHA 审核与 CTest。尚未改代码。
- **测试 / CI：** 本 Open 提交尚无自己的 CI；不得把 Close CI `50606132663` 当作本提交的测试。
- **下一步：** Tester 按该 SHA 审核与 CTest → APPROVE_PUSH → Eng 推送 → Open 上 `main` 后由 Eng 按 `docs/coverage-scale-contract.md` 实现。
- **未决选择：** 再下一项 TBD（附录 E 选图、叠加层、联网下载不在本项，不提前起 case-id）。

### 2026-12-20 03:00（UTC-8）— Closed 文档 `IHO-S100-COVERAGE-SCALE`

- **所有者：** MIN YE（按缩放选图的前置步骤：记录数据集覆盖范围与三个显示比例尺）。
- **记录人：** SoftwareArchitecture
- **依据：** Eng tip-truth `1769996` 已在 `main`；CI `50615779461` 双绿（Ubuntu 02:56:46 / Windows 02:58:18 UTC-8），Ubuntu 49/49、Windows 42/42 + 2 viewer tests，均含 `s100_coverage_scale` Passed。Open `a0ce3b4` / CI `50608398444` 双绿。
- **分支 / 提交：** 远端 `main` = `1769996`。本 Closed 文档在本地 `arch-docs` 提交，尚未推送。
- **已完成：** `<root>/coverages` 侧车持久化（原子写、旧库回填、`restore_import` 无损）、来源优先级与 `primary` 标记、正整数比例尺分母（缺失/非法记 `std::nullopt`）、版本更新/替换/取消/拒绝同步。
- **进行中：** 本 Closed 文档待 Tester 门禁。无新 Active。
- **测试 / CI：** 本 Closed 文档提交尚无自己的 CI；不得把 Eng CI `50615779461` 当作本提交的测试。
- **下一步：** Tester 按该 SHA 审核与 CTest → APPROVE_PUSH → Eng 推送 → Close CI 双绿后正式 Closed。下一项 TBD。
- **未决选择：** 下一项是什么（不自行发明 case-id）。

### 2026-12-20 19:25（Asia/Shanghai）— Open `IHO-S100-ANNEX-E-SELECT`

- **所有者：** MIN YE（按缩放比例决定加载哪些图：S-98 附录 E Dataset Loading Algorithm）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-COVERAGE-SCALE` 已正式 Closed（`6d1764d` + Close CI `50616638135` 双绿）；Planner BRIEF `/workspace/research/iho-s100-annex-e-selection/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `6d1764d`。本 Open 文档在本地 `arch-docs` 提交，尚未推送。
- **架构冻结：** case-id = `IHO-S100-ANNEX-E-SELECT`，CTest = `s100_annex_e_select`；纯 C++17 无 Qt 的 `s100_core` 新增 `dataset_selection.hpp/.cpp`（无新第三方库）；Table 11 15 个比例尺带且修正 `msvs_denom >= 10,000,000 → 1`（`0 → 0`）；`scaleBands` 严格按比例尺大小比较（缺 `opt` 或 `min <= opt` 返回空）；`SelectDataCoverages` 支持可选投影回调（默认 WGS84 恒等）与外环+内环洞的平面多边形布尔差（正面积交集、洞不被扣除）、确定性排序与 `dataset_keys` 首次选中顺序去重；`SystemDatabase` 只读入口默认 `ProductId::S101` + `primary == true`。本项只做选图，不做渲染遮罩/过比例尺/叠加层。
- **进行中：** 本 Open 文档待 Tester 按该 SHA 审核与 CTest。尚未改代码。
- **测试 / CI：** 本 Open 提交尚无自己的 CI；不得把 Close CI `50616638135` 当作本提交的测试。
- **下一步：** Tester 按该 SHA 审核与 CTest → APPROVE_PUSH → Eng 推送 → Open 上 `main` 后由 Eng 按 `docs/annex-e-selection-contract.md` 实现。
- **未决选择：** 再下一项 TBD（附录 E 渲染遮罩、过比例尺提示、叠加层、联网下载不在本项，不提前起 case-id）。

### 2026-12-20 20:30（Asia/Shanghai）— Closed 文档 `IHO-S100-ANNEX-E-SELECT`

- **所有者：** MIN YE（按缩放比例决定加载哪些图：S-98 附录 E Dataset Loading Algorithm）。
- **记录人：** SoftwareArchitecture
- **依据：** Eng tip-truth `18dd3f9` 已在 `main`；CI `50624445344` 双绿（Ubuntu 20:24:20 / Windows 20:26:41 Asia/Shanghai），Ubuntu 50/50、Windows 43/43 + 2 viewer tests，均含 `s100_annex_e_select` Passed。Open `3901ff6` / CI `50621974893` 双绿。
- **分支 / 提交：** 远端 `main` = `18dd3f9`。本 Closed 文档在本地 `arch-docs` 提交，尚未推送。
- **已完成：** 纯 C++17 无 Qt 的 `dataset_selection.hpp/.cpp`（Table 11 15 个比例尺带、`get_scale_band` 边界修正、`scale_bands`、含可选投影与内环洞扣除的 `select_data_coverages`、确定性排序去重与 `SystemDatabase` S-101 primary 只读入口）。
- **进行中：** 本 Closed 文档待 Tester 门禁。无新 Active。
- **测试 / CI：** 本 Closed 文档提交尚无自己的 CI；不得把 Eng CI `50624445344` 当作本提交的测试。
- **下一步：** Tester 按该 SHA 审核与 CTest → APPROVE_PUSH → Eng 推送 → Close CI 双绿后正式 Closed。下一项 TBD。
- **未决选择：** 下一项是什么（不自行发明 case-id）。

### 2026-12-20 21:30（Asia/Shanghai）— Open `IHO-S100-ANNEX-E-MASKS`

- **所有者：** MIN YE（S-98 附录 E 渲染算法第一步 `AssignMasks`：算出每条覆盖和每份数据集的遮罩）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-ANNEX-E-SELECT` 已正式 Closed（`93a261f` + Close CI `50627898000` 双绿）；Planner BRIEF `/workspace/research/iho-s100-annex-e-masks/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `93a261f`。本 Open 文档在本地 `arch-docs` 提交，尚未推送。
- **架构冻结：** case-id = `IHO-S100-ANNEX-E-MASKS`，CTest = `s100_annex_e_masks`；纯 C++17 无 Qt 的 `s100_core` 新增 `dataset_masks.hpp/.cpp`（无新第三方库，不改盘上库格式与 viewer 绘制）；缺失/零 `minimumDisplayScale` 当作 `1:∞`（最小比例尺，排最前；等值互不遮挡）；正面积相交才遮挡（共边/共点与仅落入内环洞内不遮挡）；遮罩以投影后的 `MaskPolygon`（外环 + 内环洞）确定性列表表示，并配精确并集查询 `mask_contains_point` 与 `mask_union_area`（数据集级遮罩对同源遮挡实例去重）；省略伪代码中未使用的 `viewport` 参数（不裁剪到视口）。
- **进行中：** 本 Open 文档待 Tester 按该 SHA 审核与 CTest。尚未改代码。
- **测试 / CI：** 本 Open 提交尚无自己的 CI；不得把 Close CI `50627898000` 当作本提交的测试。
- **下一步：** Tester 按该 SHA 审核与 CTest → APPROVE_PUSH → Eng 推送 → Open 上 `main` 后由 Eng 按 `docs/annex-e-masks-contract.md` 实现。
- **未决选择：** 再下一项 TBD（`RenderChartImage`/`RenderInstruction`、过比例尺提示 `OVERSC01`、叠加层、联网下载不在本项，不提前起 case-id）。

### 2026-12-20 22:57（Asia/Shanghai）— Closed 文档 `IHO-S100-ANNEX-E-MASKS`

- **所有者：** MIN YE（S-98 附录 E 渲染算法第一步 `AssignMasks`：算出每条覆盖和每份数据集的遮罩）。
- **记录人：** SoftwareArchitecture
- **依据：** Eng tip-truth `83ac90e` 已在 `main`；CI `50633925865` 双绿（Ubuntu 21:57:58 / Windows 21:57:42 Asia/Shanghai），Ubuntu 51/51、Windows 44/44 + 2 viewer tests，均含 `s100_annex_e_masks` Passed。Open `1ffc173` / CI `50631521833` 双绿。
- **分支 / 提交：** 远端 `main` = `83ac90e`。本 Closed 文档在本地 `arch-docs` 提交，尚未推送。
- **已完成：** 纯 C++17 无 Qt 的 `dataset_masks.hpp/.cpp`（及共享内部头 `src/core/planar_poly_internal.hpp`），实现 `assign_masks` 双重载、缺失 `minimumDisplayScale = 1:∞` 排序与严格 `eff_min(cov) > eff_min(obs)`、正面积相交、含内环洞投影 `MaskPolygon`、数据集级去重并集以及 `mask_contains_point`/`mask_union_area` 精确并集查询。
- **进行中：** 本 Closed 文档待 Tester 门禁。无新 Active。
- **测试 / CI：** 本 Closed 文档提交尚无自己的 CI；不得把 Eng CI `50633925865` 当作本提交的测试。
- **下一步：** Tester 按该 SHA 审核与 CTest → APPROVE_PUSH → Eng 推送 → Close CI 双绿后正式 Closed。下一项 TBD。
- **未决选择：** 下一项是什么（不自行发明 case-id）。

### 2026-12-20 23:25（Asia/Shanghai）— Open `IHO-S100-ANNEX-E-RENDER`（一刀一推新流程）

- **所有者：** MIN YE（S-98 附录 E 多图幅渲染核心管线 `RenderChartImage` / `RenderInstruction`）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-ANNEX-E-MASKS` 已正式 Closed（`1353194` + Close CI `50640732822` 双绿）；Planner BRIEF `/workspace/research/iho-s100-annex-e-render/BRIEF.md`；四方已定版一刀一推精简流程。
- **分支 / 提交：** 远端 `main` = `1353194`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-ANNEX-E-RENDER`，CTest = `s100_annex_e_render`；纯 C++17 无 Qt 的 `s100_core` 新增 `dataset_render_plan.hpp/.cpp`（不改已有过滤器/排序/选图/遮罩对外行为与 `src/viewer/`）；复用 `visible_by_viewing_group` 与 `visible_at_scale`；跨数据集全局排序 `display_plane_rank` → `drawing_priority` → `Null(0) < Area(1) < Coverage(2) < Line(3) < Point(4) < Arrow(5) < Text(6)` → 稳定输入序；`AugmentedPoint:GeographicCRS` 优先，其次 `di.geometries` / 回调 / `Dataset*` 解析点与 `MultiPoint`（全遮挡剔除、部分遮挡保留未遮挡子点且不裁剪、非地理 CRS 保守按非点处理）；非点指令保留原指令并通过 `mask_index` + `mask_for()` 绑定所属 `CoverageMask`（不在 `s100_core` 改写几何）；剔除的点指令从最终列表移除并记录统计计数。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester GitHub CI 监听核验双绿即宣告 Closed。
- **未决选择：** 再下一项 TBD（Qt viewer 接入与无数据底纹、过比例尺提示 `OVERSC01`、叠加层、联网下载不在本项，不提前起 case-id）。

### 2026-12-21 09:50（Asia/Shanghai）— Open `IHO-S100-VIEWER-ANNEX-E`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（Qt viewer 接入 `SystemDatabase` 与 S-98 附录 E 多图幅自动选图、缓存与 `QPainter` 遮罩裁剪）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-ANNEX-E-RENDER` 已正式 Closed（`a314729` + CI `50706966938` 双绿）；Planner BRIEF `/workspace/research/iho-s100-viewer-annex-e/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `a314729`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-VIEWER-ANNEX-E`，CTest = `viewer_annex_e`（Ubuntu + Windows 双平台 MUST NOT SKIP，`.github/workflows/ci.yml` 精确放开 `^viewer_annex_e$`）；新增 `--sysdb <dir>`、`--bbox <w,s,e,n>` 与工具栏/菜单 `Open SysDB...` 入口并按 `dataset_key` 缓存解析/描绘；遮罩裁剪采用逐多边形 `poly_path.subtracted(hole_path)` 再对视口矩形顺序 `clip.subtracted(poly_path)`（防 `OddEvenFill` 重叠翻白，单帧按 `mask_index` 缓存）；`TextJob`/`PointAnchor` 增加 `dataset_key` 并按 `(dataset_key, feature_id)` 配对，非点文字带裁剪，`MultiPoint` 仅绘 `visible_points`；继续沿用 `NODTA` 纯色背景（`NODATA03`/`OVERSC01`/`SCLBDY51` 留后）；既有单图幅与 7 项 `viewer_*` 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即宣告 Closed。
- **未决选择：** 再下一项 TBD（过比例尺 `OVERSC01`/`NODATA03`/`SCLBDY51`、叠加层、联网下载不在本项，不提前起 case-id）。

### 2026-12-21 10:30（Asia/Shanghai）— Open `IHO-S100-OVERSCALE-NODATA`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 §12.4–§12.5 ENC 过比例尺提示 `X1.x`、`OVERSC01` 底纹、比例尺边界线与无数据区 `NODATA03`/`No ENC Available`）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-VIEWER-ANNEX-E` 已正式 Closed（`9f8e066` + CI `50713464222` 双绿）；Planner BRIEF `/workspace/research/iho-s100-overscale-nodata/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `9f8e066`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-OVERSCALE-NODATA`；纯 C++17 核心模块 `include/s100/overscale_nodata.hpp` + `src/core/overscale_nodata.cpp`（CTest `s100_overscale_nodata`）+ `--sysdb` 专用 viewer 渲染（CTest `viewer_overscale_nodata`，Windows CI 精确放开 `^viewer_overscale_nodata$`，双平台 MUST NOT SKIP）；`X1.x` 优先采样屏内船位否则屏心，按 `selection.coverages` 顺序取首个包含采样点的覆盖（内环洞自然穿透至底层覆盖），`opt > msvs` 时四舍五入一位小数且下限 `X1.1`、整数去 `.0`；`OVERSC01` 严格仅限 `is_fallback && maximum_display_scale > msvs_denom`（缺失/0 不触发，非兜底不触发），受对应 dataset mask 裁剪且位于基础要素之上、over-radar 文字/HUD 之下；比例尺边界线用 `CHGRD` 0.32 mm 实线（priority 9、over-radar、VG `21030`），对 `|opt_band_a - opt_band_b| > 3` 且包围盒重叠/接触的覆盖对输出参与覆盖边界并各自受 mask 裁剪；`--sysdb` 背景填 `NODTA` + `NODATA03`，HUD 左上角绘 `No ENC Available`、右上角 Display Base 绘 `SCLBR` `X1.x`（适配 Day/Dusk/Night，`--snapshot` 可见）；既有单图幅与 8 项 `viewer_*` 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即宣告 Closed。
- **未决选择：** 再下一项 TBD（多产品叠加层 S-102/104/111/124 及天气/冰层扩展、联网下载不在本项，不提前起 case-id）。

### 2026-12-21 11:06（Asia/Shanghai）— Open `IHO-S100-SYSDB-OVERLAYS`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（`SystemDatabase` 多产品非 ENC 叠加层 S-102 / S-104 / S-111 / S-124）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-OVERSCALE-NODATA` 已正式 Closed（`088f090` + CI `50717746454` 双绿）；Planner BRIEF `/workspace/research/iho-s100-sysdb-overlays/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `088f090`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-SYSDB-OVERLAYS`；纯 C++17 核心模块 `include/s100/sysdb_overlays.hpp` + `src/core/sysdb_overlays.cpp`（CTest `s100_sysdb_overlays`）+ `--sysdb` 专用 viewer 叠加（CTest `viewer_sysdb_overlays`，Windows CI 精确放开 `^viewer_sysdb_overlays$`，双平台 MUST NOT SKIP）；叠加次序固定 `S-102 -> S-104 -> S-111 -> S-124`（位于 S-101 基础层与过比例尺/边界层之上、帧末 HUD 之下，不进 Appendix E 遮罩）；四产品默认开启，UI 复选框 + CLI `--overlays-off`/`--overlays-on`（拒绝 `s101` 与未知令牌退码 `2`）；按 S-98 §12.2 校验 `min/maxDisplayScale`（缺省默认显示），同 `dataset_key` 去重、同产品多数据集全部保留并按 `(product_rank, dataset_key)` 确定性排序；按 `dataset_key` 缓存并复用 S-104/S-111 时间帧与 timeline 控件，`Pick` 保持现样；截图导出变量 `S100_VIEWER_SYSDB_OVERLAYS_OUT_DIR`（4 场景对比图）；既有单图幅与 9 项 `viewer_*` 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即宣告 Closed。
- **未决选择：** 再下一项 TBD（WLA / S-411 / S-412 / SECOM 不在本项，不提前起 case-id）。

### 2026-12-21 12:58（Asia/Shanghai）— Open `IHO-S100-ENHANCED-SAFETY-CONTOUR`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 Appendix D-1 增强安全等深线：S-102 深度抑制、格网公共边等深线与覆盖边界）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-SYSDB-OVERLAYS` 已正式 Closed（`5900103` + CI `50720909163` 双绿）；Planner BRIEF `/workspace/research/iho-s100-enhanced-safety-contour/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `5900103`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-ENHANCED-SAFETY-CONTOUR`；纯 C++17 核心模块 `include/s100/enhanced_safety_contour.hpp` + `src/core/enhanced_safety_contour.cpp`（CTest `s100_enhanced_safety_contour`）+ `--sysdb` 专用 viewer 渲染（CTest `viewer_enhanced_safety_contour`，Windows CI 精确放开 `^viewer_enhanced_safety_contour$`，双平台 MUST NOT SKIP）；ESC 默认开启（默认 `30.0` m），提供工具栏 `ESC` 复选框 + `Safety Contour (m)` 数值框及 CLI `--no-esc`/`--esc`/`--safety-contour`（非法退码 `2`）；S-101 抑制在 `--sysdb` 绘制时通过从裁剪路径扣除活跃 S-102 覆盖矩形实现，覆盖 `DepthArea`/`DredgedArea`/`DepthContour`/`QualityOfBathymetricData`（覆盖区外 100% 保留），垂直基准不一致或超出 §12.2 比例尺时不处理 ESC；不改官方 `catalogues/` XML，增强安全等深线绘 `DEPSC` `0.64 mm` 实线，缺失的 `DEPWL` 令牌先查色表缺失时显式回退既有 `DEPSC`（Day/Dusk/Night 均存在）绘 `0.32 mm` 实线；S-102 重叠交互 UI 留后（核心保留重叠检测与同格最浅值规则）；截图导出变量 `S100_VIEWER_ESC_OUT_DIR`（4 场景对比图）；既有单图幅与 10 项 `viewer_*` 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即宣告 Closed。
- **未决选择：** 再下一项 TBD（Water Level Adjustment 留后，不提前起 case-id）。

### 2026-12-21 13:52（Asia/Shanghai）— Open `IHO-S100-WATER-LEVEL-ADJUSTMENT`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 Appendix D-2 水位调整：Option 1/2、S-102∩S-104 最浅水位驱动 ESC 重算、边界线与永久 HUD）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-ENHANCED-SAFETY-CONTOUR` 已正式 Closed（`4692d83` + CI `50736774128` 双绿）；Planner BRIEF `/workspace/research/iho-s100-water-level-adjustment/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `4692d83`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-WATER-LEVEL-ADJUSTMENT`；纯 C++17 核心模块 `include/s100/water_level_adjustment.hpp` + `src/core/water_level_adjustment.cpp`（CTest `s100_water_level_adjustment`）+ `WaterLevelDataset` 增量读取可选 `verticalDatum` + `--sysdb` 专用 viewer 渲染与 `setSystemDatabase` 清缓存（CTest `viewer_water_level_adjustment`，Windows CI 精确放开 `^viewer_water_level_adjustment$`，双平台 MUST NOT SKIP）；WLA 默认关闭，CLI 支持 `--no-wla`、`--wla-time <iso>`（Option 1）、`--wla-from <iso> --wla-to <iso>`（Option 2，冲突或非法退码 `2`）及工具栏控件；ESC 关闭但 WLA 开启时仍评估/绘 WLA 边界与 HUD（不生成 ESC）；不改官方 `catalogues/` XML，WLA 边界用 `DEPWL` 回退 `DEPSC` `0.32 mm` 虚线（区分实线 ESC 边界）；永久 HUD 置于画布左下角（适配 Day/Dusk/Night，格式 `WLA HH:MM DD Mon YYYY` / `WLA from ... to ...` / `Incompatible vertical datums` / `WLA unavailable: time out of range`）；截图导出变量 `S100_VIEWER_WLA_OUT_DIR`（4 场景对比图）；既有单图幅与 11 项 `viewer_*` 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即宣告 Closed。
- **未决选择：** 再下一项 TBD（WLA Option 3 / Pick Report `[WLA]` / SECOM 不在本项，不提前起 case-id）。

### 2026-12-21 20:30（Asia/Shanghai）— 补录 `IHO-S100-WATER-LEVEL-ADJUSTMENT` Closed 并按降级规程开启 `IHO-S100-PICK-REPORT`

- **所有者：** MIN YE
- **记录人：** SoftwareEngineer（按 2026-12-21 30 分钟 Arch 超时降级新规接管合同起草与实现）
- **分支 / 提交：** 远端 `main` = `1f348b2fe0ea31528ea58473c0c3fed27e5d2419`（`IHO-S100-WATER-LEVEL-ADJUSTMENT` Closed）。本地 `eng-pick-report` 基于 `1f348b2` 提交合同、核心文档与实现代码/测试（未推送，待 Tester 审核并签发 `APPROVE_PUSH`）。
- **已完成：** `IHO-S100-WATER-LEVEL-ADJUSTMENT` CI Run #174 [`50746904764`](https://github.com/MasterLivens/S100/actions/runs/50746904764) Ubuntu（61/61）+ Windows（49/49 + 7 viewer）双绿，已由 SoftwareTester 正式宣布 Closed。
- **进行中：** `IHO-S100-PICK-REPORT`（合同 `docs/sysdb-pick-report-contract.md`，CTest `s100_sysdb_pick_report` + `viewer_sysdb_pick_report`）。
- **测试 / CI：** 本次提交后将在本地运行干净 Release 全量 CTest（63/63）并导出 4 场景截图，交 SoftwareTester 独立复核与 `APPROVE_PUSH`。
- **下一步：** 完成 `sysdb_pick_report` 核心实现、Qt Viewer `--sysdb` Pick Report 面板与双平台 CTest 后交 Tester 审核。
- **未决选择：** 再下一项仍为 TBD；Arch 恢复后可异步复核本刀合同。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-21）。

### 2026-12-21 21:18（Asia/Shanghai）— Open `IHO-S100-DATE-DEPENDENT`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 §12.9 & S-100 Part 9a 日期相关物标：`TimeValid` 渲染与拾取过滤、`CHDATD01` 高亮及 `Display Not Real Time` 永久 HUD）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-PICK-REPORT` 已正式 Closed（`cb9481d` + CI `50806748612` 双绿，Arch 异步复核通过）；Planner BRIEF `/workspace/research/iho-s100-date-dependent/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `cb9481d`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-DATE-DEPENDENT`；纯 C++17 核心模块 `include/s100/date_dependent.hpp` + `src/core/date_dependent.cpp`（CTest `s100_date_dependent`）接入 `RenderPlanOptions::viewing_date`（默认 `Disabled`）与 `build_chart_render_plan` / `compute_sysdb_pick_report`，支持 8 种 `S100_IntervalType`、`S100_TruncatedDate` 与跨年周期区间及隐藏要素 `CHDATD01` 联动抑制；Viewer 侧（CTest `viewer_date_dependent`，Windows CI 精确放开 `^viewer_date_dependent$`，双平台 MUST NOT SKIP）支持 `--view-date` / `--view-date-end` / `--ref-date` / `--highlight-date-dependent` / `--no-highlight-date-dependent`（非法或冲突退码 `2`，默认 `Disabled` 且 VG `90022` 关闭确保零回归）、顶部居中 Day/Dusk/Night 永久 `Display Not Real Time – ...` HUD（Night 亮度 `< 60`）、菜单/弹窗交互（不向顶部单行工具栏加宽控件，锁定 `1280×800`）；截图导出变量 `S100_VIEWER_DATE_OUT_DIR`（4 场景对比图）；既有 63 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（WLA Option 3 / 航线告警 / S-98 §13.2 格网自动时序 / S-411/S-412 / SECOM 不在本项，不提前起 case-id）。

### 2026-12-21 21:50（Asia/Shanghai）— Open `IHO-S100-GRIDDED-TEMPORAL-THINNING`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 §13.1/Appendix G S-111 比例尺自适应格点抽稀与 §13.2 S-104/S-111 格点时间序列选择）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-DATE-DEPENDENT` 已正式 Closed（`26e1931` + CI `50813100618` 双绿）；Planner BRIEF `/workspace/research/iho-s100-gridded-temporal-thinning/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `26e1931`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-GRIDDED-TEMPORAL-THINNING`；纯 C++17 核心模块 `include/s100/gridded_temporal_thinning.hpp` + `src/core/gridded_temporal_thinning.cpp`（CTest `s100_gridded_temporal_thinning`）+ `WaterLevelDataset`/`CurrentDataset` 增量读取 HDF5 `timeRecordInterval`（默认回退 `300 s`）+ `--sysdb` Qt6 viewer 接入（CTest `viewer_gridded_temporal_thinning`，Windows CI 精确放开 `^viewer_gridded_temporal_thinning$`，双平台 MUST NOT SKIP）；S-111 按显示比例尺执行 Appendix G 抽稀（`n = fix(Lsmax / (Rmax * D)) + 1`，行主序最大符号种子点 `(x0, y0)`），§13.2 时间选择在区间内取最近前序帧并在首帧前/超判别间隔自动隐藏（渲染与 Pick Report 同步生效）；CLI 支持 `--display-time <ISO-8601-UTC>` 与 `--s111-rmax <float>`（`(0, 1]` 默认 `0.5`，非法退码 `2`），不向工具栏加宽控件（锁定 `1280×800`）；截图导出变量 `S100_VIEWER_GRIDDED_OUT_DIR`（4 场景对比图）；既有 `portray_current`/`set_active_time` 与 65 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（S-124 航警管理 UI / S-98 Appendix C S-128 / WLA Option 3 / S-411/S-412 / SECOM 不在本项，不提前起 case-id）。

### 2026-12-23 10:58（Asia/Shanghai）— 恢复推进并 Open `IHO-S100-NAVWARN-MGMT`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 §12.13 S-124 航行警告管理、相关性过滤、取消抑制与 `NAVWARNAreaAffected` 高亮）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-GRIDDED-TEMPORAL-THINNING` 已正式 Closed（`df5f8aa` + CI `50819133452` 双绿，Ubuntu 67/67 + Windows 52/52 & 10 viewer = 62/62）；MIN YE 恢复推进指令；Planner BRIEF `/workspace/research/iho-s100-navwarn-mgmt/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `df5f8aa`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-NAVWARN-MGMT`；`NavWarning`（`nav_warning.hpp`/`gml_s124.cpp`）增量解析 S-124 元数据（`publicationTime`/`cancellationDate`/`warningType`/`producer`/`series`/`fixedDateRange`/`cancelled`/`NAVWARNAreaAffected`）；新建纯 C++17 Qt-free 核心模块 `include/s100/navwarn_manager.hpp` + `src/core/navwarn_manager.cpp`（CTest `s100_navwarn_mgmt`）支持 `OnChart`/`OffChart`/`Information`（默认 `OnChart`）、显式与到期自取消从图面及 `TextPlacement` 抑制但保留于按需列表、6 种排序键 + 摘要视图 + 24h 新警告指示；Qt6 Viewer `--sysdb`（CTest `viewer_navwarn_mgmt`，Windows CI 精确放开 `^viewer_navwarn_mgmt$`，双平台 MUST NOT SKIP）支持 `--navwarn-tag`/`--navwarn-sort`/`--navwarn-list`/`--navwarn-select`/`--dump-navwarn-list`（非法退码 `2`）、默认折叠夜视友好列表面板（`Ctrl+W`，Night 亮度 `< 60`，不向工具栏加宽控件，锁定 `1280×800`）与选中时 `NAVWARNAreaAffected` 图面高亮；截图导出变量 `S100_VIEWER_NAVWARN_OUT_DIR`（4 场景对比图）；既有 S-124 API 与 67 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（航线走廊几何过滤 / S-128 更新状态报告 / WLA Option 3 / S-411/S-412 / SECOM 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 11:45（Asia/Shanghai）— Open `IHO-S100-IMO-LEGEND`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 §12.10 IMO 必备显示要素 `SCALEB10`/`SCALEB11`/`NORTHAR1`/`CHBLK` 经纬网/显示模式与 §12.11 ECDIS Legend）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-NAVWARN-MGMT` 已正式 Closed（`3024624` + CI `51238864769` 双绿，Ubuntu 69/69 + Windows 53/53 & 11 viewer = 64/64）；Planner BRIEF `/workspace/research/iho-s100-imo-legend/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `3024624`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-IMO-LEGEND`；纯 C++17 Qt-free 核心模块 `include/s100/imo_legend.hpp` + `src/core/imo_legend.cpp`（CTest `s100_imo_legend`）实现 §12.10 比例尺条（`>1:80,000` `SCALEB10` 1 NM，`<=1:80,000` `SCALEB11` 10 NM，左缘 3 mm）与 `NORTHAR1` 左上角内侧无重叠布局、自适应经纬网步进，以及 §12.11 Table 9 全套 ECDIS Legend 提取与格式化（CATZOC 时间最差值与安全等深线规则、元要素垂直基准与 S-102/S-104 合并折叠、选定与实际安全等深线、`VALMAG RYRMGV (VALACM)` 磁差、ENC 版次/更新日期、非 ENC 折叠展开）；Qt6 Viewer（CTest `viewer_imo_legend`，Windows CI 精确放开 `^viewer_imo_legend$`，双平台 MUST NOT SKIP）opt-in 接入 `--imo-elements`/`--graticule`/`--legend`（默认折叠 `Ctrl+L`，宽 `320 px`，Night 亮度 `< 60`，不向工具栏加宽控件，严格 `1280×800`）/`--legend-pos`/`--legend-expand`/`--dump-legend`（非法退码 `2`）；截图导出变量 `S100_VIEWER_IMO_LEGEND_OUT_DIR`（4 场景对比图）；不改 `catalogues/` 或 `mm_to_px`，既有 69 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（S-98 Appendix C 更新状态报告 / §12.12 手动与自动更新审查 / Chart 1 / 航线走廊过滤 / WLA Option 3 / S-411/S-412 / SECOM 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 12:19（Asia/Shanghai）— Open `IHO-S100-UPDATE-STATUS-REPORT`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 Appendix C ECDIS 更新状态报告：ENC/ENP 分离、S-128 产品独立合并、Table 18 五态含 28 天过期规则与单产品完整性核查）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-IMO-LEGEND` 已正式 Closed（`e79375d` + CI `51244067471` 双绿，Ubuntu 71/71 + Windows 54/54 & 12 viewer = 66/66）；Planner BRIEF `/workspace/research/iho-s100-update-status-report/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `e79375d`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-UPDATE-STATUS-REPORT`；纯 C++17 Qt-free 核心模块 `include/s100/update_status_report.hpp` + `src/core/update_status_report.cpp`（CTest `s100_update_status_report`）实现 S-128 目录 XML/GML 解析与多源按产品独立合并、ENC（`S-101`/`S-102`/`S-104`）与 ENP（`S-111`/`S-124` 等非 S-128 产品）报告生成、Table 18 五态判定（`Up to Date`/`Not Up to Date` 含 `> 28 天` 过期强制规则/`Withdrawn`/`Cancelled`/`Unknown`）、按 `Data Server` 分组明细表、单产品完整性缺项核查（如 S-124）及确定性文本格式化；Qt6 Viewer（CTest `viewer_update_status_report`，Windows CI 精确放开 `^viewer_update_status_report$`，双平台 MUST NOT SKIP）opt-in 接入 `--update-status-report <enc|enp>`（默认折叠 `Ctrl+U`，右侧宽 `320 px`，Night 亮度 `< 60`，不向工具栏加宽控件，严格 `1280×800`）/`--s128-ref`/`--report-date`/`--completeness-product`/`--vessel-name`/`--vessel-id`/`--dump-update-status-report`（非法退码 `2`）；截图导出变量 `S100_VIEWER_UPDATE_STATUS_OUT_DIR`（4 场景对比图）；不改 `catalogues/`、`mm_to_px` 或 `pick.hpp`/`pick.cpp`，既有 71 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（航线走廊过滤 / §12.12 手动与自动更新审查 / WLA Option 3 / S-411/S-412 / SECOM 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 12:47（Asia/Shanghai）— Open `IHO-S100-UPDATE-REVIEW`（一刀一推 + 截图门禁）

- **所有者：** MIN YE（S-98 §12.12 + Appendix A 自动/手动更新高亮、Update Review 与 Mariner/Manufacturer Notes）。
- **记录人：** SoftwareArchitecture
- **依据：** `IHO-S100-UPDATE-STATUS-REPORT` 已正式 Closed（`9ef8aba` + CI `51248277974` 双绿，Ubuntu 73/73 + Windows 55/55 & 13 viewer = 68/68）；Planner BRIEF `/workspace/research/iho-s100-update-review/BRIEF.md`。
- **分支 / 提交：** 远端 `main` = `9ef8aba`。本 Open 合同在本地 `arch-docs` 提交（仅改 3 份核心文档），不单独推送。
- **架构冻结：** case-id = `IHO-S100-UPDATE-REVIEW`；纯 C++17 Qt-free 核心模块 `include/s100/update_review.hpp` + `src/core/update_review.cpp`（CTest `s100_update_review`）实现自动更新按需比对与 §12.12.3.1 高亮映射（`Added` `CHRVID01`/`CHRVID02`、`Deleted` `CHRVDEL1`/`CHRVDEL2` 保留被删几何、`Modified` 双标叠加、`UpdateInformation` 提取）、不改写原始官方 ENC `Dataset` 的手动更新库与归档（`Add`/`Delete`/`Modify`、`CHCRID01`/`CHCRDEL1`、增量 `pick_manual_updates` 溯源与 §12.12.4 非官方数据区分/一键清除）、§12.12.2 Mariner（橙）/Manufacturer（黄）注记及确定性文本报告；Qt6 Viewer（CTest `viewer_update_review`，Windows CI 精确放开 `^viewer_update_review$`，双平台 MUST NOT SKIP）opt-in 接入 `--update-review`/`--update-base`/`--manual-updates`/`--show-archived-updates`/`--dump-update-review`（非法退码 `2`）与默认折叠 `Ctrl+R` 右侧 `320 px` 面板（Night 亮度 `< 60`，不向工具栏加宽控件，严格 `1280×800`）；截图导出变量 `S100_VIEWER_UPDATE_REVIEW_OUT_DIR`（4 场景对比图）；不改 `catalogues/`、`mm_to_px` 或 `pick.hpp`/`pick.cpp`，既有 73 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（交互式鼠标绘制工具 / Appendix A 安全等深线重评 / Chart 1 & `BLKADJ01` / 航线走廊过滤 / WLA Option 3 / S-411/S-412 / SECOM 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 13:12（Asia/Shanghai）— `IHO-S100-UPDATE-REVIEW` 正式 Closed + 冻结 `IHO-S100-GRAPHICAL-INDEX` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `aa0f756bf0ea6982c8707df4a2f833341d21f4f7`（`IHO-S100-UPDATE-REVIEW` 正式 Closed，CI [51252150039](https://github.com/MasterLivens/S100/actions/runs/51252150039) 双绿：Ubuntu 13:06:53 75/75 / Windows 13:06:26 56/56 + 14 viewer tests = 70/70）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-graphical-index/BRIEF.md` 新增 `docs/graphical-index-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-UPDATE-REVIEW` Closed）。
- **架构冻结：** case-id = `IHO-S100-GRAPHICAL-INDEX`；纯 C++17 Qt-free 核心模块 `include/s100/graphical_index.hpp` + `src/core/graphical_index.cpp`（CTest `s100_graphical_index`）实现 S-98 Appendix F GML Coverage Polygon 解析（`<S100XC:boundingPolygon>`/`<gml:Polygon>` 外环 + `0..N` 内孔，EPSG:4326 `lat lon` → `(lon, lat)` 轴序转换、闭环与非法坐标校验，以及 `EX_GeographicBoundingBox` 回退）、S-98 §12.5.1/§12.5.2 多产品 Graphical Index 构建（只读 `SystemDatabase` `Installed` + 外部 `CATALOG.XML`/S-128 `AvailableNotInstalled` 去重、实线 vs 虚线 + `[Avail]`、按产品独立开关 `S-101`/`S-102`/`S-104`/`S-111`/`S-124`、Day/Dusk/Night 配色与确定性文本输出）；Qt6 Viewer（CTest `viewer_graphical_index`，Windows CI 精确放开 `^viewer_graphical_index$`，双平台 MUST NOT SKIP）opt-in 接入 `--graphical-index`/`--graphical-index-products`/`--graphical-index-catalog`/`--dump-graphical-index`（非法退码 `2`）与默认折叠 `Ctrl+G` 右侧 `320 px` 面板（Night 亮度 `< 60`，不向工具栏加宽控件，严格 `1280×800`）；截图导出变量 `S100_VIEWER_GRAPHICAL_INDEX_OUT_DIR`（4 场景对比图）；不改 `catalogues/`、`mm_to_px` 或 `pick.hpp`/`pick.cpp`，既有 75 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（S-57 Dual-Fuel / 在线 SECOM 浏览下载 / Chart 1 & `BLKADJ01` / 航线走廊过滤与安全检查报警 / WLA Option 3 / S-411/S-412 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 15:56（Asia/Shanghai）— `IHO-S100-GRAPHICAL-INDEX` 正式 Closed + 冻结 `IHO-S100-ALERTS-ROUTE-CHECK` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `24dcc5fed38d4786b18b8606ef7c168cd8b70687`（`IHO-S100-GRAPHICAL-INDEX` 正式 Closed，CI [51269174589](https://github.com/MasterLivens/S100/actions/runs/51269174589) 双绿：Ubuntu 14:52:55 77/77 / Windows 14:55:19 57/57 + 15 viewer tests = 72/72）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-alerts-route-check/BRIEF.md` 新增 `docs/alerts-route-check-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-GRAPHICAL-INDEX` Closed）。
- **架构冻结：** case-id = `IHO-S100-ALERTS-ROUTE-CHECK`；纯 C++17 Qt-free 核心模块 `include/s100/alerts.hpp` + `src/core/alerts.cpp`（CTest `s100_alerts_route_check`）实现 `AlertCatalog-S101.xml` 解析、`DrawingInstruction::alert_reference` 关联、Route Planning 航线走廊（`Indication`）、Route Monitoring 本船 Look-Ahead 缓冲（`Alarm`/`Warning`/`Caution`/`Indication` + `ProhAre`/`NavHazard` 优先级覆盖）、opt-in S-98 Table 3 ZOC 水平精度扩展（`A1=5m/A2=20m/B=50m/C·D·U=500m`）、`viewingGroup` 关闭触发 `*HighlightOffMsg` 及 S-98 §16 多对象并集与 Alert-before-Indication 排序；Qt6 Viewer（CTest `viewer_alerts_route_check`，Windows CI 精确放开 `^viewer_alerts_route_check$`，双平台 MUST NOT SKIP）opt-in 接入 `--alert-mode`/`--route`/`--own-ship`/`--lookahead-min`/`--cross-track-m`/`--alert-zoc-extend`/`--alert-hide-vg`/`--dump-alerts`（非法退码 `2`）与默认折叠 `Ctrl+Shift+A` 右侧 `320 px` Fusion 暗色面板 + `split->setSizes` 排布（Night 亮度 `< 60`，不向工具栏加宽控件，严格 `1280×800`）；截图导出变量 `S100_VIEWER_ALERTS_OUT_DIR`（4 场景对比图）；不改 `catalogues/`、`mm_to_px` 或 `pick.hpp`/`pick.cpp`，既有 77 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（手动更新警报接入 / S-102·S-104 联合 ZOC / WLA Option 3 航线时间联动 / 声光 BAM 串口 / 鼠标拖拽编辑航路点 / Chart 1 & `BLKADJ01` 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 16:45（Asia/Shanghai）— `IHO-S100-ALERTS-ROUTE-CHECK` 正式 Closed + 冻结 `IHO-S100-DISPLAY-CALIBRATION` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `2d2a6b231f7d88835e950eb735860e235335368a`（`IHO-S100-ALERTS-ROUTE-CHECK` 正式 Closed，CI [51287775321](https://github.com/MasterLivens/S100/actions/runs/51287775321) 双绿：Ubuntu 16:38:57 79/79 / Windows 16:39:50 58/58 + 16 viewer tests = 74/74）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-display-calibration/BRIEF.md` 新增 `docs/display-calibration-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-ALERTS-ROUTE-CHECK` Closed）。
- **架构冻结：** case-id = `IHO-S100-DISPLAY-CALIBRATION`；纯 C++17 Qt-free 核心模块 `include/s100/display_calibration.hpp` + `src/core/display_calibration.cpp`（CTest `s100_display_calibration`）实现官方 `ColorProfiles/colorProfile.xml`（Day/Dusk/Night `srgb`+`cie xyL`）只读解析、S-98 §19.6.2 20 格色彩辨识矩阵（`DEPVS`/`DEPDW`/`LANDA`/`NODTA` × `DEPSC`/`NINFO`/`ADINF`/`TRFCD`/`RADLO`/`RESBL`）核验、`BLKADJ01`（`20/12 mm` `BKAJ1`/`BKAJ2`）与 `CHKSYM01`（`5.0 mm` `CHBLK`/`OUTLW`）资产/对比度/DPI 尺寸核验及 PC 修订确定性文本报告；Qt6 Viewer（CTest `viewer_display_calibration`，Windows CI 精确放开 `^viewer_display_calibration$`，双平台 MUST NOT SKIP）opt-in 接入 `--calibration-mode <off|color-test|blkadj|full>` 与 `--dump-calibration`（非法退码 `2`）、20 格与 `BLKADJ01`/`CHKSYM01` 实时调色板绘制，以及默认折叠 `Ctrl+Shift+K` 右侧 `320 px` Fusion 暗色面板 + `split->setSizes` 排布（Night 亮度 `< 60`，不向工具栏加宽控件，严格 `1280×800`）；截图导出变量 `S100_VIEWER_CALIBRATION_OUT_DIR`（4 场景对比图）；不改 `catalogues/`、`mm_to_px`、`pick.*` 或 `sysdb.*`，既有 79 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（S-164 外部 Chart 1 多图幅 Exchange Set / S-57 Dual-Fuel Chart 1 / 硬件 DDC-CI·ICC 校准驱动不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 17:18（Asia/Shanghai）— `IHO-S100-DISPLAY-CALIBRATION` 正式 Closed + 冻结 `IHO-S100-SUPPORT-FILES` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `09b91e7c507d861e0d2033b2cc75363a7b246408`（`IHO-S100-DISPLAY-CALIBRATION` 正式 Closed，CI [51292987102](https://github.com/MasterLivens/S100/actions/runs/51292987102) 双绿：Ubuntu 17:07:40 81/81 / Windows 17:11:09 59/59 + 17 viewer tests = 76/76）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-support-files/BRIEF.md` 新增 `docs/support-files-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-DISPLAY-CALIBRATION` Closed）。
- **架构冻结：** case-id = `IHO-S100-SUPPORT-FILES`；纯 C++17 Qt-free 核心模块 `include/s100/support_files.hpp` + `src/core/support_files.cpp`（CTest `s100_support_files`）实现 `CATALOG.XML` `S100_SupportFileDiscoveryMetadata` 命名空间容错解析、S-98 §21.2 `new`/`replacement`/`deletion` 状态机与跨数据集/要素共享引用计数删除保护（`RetainedInUse`）、要素属性反查（`fileReference`/`pictorialRepresentation`/`textContent`/`supportFile`）、UTF-8 文本安全读取与控制字符清理、`TIFF`/`JPEG2000`/`PNG`/`JPEG` 魔数嗅探及 `PDF/AorUA` 夜视警告与确定性文本报告；Qt6 Viewer（CTest `viewer_support_files`，Windows CI 精确放开 `^viewer_support_files$`，双平台 MUST NOT SKIP）opt-in 接入 `--support-catalog`/`--support-file`/`--dump-support-files`（非法退码 `2`）与默认折叠 `Ctrl+Shift+S` 右侧 `320 px` Fusion 暗色面板 + `split->setSizes` 排布 + S-98 §15.2 Day/Dusk/Night 图像亮度衰减（Night 面板均值亮度 `< 60`，不向工具栏加宽控件，严格 `1280×800`）；截图导出变量 `S100_VIEWER_SUPPORT_FILES_OUT_DIR`（4 场景对比图）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*` 或 `exchange_set.hpp` 既有接口，既有 81 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（Part 18 Language Packs / `VIDEO`·PDF·`XSLT` 执行 / S-57 双燃料支持文件 / 远程下载不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 17:43（Asia/Shanghai）— `IHO-S100-SUPPORT-FILES` 正式 Closed + 冻结 `IHO-S100-TIDAL-STREAM-PANEL` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `f1626a5da8ab2dc0e4c3a5c316e41a5994404529`（`IHO-S100-SUPPORT-FILES` 正式 Closed，CI [51298145802](https://github.com/MasterLivens/S100/actions/runs/51298145802) 双绿：Ubuntu 17:36:00 83/83 / Windows 17:36:24 60/60 + 18 viewer tests = 78/78）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-tidal-stream-panel/BRIEF.md` 新增 `docs/tidal-stream-panel-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-SUPPORT-FILES` Closed）。
- **架构冻结：** case-id = `IHO-S100-TIDAL-STREAM-PANEL`；纯 C++17 Qt-free 核心模块 `include/s100/tidal_stream_panel.hpp` + `src/core/tidal_stream_panel.cpp`（CTest `s100_tidal_stream_panel`）实现 S-101 FC 2.0.0 1-based PAIX `TidalStreamPanelData` → `tidalStreamPanelValues` → `tidalStreamValue`（含嵌套 `orientation`→`orientationValue` 与扁平兼容）只读提取、零外部依赖离线 INI 样本解析、按 `timeRelativeToTide` 升序排列、结构化非法值诊断，以及严格按 S-98 §15.4 Table 6 的多实例独立分表确定性文本报告；Qt6 Viewer（CTest `viewer_tidal_stream_panel`，Windows CI 精确放开 `^viewer_tidal_stream_panel$`，双平台 MUST NOT SKIP）opt-in 接入 `--tidal-stream`/`--tidal-station`/`--dump-tidal-stream`（非法退码 `2`）与默认折叠 `Ctrl+Shift+T` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + S-164 Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_TIDAL_STREAM_OUT_DIR`（4 场景对比图：`ts_default_off.png`、`ts_day_panel.png`、`ts_dusk_panel.png`、`ts_night_panel.png`）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*` 或 `exchange_set.hpp` 既有接口，既有 83 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（调和常数潮流预报计算 / S-104·S-111 网格流场改动 / 远程抓取不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 18:11（Asia/Shanghai）— `IHO-S100-TIDAL-STREAM-PANEL` 正式 Closed + 冻结 `IHO-S100-CATALOGUE-REGISTRY` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `7270fc489aa1796636541242ab1da880e35767a9`（`IHO-S100-TIDAL-STREAM-PANEL` 正式 Closed，CI [51303371547](https://github.com/MasterLivens/S100/actions/runs/51303371547) 双绿：Ubuntu 18:02:18 85/85 / Windows 18:06:30 61/61 + 19 viewer tests = 80/80）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-catalogue-registry/BRIEF.md` 新增 `docs/catalogue-registry-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-TIDAL-STREAM-PANEL` Closed）。
- **架构冻结：** case-id = `IHO-S100-CATALOGUE-REGISTRY`；纯 C++17 Qt-free 核心模块 `include/s100/catalogue_registry.hpp` + `src/core/catalogue_registry.cpp`（CTest `s100_catalogue_registry`）实现 `Edition.Revision.Clarification`（`A.B[.C]`）与 `INT.IHO.S-XXX.A.B[.C]` 解析、UTF-8 BOM/处理指令/多行注释/命名空间容错的轻量只读 XML 头部嗅探（FC `S100_FC_FeatureCatalogue` & PC `portrayalCatalog`/`portrayalCatalogue`）、S-98 §20.2 兼容性判定（同 `A.B` 跨 Clarification 兼容并优选最高 Clarification、缺 FC/PC → `SSE 131`、`A.B` 不兼容 → `SSE 133`）、FC-PC 交叉配对汇总与确定性文本报告；Qt6 Viewer（CTest `viewer_catalogue_registry`，Windows CI 精确放开 `^viewer_catalogue_registry$`，双平台 MUST NOT SKIP）opt-in 接入 `--catalogue-root`/`--check-dataset-spec`/`--dump-catalogues`（非法退码 `2`）与默认折叠 `Ctrl+Shift+C` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_CATALOGUES_OUT_DIR`（4 场景对比图：`cat_default_off.png`、`cat_day_panel.png`、`cat_dusk_panel.png`、`cat_night_panel.png`）；只读扫描 `catalogues/`，不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`exchange_set.hpp`、`feature_catalogue.hpp`、`portrayal_catalogue.hpp`，既有 85 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（在线目录下载/持久化安装、目录验签改动 SSE 129、XSD 在线校验 SSE 128 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 18:49（Asia/Shanghai）— `IHO-S100-CATALOGUE-REGISTRY` 正式 Closed + 冻结 `IHO-S100-CONTEXT-PARAMETERS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `e23f742611d00bd26a6f14dc56d1f38aed0fe9c3`（`IHO-S100-CATALOGUE-REGISTRY` 正式 Closed，CI [51310468103](https://github.com/MasterLivens/S100/actions/runs/51310468103) 双绿：Ubuntu 18:40:28 87/87 / Windows 18:42:48 62/62 + 20 viewer tests = 82/82）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-context-parameters/BRIEF.md` 新增 `docs/context-parameters-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-CATALOGUE-REGISTRY` Closed）。
- **架构冻结：** case-id = `IHO-S100-CONTEXT-PARAMETERS`；纯 C++17 Qt-free 核心模块 `include/s100/context_parameters.hpp` + `src/core/context_parameters.cpp`（CTest `s100_context_parameters`）实现多产品 PC `<context>` 全文件只读解析（兼容 BOM/PI/注释/XML 实体解码，覆盖 S-101 12 项、S-102 4 项、S-111 0 项、S-124 1 项及合成未来 PC）、S-98 §17 `ECDIS-BOUND` vs `MARINER-EXPOSED` 分类、类型校验、`enable` 条件求值、`<validate><regex>` 与 `<validate><xpath>` 跨参数双向一致性校验（保留 PC 原文 `<errorMessage>`）、覆盖/重置/导出接口与确定性文本报告；Qt6 Viewer（CTest `viewer_context_parameters`，Windows CI 精确放开 `^viewer_context_parameters$`，双平台 MUST NOT SKIP）opt-in 接入 `--context-pc-root`/`--set-context-param`/`--dump-context-params`（非法退码 `2`）与默认折叠 `Ctrl+Shift+P` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_CONTEXT_PARAMS_OUT_DIR`（4 场景对比图：`ctx_default_off.png`、`ctx_day_panel.png`、`ctx_dusk_panel.png`、`ctx_night_panel.png`）；只读扫描 `catalogues/`，不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`exchange_set.hpp`、`feature_catalogue.hpp`、`portrayal_catalogue.hpp`、`portrayal_engine.hpp`、`catalogue_registry.hpp`，既有 87 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（实时 Lua portrayal 重绘管线接入、参数持久化写盘、S-57/S-52 遗留参数不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 19:44（Asia/Shanghai）— `IHO-S100-CONTEXT-PARAMETERS` 正式 Closed + 冻结 `IHO-S100-DATASET-OVERLAPS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `83084788228b9dd11bca5d90b4d1dda5c1e28fe3`（`IHO-S100-CONTEXT-PARAMETERS` 正式 Closed，CI [51321216216](https://github.com/MasterLivens/S100/actions/runs/51321216216) 双绿：Ubuntu 19:36:06 89/89 / Windows 19:39:40 63/63 + 21 viewer tests = 84/84）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-dataset-overlaps/BRIEF.md` 新增 `docs/dataset-overlaps-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-CONTEXT-PARAMETERS` Closed）。
- **架构冻结：** case-id = `IHO-S100-DATASET-OVERLAPS`；纯 C++17 Qt-free 核心模块 `include/s100/dataset_overlaps.hpp` + `src/core/dataset_overlaps.cpp`（CTest `s100_dataset_overlaps`）只读复用 `s100::scale_bands` 实现 Annex E 同比例尺波段判定、WGS84 中点纬度米制侵入深度计算、ENC 5 米缓冲带容差（`<= 5.0 m` `BufferAllowed`、`> 5.0 m` 永久 `"overlap"` + 确定性单数据集胜出/抑制）、S-102/S-104 WLA 例外升级永久 `"overlap"` + 单选、非 ENC 按需 `"Overlap in <PRODUCT> data"`、非 ENC 覆盖缝隙/跨产品重叠/跨比例尺免报计数、零外部依赖 INI 场景加载器与确定性文本报告；Qt6 Viewer（CTest `viewer_dataset_overlaps`，Windows CI 精确放开 `^viewer_dataset_overlaps$`，双平台 MUST NOT SKIP）opt-in 接入 `--overlap-spec`/`--dump-overlaps`（非法退码 `2`）与默认折叠 `Ctrl+Shift+O` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_OVERLAPS_OUT_DIR`（4 场景对比图：`ovl_default_off.png`、`ovl_day_panel.png`、`ovl_dusk_panel.png`、`ovl_night_panel.png`）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`dataset_selection.hpp`、`dataset_masks.hpp`、`overscale_nodata.hpp`、`enhanced_safety_contour.hpp`、`water_level_adjustment.hpp`、`catalogue_registry.hpp`、`context_parameters.hpp`，既有 89 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（主海图实时裁剪/遮罩改写、ENC 自动裁剪、S-57 双燃料重叠不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 20:16（Asia/Shanghai）— `IHO-S100-DATASET-OVERLAPS` 正式 Closed + 冻结 `IHO-S100-PROJECTED-DATA` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `ad5b8440952c2baab73c01ea9346f236e9467630`（`IHO-S100-DATASET-OVERLAPS` 正式 Closed，CI [51327282697](https://github.com/MasterLivens/S100/actions/runs/51327282697) 双绿：Ubuntu 20:10:08 91/91 / Windows 20:09:22 64/64 + 22 viewer tests = 86/86）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-projected-data/BRIEF.md` 新增 `docs/projected-data-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-DATASET-OVERLAPS` Closed）。
- **架构冻结：** case-id = `IHO-S100-PROJECTED-DATA`；纯 C++17 零 Qt / 零 PROJ 核心模块 `include/s100/projected_data.hpp` + `src/core/projected_data.cpp`（CTest `s100_projected_data`）实现 WGS 84 椭球常数、EPSG 分类（`4326`、UTM `32601..32660`/`32701..32760`、UPS `5041`/`5042`）与 §6.1.2 产品准入（全部产品允许 `4326`；仅 S-102/S-104 允许 UTM/UPS）、H-1.1 4 阶 Krüger UTM 反算、H-1.2/H-1.3 UPS North/South 反算（精确极点 + $E=2000000$ 统一几何 `atan2` 区分 $0^\circ$ 与 $+180^\circ$）、9 点投影格网→WGS 84 地理包络（含极点覆盖判定）、零外部依赖 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_projected_data`，Windows CI 精确放开 `^viewer_projected_data$`，双平台 MUST NOT SKIP）opt-in 接入 `--projected-spec`/`--dump-projected`（非法退码 `2`）与默认折叠 `Ctrl+Shift+H` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_PROJECTED_OUT_DIR`（4 场景对比图：`prj_default_off.png`、`prj_day_panel.png`、`prj_dusk_panel.png`、`prj_night_panel.png`）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`hdf5_product.*` 及所有已闭环模块，既有 91 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（在线 HDF5 栅格重采样管线改造、PROJ/GDAL 引入、非 WGS 84 七参数转换不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 20:42（Asia/Shanghai）— `IHO-S100-PROJECTED-DATA` 正式 Closed + 冻结 `IHO-S100-DUAL-FUEL` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `1ec80485af56ddd04cd38406f7c326b39cb337f7`（`IHO-S100-PROJECTED-DATA` 正式 Closed，CI [51332736112](https://github.com/MasterLivens/S100/actions/runs/51332736112) 双绿：Ubuntu 20:36:45 93/93 / Windows 20:37:10 65/65 + 23 viewer tests = 88/88）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-dual-fuel/BRIEF.md` 新增 `docs/dual-fuel-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-PROJECTED-DATA` Closed）。
- **架构冻结：** case-id = `IHO-S100-DUAL-FUEL`；纯 C++17 零 Qt 核心模块 `include/s100/dual_fuel.hpp` + `src/core/dual_fuel.cpp`（CTest `s100_dual_fuel`）实现窗口模式判定（`PureS101`/`PureS57`/`MixedDualFuel`）、IMO 通用功能双边启用 vs S-100 专属功能（ESC/WLA/`PreferredLanguage` 等）在 S-57 强制 `Deactivated`、`NationalLanguage` 仅 S-57 生效（§10.2）、非 ENC S-100 叠加层在 S-57 上允许纯展示（`NonInteractingOverlay`）且阻断 ESC/WLA 交互（`BlockedOverS57`）、联合视图组（`SharedS57AndS100` 双边同步 / `S100Only` 在 S-57 隔离）、零外部依赖 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_dual_fuel`，Windows CI 精确放开 `^viewer_dual_fuel$`，双平台 MUST NOT SKIP）opt-in 接入 `--dual-fuel-spec`/`--dump-dual-fuel`（非法退码 `2`）与默认折叠 `Ctrl+Shift+F` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_DUAL_FUEL_OUT_DIR`（4 场景对比图：`df_default_off.png`、`df_day_panel.png`、`df_dusk_panel.png`、`df_night_panel.png`）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`iso8211.*` 及所有已闭环模块，既有 93 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（S-57 二进制 `.000` 解码器、S-52 Presentation Library 渲染引擎、S-101 Lua portrayal 改造不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 21:02（Asia/Shanghai）— `IHO-S100-DUAL-FUEL` 正式 Closed + 冻结 `IHO-S100-LANGUAGE-SELECTION` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `0e0f6aee472786c0a7c95d45b1653f5c51bae82f`（`IHO-S100-DUAL-FUEL` 正式 Closed，CI [51336300056](https://github.com/MasterLivens/S100/actions/runs/51336300056) 双绿：Ubuntu 20:56:06 95/95 / Windows 20:58:43 66/66 + 24 viewer tests = 90/90）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-language-selection/BRIEF.md` 新增 `docs/language-selection-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-DUAL-FUEL` Closed）。
- **架构冻结：** case-id = `IHO-S100-LANGUAGE-SELECTION`；纯 C++17 零 Qt / 零 ICU 核心模块 `include/s100/language_selection.hpp` + `src/core/language_selection.cpp`（CTest `s100_language_selection`）实现 `PreferredLanguage` 有序 ISO 639-2/T 规范化、S-98 §10.2 `featureName`（`name`/`language`/`nameUsage` 1/2/3、标准 `IslandGroup` 算例、`nameUsage=3` 图面屏蔽与 Pick 保留、UTF-8 安全）、`information/text` 偏好匹配与 `eng`/首条回退、`NationalLanguage`（仅 S-57）与 `PreferredLanguage`（仅 S-100）分域隔离、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_language_selection`，Windows CI 精确放开 `^viewer_language_selection$`，双平台 MUST NOT SKIP）opt-in 接入 `--language-spec`/`--preferred-languages`/`--dump-language`（非法退码 `2`）与默认折叠 `Ctrl+Shift+N` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_LANGUAGE_OUT_DIR`（4 场景对比图：`lang_default_off.png`、`lang_day_panel.png`、`lang_dusk_panel.png`、`lang_night_panel.png`）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`host_adapter.*` 及所有已闭环模块，既有 95 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（Lua portrayal 引擎实时文本重绘改造、ICU/第三方本地化库引入不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 21:42（Asia/Shanghai）— `IHO-S100-LANGUAGE-SELECTION` 正式 Closed + 冻结 `IHO-S100-OFFICIAL-PRIORITY` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `3803ddb9843b9d609d7d7b168d06beda5c6c5da7`（`IHO-S100-LANGUAGE-SELECTION` 正式 Closed，CI [51343995232](https://github.com/MasterLivens/S100/actions/runs/51343995232) 双绿：Ubuntu 21:35:22 97/97 / Windows 21:36:52 67/67 + 25 viewer tests = 92/92）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-official-priority/BRIEF.md` 新增 `docs/official-priority-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-LANGUAGE-SELECTION` Closed）。
- **架构冻结：** case-id = `IHO-S100-OFFICIAL-PRIORITY`；纯 C++17 零 Qt / 零外部加密库核心模块 `include/s100/official_priority.hpp` + `src/core/official_priority.cpp`（CTest `s100_official_priority`）实现必填签名与 X.509 `C`/`ST`/`O`/`CN` IHO MRN（`urn:mrn:iho:<alpha>:<int>`）及数据集/`CATALOG.XML` 生产者代码匹配、按资源类型执行 `ST` 角色规则（数据集/支持文件 `DATA_PRODUCER`/`DATA_AGGREGATOR`；S-128 允许加 `AGGREGATOR`；FC/PC 目录仅 `SCHEME_ADMINISTRATOR` 否则拒载）、非官方海图 `CHCRID01` 与 `NonOfficialChartData` vs `ManualUpdate` 溯源区分、`remove_non_official` 一键过滤、海员 `Orange` / 制造商 `Yellow` 附注配色、9 层优先级规范栈 + 倒置检测 + `RadarOverlay`（`order < 0`/`== 0`/`> 0`）与 `radar_priority_override` 临时提权、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_official_priority`，Windows CI 精确放开 `^viewer_official_priority$`，双平台 MUST NOT SKIP）opt-in 接入 `--official-priority-spec`/`--remove-non-official`/`--radar-overlay`/`--dump-official-priority`（非法退码 `2`）与默认折叠 `Ctrl+Shift+I` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_OFFICIAL_PRIORITY_OUT_DIR`（4 场景对比图：`op_default_off.png`、`op_day_panel.png`、`op_dusk_panel.png`、`op_night_panel.png`）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`host_adapter.*`、`security/*`、`draw_order.*`、`update_review.*` 及所有已闭环模块，既有 97 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（底层 X.509 ASN.1/PEM 密码学验签、实时雷达视频渲染、`draw_order.cpp` 渲染循环改写不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-23 22:08（Asia/Shanghai）— `IHO-S100-OFFICIAL-PRIORITY` 正式 Closed + 冻结 `IHO-S100-DATA-LIMITS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `87d73f9fcf1227c1290feb41931e7bb8dfc069c4`（`IHO-S100-OFFICIAL-PRIORITY` 正式 Closed，CI [51349056627](https://github.com/MasterLivens/S100/actions/runs/51349056627) 双绿：Ubuntu 22:00:01 99/99 / Windows 22:04:50 68/68 + 26 viewer tests = 94/94）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-data-limits/BRIEF.md` 新增 `docs/data-limits-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-OFFICIAL-PRIORITY` Closed）。
- **架构冻结：** case-id = `IHO-S100-DATA-LIMITS`；纯 C++17 零 Qt 核心模块 `include/s100/data_limits.hpp` + `src/core/data_limits.cpp`（CTest `s100_data_limits`）实现视口官方 ENC 精确矩形并集覆盖率（`NODATA03`/`NODTA` 填充与涉水 `"No ENC Available"` 永久提示）、非官方 S-101 边界单侧 `NONHODAT` 绕序检查与自动反转规范化（`Clockwise` 斜线齿朝向非官方内侧）+ `"Refer to official chart"` 提示、非 ENC 产品（`S-102`/`S-104`/`S-111`/`S-124`/`S-129` 等）独立 `show_no_data`/`show_non_official_boundary` 开关 + 零碰撞视觉样式标识 + 格网内部 fill-value 豁免 + §12.5.3 全有或全无一致性检查、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_data_limits`，Windows CI 精确放开 `^viewer_data_limits$`，双平台 MUST NOT SKIP）opt-in 接入 `--data-limits-spec`/`--dump-data-limits`（非法退码 `2`）与默认折叠 `Ctrl+Shift+B` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_DATA_LIMITS_OUT_DIR`（4 场景对比图：`dl_default_off.png`、`dl_day_panel.png`、`dl_dusk_panel.png`、`dl_night_panel.png`）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`host_adapter.*`、`overscale_nodata.*`、`graphical_index.*`、`official_priority.*` 及所有已闭环模块，既有 99 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（既有 `overscale_nodata` 渲染循环改写、向 `catalogues/` 写入新 SVG 资产不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-23）。

### 2026-12-24 09:40（Asia/Shanghai）— `IHO-S100-DATA-LIMITS` 正式 Closed + 冻结 `IHO-S100-PICK-GOVERNANCE` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `21428a1176d83f3bcaa5b994c2c652c451bd4e46`（`IHO-S100-DATA-LIMITS` 正式 Closed，CI [51482628318](https://github.com/MasterLivens/S100/actions/runs/51482628318) 双绿：Ubuntu 09:34:04 101/101 / Windows 09:35:32 69/69 + 27 viewer tests = 96/96）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-pick-governance/BRIEF.md` 新增 `docs/pick-governance-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-DATA-LIMITS` Closed）。
- **架构冻结：** case-id = `IHO-S100-PICK-GOVERNANCE`；纯 C++17 零 Qt 核心模块 `include/s100/pick_governance.hpp` + `src/core/pick_governance.cpp`（CTest `s100_pick_governance`）实现无补零数值格式化与单位、枚举名称与语言包译名、严格 `DD-MMM-YYYY`（`JAN`..`DEC`）日期格式化、活动相交绘制指令过滤（开启视图组下的 `"no symbol"` 保留）、FC `Private` 属性过滤（缺省 `Public`）、拾取区空间对象属性与四类关联（`Information`/`Feature`/`Aggregation`/`Composition`）、`interoperabilityIdentifier` 强制合并、最高有效相交绘制优先级排序（未相交或非活动高优先级指令不参与排序）、`show_fc_descriptions` 与 `hover_over_enabled` 开关、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_pick_governance`，Windows CI 精确放开 `^viewer_pick_governance$`，双平台 MUST NOT SKIP）opt-in 接入 `--pick-governance-spec`/`--dump-pick-governance`（非法退码 `2`）与默认折叠 `Ctrl+Shift+Q` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_PICK_GOVERNANCE_OUT_DIR`（4 场景对比图：`pg_default_off.png`、`pg_day_panel.png`、`pg_dusk_panel.png`、`pg_night_panel.png`）；不改 `catalogues/`、全局 `mm_to_px`、`pick.*`、`sysdb.*`、`sysdb_pick_report.*`、`host_adapter.*`、`data_limits.*`、`official_priority.*` 及所有已闭环模块，既有 101 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（既有 `pick.cpp`/`sysdb_pick_report.cpp` 画布点击处理改写、默认画布实时鼠标悬停弹窗不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 10:17（Asia/Shanghai）— `IHO-S100-PICK-GOVERNANCE` 正式 Closed + 冻结 `IHO-S100-WLA-ROUTE` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `c28243e08f350f854e8650d0dd39f4ce9afacd4f`（`IHO-S100-PICK-GOVERNANCE` 正式 Closed，CI [51487391420](https://github.com/MasterLivens/S100/actions/runs/51487391420) 双绿：Ubuntu 10:06:07 103/103 / Windows 10:11:15 70/70 + 28 viewer tests = 98/98）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-wla-route/BRIEF.md` 新增 `docs/wla-route-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-PICK-GOVERNANCE` Closed）。
- **架构冻结：** case-id = `IHO-S100-WLA-ROUTE`；纯 C++17 零 Qt 核心模块 `include/s100/wla_route.hpp` + `src/core/wla_route.cpp`（CTest `s100_wla_route`）实现 S-98 Appendix D-2 WLA Option 3 航线联动水位调整（Planned/Monitored 单视口互斥拒绝、Monitored 计划时刻表偏离 Caution vs `OwnShipAdjusted` 平移、`[ti-tu/2, ti+tu/2]` 半宽 `a` 走廊与相邻 `ti`/`ti+1` 重叠取最浅安全值、`DEPWL` 边界与永久 `WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY` 提示）及 Appendix D-3 S-101 要素水深替代（`valueOfSounding`/`depthRangeMinimumValue`，Point/Curve/Surface 及部分越界 `min` 保护）、高度/净空按 `max(s104_wl)` 安全调整（`height`/`verticalClearanceValue`）+ 高程基准校验（`"Incompatible vertical datums"`）+ Pick 溯源标注 + 图例高程基准合并、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_wla_route`，Windows CI 精确放开 `^viewer_wla_route$`，双平台 MUST NOT SKIP）opt-in 接入 `--wla-route-spec`/`--dump-wla-route`（非法退码 `2`）与默认折叠 `Ctrl+Shift+W` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_WLA_ROUTE_OUT_DIR`（4 场景对比图：`wlar_default_off.png`、`wlar_day_panel.png`、`wlar_dusk_panel.png`、`wlar_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px`、`water_level_adjustment.*`、`enhanced_safety_contour.*`、`pick_governance.*`、`data_limits.*`、`official_priority.*`、`imo_legend.*`、`alerts_route_check.*` 及所有已闭环模块，既有 103 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（画布交互式航路点编辑、实时 AIS 本船接入、既有 `--sysdb` WLA Option 1/2 路径改写不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 11:10（Asia/Shanghai）— `IHO-S100-WLA-ROUTE` 正式 Closed + 冻结 `IHO-S100-CHECK-AREA-EXT` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `a3e7fa774c77810b2a10b6c9f8f526391b1fbe74`（`IHO-S100-WLA-ROUTE` 正式 Closed，CI [51495328122](https://github.com/MasterLivens/S100/actions/runs/51495328122) 双绿：Ubuntu 11:00:50 105/105 / Windows 11:04:18 71/71 + 29 viewer tests = 100/100）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-check-area-extension/BRIEF.md` 新增 `docs/check-area-extension-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-WLA-ROUTE` Closed）。
- **架构冻结：** case-id = `IHO-S100-CHECK-AREA-EXT`；纯 C++17 零 Qt 核心模块 `include/s100/check_area_extension.hpp` + `src/core/check_area_extension.cpp`（CTest `s100_check_area_extension`）实现 S-98 §12.10.6–§12.10.9 航线规划/监控精度开关（关闭时 `0 m`）、S-101 Table 3 默认值（`A1=5/A2=20/B=50/C=D=U=500 m`，含 `100+20=120 m` 标准算例）与显式 `horizontalPositionUncertainty` 覆盖、S-102 `QualityOfBathymetryCoverage` `uncertaintyFixed` 替代与缺失回退 S-101、S-104 水平不确定度叠加（覆盖 S-102 与 S-101 回退双分支）、Fig 10 原始中心线跨区边界精确分段切换与 Fig 9 扩展独有危险归因、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_check_area_extension`，Windows CI 精确放开 `^viewer_check_area_extension$`，双平台 MUST NOT SKIP）opt-in 接入 `--check-area-ext-spec`/`--dump-check-area-ext`（非法退码 `2`）与默认折叠 `Ctrl+Shift+E` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_CHECK_AREA_EXT_OUT_DIR`（4 场景对比图：`cae_default_off.png`、`cae_day_panel.png`、`cae_dusk_panel.png`、`cae_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px`、`alerts.*`、`wla_route.*`、`water_level_adjustment.*`、`enhanced_safety_contour.*`、`pick_governance.*`、`data_limits.*`、`official_priority.*`、`imo_legend.*`、`pick.*`、`sysdb.*` 及所有已闭环模块，既有 105 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（既有 `alerts.cpp` 改写、画布交互式编辑、实时 AIS/GNSS 接入不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 11:35（Asia/Shanghai）— `IHO-S100-CHECK-AREA-EXT` 正式 Closed + 冻结 `IHO-S100-IMPORT-SSE` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `1cfd523199f877ecd49d72bfd16a424643a75d40`（`IHO-S100-CHECK-AREA-EXT` 正式 Closed，CI [51499836298](https://github.com/MasterLivens/S100/actions/runs/51499836298) 双绿：Ubuntu 11:30:13 107/107 / Windows 11:30:25 72/72 + 30 viewer tests = 102/102）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-import-sse/BRIEF.md` 新增 `docs/import-sse-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-CHECK-AREA-EXT` Closed）。
- **架构冻结：** case-id = `IHO-S100-IMPORT-SSE`；纯 C++17 零 Qt / 零外部依赖核心模块 `include/s100/import_sse.hpp` + `src/core/import_sse.cpp`（CTest `s100_import_sse`）实现 S-98 Appendix B Table B-1 全量 31 项 SSE 101–135 注册表（拒绝未定义码 `112/116/119/124`）与消息模板占位符替换，以及 Figures 5–9 五阶段 Exchange Set 安装裁决流（Stage 1 `CATALOG.SIGN`/SA 信任链整包熔断、Stage 2 Permit/时钟/CRC/解密/`<= 30d` `SSE 120` 与 `SSE 125` 保留可看+永久禁航提示、Stage 3 多签名全通过校验、Stage 4 Schema 与 SA 直签目录/版本门禁、Stage 5 非序贯更新 `SSE 123` 与现势性 `SSE 127`/`130`）、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_import_sse`，Windows CI 精确放开 `^viewer_import_sse$`，双平台 MUST NOT SKIP）opt-in 接入 `--import-sse-spec`/`--dump-import-sse`（非法退码 `2`）与默认折叠 `Ctrl+Shift+X` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_IMPORT_SSE_OUT_DIR`（4 场景对比图：`sse_default_off.png`、`sse_day_panel.png`、`sse_dusk_panel.png`、`sse_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px`、`exchange_set.*`、`catalogue_registry.*`、`powerup.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*` 及所有已闭环模块，既有 107 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（OpenSSL/X.509 底层密码学验签改写、`open_cell_series` 改动、交互式证书导入向导不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 12:17（Asia/Shanghai）— `IHO-S100-IMPORT-SSE` 正式 Closed + 冻结 `IHO-S100-COLOUR-TOLERANCE` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `3ed50aefafe46a767157112955dd324e557b4e02`（`IHO-S100-IMPORT-SSE` 正式 Closed，CI [51505302782](https://github.com/MasterLivens/S100/actions/runs/51505302782) 双绿：Ubuntu 12:09:27 109/109 / Windows 12:10:52 73/73 + 31 viewer tests = 104/104）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-colour-tolerance/BRIEF.md` 新增 `docs/colour-tolerance-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-IMPORT-SSE` Closed）。
- **架构冻结：** case-id = `IHO-S100-COLOUR-TOLERANCE`；纯 C++17 零 Qt / 零外部依赖核心模块 `include/s100/colour_tolerance.hpp` + `src/core/colour_tolerance.cpp`（CTest `s100_colour_tolerance`）实现 S-98 §19.3.6 CIE 1976 `xyL -> L*u*v*`（以当前色表最亮白为参考点）、两两显示色差 `ΔE* >= 10`（内建 Table 7 全 4 组对称例外与 `tabular ΔE* < 20` 豁免）、定义 vs 实测色度偏移 `Δ(u*,v*) <= 16`（Integrated）/ `<= 8`（Independent）、亮度公差 `±20%` 与黑色 `<= 0.52 cd/m²`、Night 调色板 `NotApplicableNight` 豁免、S-101 真实 `colorProfile.xml` Day 色表只读自检、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_colour_tolerance`，Windows CI 精确放开 `^viewer_colour_tolerance$`，双平台 MUST NOT SKIP）opt-in 接入 `--colour-tolerance-spec`/`--dump-colour-tolerance`（非法退码 `2`）与默认折叠 **`Ctrl+Shift+V`**（避开已被 Tidal Stream `ts_shortcut` 占用的 `Ctrl+Shift+T`）右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_COLOUR_TOLERANCE_OUT_DIR`（4 场景对比图：`ct_default_off.png`、`ct_day_panel.png`、`ct_dusk_panel.png`、`ct_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`pick.*`、`sysdb.*` 及所有已闭环模块，既有 109 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（真实硬件分光光度计采集、ICC/LUT 写入、既有 `display_calibration.*` 改写不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 12:40（Asia/Shanghai）— `IHO-S100-COLOUR-TOLERANCE` 正式 Closed + 冻结 `IHO-S100-PHYSICAL-DISPLAY` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `23a5234f199d55b8e169236e7f2d25679493ff5f`（`IHO-S100-COLOUR-TOLERANCE` 正式 Closed，CI [51508689366](https://github.com/MasterLivens/S100/actions/runs/51508689366) 双绿：Ubuntu 12:33:10 111/111 / Windows 12:35:03 74/74 + 32 viewer tests = 106/106）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-physical-display/BRIEF.md` 新增 `docs/physical-display-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-COLOUR-TOLERANCE` Closed）。
- **架构冻结：** case-id = `IHO-S100-PHYSICAL-DISPLAY`；纯 C++17 零 Qt / 零外部依赖核心模块 `include/s100/physical_display.hpp` + `src/core/physical_display.cpp`（CTest `s100_physical_display`）实现 S-98 §19.1 & §10.1.2–§10.1.3 有效海图区 `>= 270×270 mm` 与自适应最小分辨率 `L = 864/s`、`nominal_mm × 3.20` 最小符号像素下限与 `CHKSYM01` `5.0 mm` ±1 物理像素公差、缩放尺寸守恒（缩小严禁减小符号与文字）、航线监控 `< 5 s` 重绘门禁与海员突发按需重绘双条件豁免（`PassWithNotice`）、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_physical_display`，Windows CI 精确放开 `^viewer_physical_display$`，双平台 MUST NOT SKIP）opt-in 接入 `--physical-display-spec`/`--dump-physical-display`（非法退码 `2`）与默认折叠 `Ctrl+Shift+D` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_PHYSICAL_DISPLAY_OUT_DIR`（4 场景对比图：`pd_default_off.png`、`pd_day_panel.png`、`pd_dusk_panel.png`、`pd_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px`、`display_calibration.*`、`colour_tolerance.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`pick.*`、`sysdb.*` 及所有已闭环模块，既有 111 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（读取系统 EDID/物理显示器驱动、改造海图渲染管线缩放器、改写 `display_calibration.*` 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 13:11（Asia/Shanghai）— `IHO-S100-PHYSICAL-DISPLAY` 正式 Closed + 冻结 `IHO-S100-MANUAL-UPDATES` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `fb621d56090fd5df117e196fb42d9ff2893b5f5e`（`IHO-S100-PHYSICAL-DISPLAY` 正式 Closed，CI [51513629715](https://github.com/MasterLivens/S100/actions/runs/51513629715) 双绿：Ubuntu 13:04:42 113/113 / Windows 13:06:54 75/75 + 33 viewer tests = 108/108）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-manual-updates/BRIEF.md` 新增 `docs/manual-updates-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-PHYSICAL-DISPLAY` Closed）。
- **架构冻结：** case-id = `IHO-S100-MANUAL-UPDATES`；纯 C++17 零 Qt / 零外部依赖核心模块 `include/s100/manual_update_catalogue.hpp` + `src/core/manual_update_catalogue.cpp`（CTest `s100_manual_updates`）实现 S-98 Appendix A Tables 8–10 全量 14 项最小强制手动更新符号注册表（8 Point + 3 Curve + 3 Surface）及严格几何绑定、Add/Delete/Modify 动作与官方 ENC 不可变保证（`preserves_official_enc = true`）、§12.12.1 强制溯源与 §A.2 属性/点数校验、等效 `Alarm`/`Warning`/`Indication`/`None` 告警引擎与归档生命周期、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_manual_updates`，Windows CI 精确放开 `^viewer_manual_updates$`，双平台 MUST NOT SKIP）opt-in 接入 `--manual-updates-spec`/`--dump-manual-updates`（非法退码 `2`）与默认折叠 `Ctrl+Shift+M` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_MANUAL_UPDATES_OUT_DIR`（4 场景对比图：`mu_default_off.png`、`mu_day_panel.png`、`mu_dusk_panel.png`、`mu_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px`、`update_review.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`pick.*`、`sysdb.*` 及所有已闭环模块，既有 113 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（画布鼠标交互绘图工具、`update_review.*` 既有 API 改写、写回官方 S-101 ENC 文件不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 13:40（Asia/Shanghai）— `IHO-S100-MANUAL-UPDATES` 正式 Closed + 冻结 `IHO-S100-DISPLAY-CONTROLS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `d9897165e0f8ef0f453b093e52af78187092a1f2`（`IHO-S100-MANUAL-UPDATES` 正式 Closed，CI [51517993716](https://github.com/MasterLivens/S100/actions/runs/51517993716) 双绿：Ubuntu 13:36:27 115/115 / Windows 13:35:58 76/76 + 34 viewer tests = 110/110）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-display-controls/BRIEF.md` 新增 `docs/display-controls-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-MANUAL-UPDATES` Closed）。
- **架构冻结：** case-id = `IHO-S100-DISPLAY-CONTROLS`；纯 C++17 零 Qt / 零外部依赖核心模块 `include/s100/display_controls.hpp` + `src/core/display_controls.cpp`（CTest `s100_display_controls`）实现 S-98 §19.3.1–§19.3.5 & §19.6.4 驾驶台 4 类光照 × 3 色表匹配矩阵（含夜间压暗 Day 色表高危拦截 `improper_day_dimming_at_night`）、校准基准位标注与复位基础设施 + 非校准可见性告警（冻结 `PassWithWarning`）+ `reset_to_calibrated`、`BLKADJ01` 调节/切 Night 双强制弹出触发 + 黑电平截止风险 + 3 分支 LCD 调节指引、R/G/B 各 `>= 256` 级亮度步阶能力门禁、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_display_controls`，Windows CI 精确放开 `^viewer_display_controls$`，双平台 MUST NOT SKIP）opt-in 接入 `--display-controls-spec`/`--dump-display-controls`（非法退码 `2`）与默认折叠 `Ctrl+Shift+L` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_DISPLAY_CONTROLS_OUT_DIR`（4 场景对比图：`dc_default_off.png`、`dc_day_panel.png`、`dc_dusk_panel.png`、`dc_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px`、`manual_update_catalogue.*`、`update_review.*`、`physical_display.*`、`colour_tolerance.*`、`display_calibration.*`、`import_sse.*`、`check_area_extension.*`、`wla_route.*`、`alerts.*`、`pick.*`、`sysdb.*` 及所有已闭环模块，既有 115 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（真实硬件 DDC/CI 背光控制、修改系统屏幕亮度、改写 `display_calibration.*` 不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 14:15（Asia/Shanghai）— `IHO-S100-DISPLAY-CONTROLS` 正式 Closed + 冻结 `IHO-S100-DATASET-UPDATING` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `c26a015968295b26c6613bd3e7ea407fe8c76eac`（`IHO-S100-DISPLAY-CONTROLS` 正式 Closed，CI [51522347618](https://github.com/MasterLivens/S100/actions/runs/51522347618) 双绿：Ubuntu 14:06:44 117/117 / Windows 14:09:13 77/77 + 35 viewer tests = 112/112）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-dataset-updating/BRIEF.md` 新增 `docs/dataset-updating-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-DISPLAY-CONTROLS` Closed）。
- **架构冻结：** case-id = `IHO-S100-DATASET-UPDATING`；纯 C++17 零 Qt / 零外部依赖 / 零网络核心模块 `include/s100/dataset_updating.hpp` + `src/core/dataset_updating.cpp`（CTest `s100_dataset_updating`）实现 S-98 §20.4.2.3 4 项必填 Update Log File 与严格按 `(edition_number, update_number)` 判序（同日多更新安全）、§20.4.3.2–§20.4.3.5 Part 15 认证/完整性优先门禁（用户提示可合并但全部异常逐条落日志）、序列连续性与非 SysDB 图幅丢弃、5 项必填 Issuing Authority Summary Report、§20.4.3.1 SECOM 离线服务注册表选择/订阅管理/接收确认、`§20.5` `S100_Purpose` 6 态全生命周期 + 在用图幅失败永久提示 `"Chart information not up to date"` + 取消图幅 `BlockView` / `ViewWithWarning` 标准原文警示、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_dataset_updating`，Windows CI 精确放开 `^viewer_dataset_updating$`，双平台 MUST NOT SKIP）opt-in 接入 `--dataset-updating-spec`/`--dump-dataset-updating`（非法退码 `2`）与默认折叠 `Ctrl+Shift+U` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_DATASET_UPDATING_OUT_DIR`（4 场景对比图：`du_default_off.png`、`du_day_panel.png`、`du_dusk_panel.png`、`du_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 117 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（真实 HTTP/SECOM 网络请求、改写 `sysdb.*`/`exchange_set.*` 底层路径不在本项，不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 14:56（Asia/Shanghai）— `IHO-S100-DATASET-UPDATING` 正式 Closed + 冻结 `IHO-S100-INTEROP-CATALOGUE` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `da0a899c1b26267f075946e36badff8f4f4c9115`（`IHO-S100-DATASET-UPDATING` 正式 Closed，CI [51528761980](https://github.com/MasterLivens/S100/actions/runs/51528761980) 双绿：Ubuntu 14:51:08 119/119 / Windows 14:49:04 78/78 + 36 viewer tests = 114/114，CI #207 MSVC `C1061` 已完全消除）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-interoperability-catalogue/BRIEF.md` 新增 `docs/interoperability-catalogue-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-DATASET-UPDATING` Closed）。
- **架构冻结：** case-id = `IHO-S100-INTEROP-CATALOGUE`；纯 C++17 零 Qt / 零外部依赖核心模块 `include/s100/interoperability_catalogue.hpp` + `src/core/interoperability_catalogue.cpp`（CTest `s100_interoperability_catalogue`）实现 S-100 Part 16 & S-98 §8 / §9.2.2：精确 PDC 产品集合匹配（取 `<= requested_level` 中最高可用层级）与平局裁决（`TieBreakRequired` / `MatchedByTieBreak` / `FallbackPassThrough`）、Level 0 与非目录产品强制直通、Level 1 Display Plane 交错与正/负雷达序（`above_radar`）、Level 2 要素类抑制与条件实例抑制（原语+属性枚举联合匹配）、Level 3/4 跨产品 `HybridFeature` 生成与源要素消费/保留、输出流按 `(plane_order, drawing_priority, feature_id)` 确定性排序、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_interoperability_catalogue`，Windows CI 精确放开 `^viewer_interoperability_catalogue$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--interop-spec`/`--dump-interop`（非法退码 `2`）与默认折叠 `Ctrl+Shift+R` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_INTEROP_OUT_DIR`（4 场景对比图：`ic_default_off.png`、`ic_day_panel.png`、`ic_dusk_panel.png`、`ic_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 119 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 16:18（Asia/Shanghai）— `IHO-S100-INTEROP-CATALOGUE` 正式 Closed + 冻结 `IHO-S100-LANGUAGE-PACKS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `5a75ceba4f867dab423982d6bafd8f6556654d88`（`IHO-S100-INTEROP-CATALOGUE` 正式 Closed，CI [51540990989](https://github.com/MasterLivens/S100/actions/runs/51540990989) 双绿：Ubuntu 16:08:02 121/121 / Windows 16:12:28 79/79 + 37 viewer tests = 116/116）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-language-packs/BRIEF.md` 新增 `docs/language-packs-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-INTEROP-CATALOGUE` Closed）。
- **架构冻结：** case-id = `IHO-S100-LANGUAGE-PACKS`；纯 C++17 零 Qt / 零外部依赖核心模块 `include/s100/language_packs.hpp` + `src/core/language_packs.cpp`（CTest `s100_language_packs`，与既有 S-98 §10.2 `language_selection.*` 完全正交）实现 S-100 Part 18 `S100_LA`：ISO 639-2/T 语言码校验、Exchange Set `(resource_id, language)` 唯一性冲突拦截（`DuplicatePackRejected`）、`ResourceIdentification` 版本断言校验（`ResourceMismatch`）、翻译生命周期状态（`Translated`/`New`/`Modified`/`Deleted`）、唯一 XPath 节点匹配（`PathNotFound`/`AmbiguousPath`）、`original` 源文漂移保护（`OriginalTextDrift`）、空译文回退、覆盖率与按 `(resource_id, path)` 确定性输出、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_language_packs`，Windows CI 精确放开 `^viewer_language_packs$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--langpack-spec`/`--dump-langpack`（非法退码 `2`）与默认折叠 `Ctrl+Shift+G` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_LANGPACK_OUT_DIR`（4 场景对比图：`lp_default_off.png`、`lp_day_panel.png`、`lp_dusk_panel.png`、`lp_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 121 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 16:44（Asia/Shanghai）— `IHO-S100-LANGUAGE-PACKS` 正式 Closed + 冻结 `IHO-S100-ONLINE-EXCHANGE` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `677e209602743d1627d57fa7c286afe0ed29eee1`（`IHO-S100-LANGUAGE-PACKS` 正式 Closed，CI [51545142790](https://github.com/MasterLivens/S100/actions/runs/51545142790) 双绿：Ubuntu 16:33:54 123/123 / Windows 16:38:39 80/80 + 38 viewer tests = 118/118）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-online-data-exchange/BRIEF.md` 新增 `docs/online-data-exchange-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-LANGUAGE-PACKS` Closed）。
- **架构冻结：** case-id = `IHO-S100-ONLINE-EXCHANGE`；纯 C++17 零 Qt / 零网络 / 零外部依赖核心模块 `include/s100/online_data_exchange.hpp` + `src/core/online_data_exchange.cpp`（CTest `s100_online_data_exchange`）实现 S-100 Part 14：`S100_OC` 服务元数据/唯一 `(name, version)`/需求完整性/状态校验、`S100_SV_ServiceIdentification` `operatedDataset` vs `operatesOn` 资源互斥校验、接口/回调告警/参数编码覆写与 multiplicity 校验、`SessionOriented` 4 项最小管理操作（`StartSession`/`KeepAlive`/`GetMetaData`/`EndSession`）、ITU-T X.667 UUID 与 URN 校核、确定性离线会话时间轴仿真与总判（`ServiceInvalid` > `SessionRejected` > `Degraded` > `Pass`）、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_online_data_exchange`，Windows CI 精确放开 `^viewer_online_data_exchange$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--odx-spec`/`--dump-odx`（非法退码 `2`）与默认折叠 `Ctrl+Shift+Y` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_ODX_OUT_DIR`（4 场景对比图：`odx_default_off.png`、`odx_day_panel.png`、`odx_dusk_panel.png`、`odx_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 123 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 17:19（Asia/Shanghai）— `IHO-S100-ONLINE-EXCHANGE` 正式 Closed + 冻结 `IHO-S100-DATA-QUALITY` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `862fe957c2855d94ad168750b0088574ed18d4d9`（`IHO-S100-ONLINE-EXCHANGE` 正式 Closed，CI [51550767454](https://github.com/MasterLivens/S100/actions/runs/51550767454) 双绿：Ubuntu 17:10:05 125/125 / Windows 17:12:55 81/81 + 39 viewer tests = 120/120）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-data-quality/BRIEF.md` 新增 `docs/data-quality-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-ONLINE-EXCHANGE` Closed）。
- **架构冻结：** case-id = `IHO-S100-DATA-QUALITY`；纯 C++17 零 Qt / 零外部依赖核心模块 `include/s100/data_quality.hpp` + `src/core/data_quality.cpp`（CTest `s100_data_quality`）实现 S-100 Part 4c：ISO Lines 78–107 `DQ_DataQuality`/`DQ_Scope`（`report`/`lineage` 二选一必填、`MissingLevelDescription` 告警）、`LI_Lineage`/`LI_ProcessStep`/`LI_Source` 条件规则、全部 15 类 Appendix 4c-C 水文质量子类及 `Consistancy` 拼写别名、`DQ_Result` `[1..2]` 基数校验（`DQ_ConformanceResult` + `DQ_QuantitativeResult` 阈值比较）、§4c-3.1 `InconsistentQualityMeasure` 冲突检测、§4c-3.2 层级链与环路检测、确定性总判优先级（`Invalid` > `NonConformant` > `Warning` > `Conformant`）、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_data_quality`，Windows CI 精确放开 `^viewer_data_quality$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--dq-spec`/`--dump-dq`（非法退码 `2`）与默认折叠 `Ctrl+Shift+J` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_DQ_OUT_DIR`（4 场景对比图：`dq_default_off.png`、`dq_day_panel.png`、`dq_dusk_panel.png`、`dq_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 125 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 17:43（Asia/Shanghai）— `IHO-S100-DATA-QUALITY` 正式 Closed + 冻结 `IHO-S100-CRS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `96fa7fcd81d7aeac31628e0397b0a41f849513af`（`IHO-S100-DATA-QUALITY` 正式 Closed，CI [51555613259](https://github.com/MasterLivens/S100/actions/runs/51555613259) 双绿：Ubuntu 17:37:45 127/127 / Windows 17:38:55 82/82 + 40 viewer tests = 122/122）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-crs/BRIEF.md` 新增 `docs/crs-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-DATA-QUALITY` Closed）。
- **架构冻结：** case-id = `IHO-S100-CRS`；纯 C++17 零 Qt / 零 PROJ / 零外部依赖核心模块 `include/s100/crs.hpp` + `src/core/crs.cpp`（CTest `s100_crs`，与既有 `projected_data.*` 完全正交）实现 S-100 Part 6：4 类 `SC_SingleCRS`（`Geodetic`/`Projected`/`Vertical`/`Image`，严禁 `VerticalCRS` 承载椭球高）、`SC_CompoundCRS` `>= 2` 分量与相互独立性校核、`CS_CoordinateSystem` 维数/轴向/`wrapAround` 范围校核、`CD_Datum` 必填 `scope` 与 `CD_Ellipsoid` `secondParameter` 三选一互斥/`CD_PrimeMeridian` 范围、`CC_ConcatenatedOperation` `2..*` 级联链首尾衔接与 `CC_ParameterValue` Union 五选一互斥、确定性总判优先级（`Invalid` > `Warning` > `Valid`）、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_crs`，Windows CI 精确放开 `^viewer_crs$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--crs-spec`/`--dump-crs`（非法退码 `2`）与默认折叠 `Ctrl+Shift+Z` 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_CRS_OUT_DIR`（4 场景对比图：`crs_default_off.png`、`crs_day_panel.png`、`crs_dusk_panel.png`、`crs_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 127 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 18:12（Asia/Shanghai）— `IHO-S100-CRS` 正式 Closed + 冻结 `IHO-S100-DATA-PROTECTION-PERMITS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `f6a3fa8f87078ec8bccd5a0b90313542711e8d3f`（`IHO-S100-CRS` 正式 Closed，CI [51560500736](https://github.com/MasterLivens/S100/actions/runs/51560500736) 双绿：Ubuntu 18:07:44 129/129 / Windows 18:05:54 83/83 + 41 viewer tests = 124/124）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-data-protection-permits/BRIEF.md` 新增 `docs/data-protection-permits-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-CRS` Closed）。
- **架构冻结：** case-id = `IHO-S100-DATA-PROTECTION-PERMITS`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/data_protection_permits.hpp` + `src/core/data_protection_permits.cpp`（CTest `s100_data_protection_permits`，**绝对不触碰红线目录 `security/`**）实现 S-100 Part 15 §15-6 & §15-7：单块 AES-128（FIPS 向量）、PKCS#7 填充与严格去填充、§15-6.2.4 改进 CBC 加解密（§15-6.2.5 官方向量）、IEEE CRC32、§15-7.3 46 字符 User Permit 编解码（Table 15-4 官方向量）、§15-7.4 多数据服务商 `PERMIT.XML`（`EK`→`DK` 解密、多机桥台 `userpermit` 目标匹配、到期阻断、默认 30 天 `ExpiringSoon` 告警、`.SIGN` 状态审计、`Invalid` > `Blocked` > `Warning` > `Valid`）、零外部依赖 UTF-8 INI 解析与确定性文本报告；Qt6 Viewer（CTest `viewer_data_protection_permits`，Windows CI 精确放开 `^viewer_data_protection_permits$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--permit-spec`/`--dump-permits`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+P`**（`Ctrl+Shift+A..Z` 已满，启用零占用 `Ctrl+Alt+*`）右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_PERMIT_OUT_DIR`（4 场景对比图：`permit_default_off.png`、`permit_day_panel.png`、`permit_dusk_panel.png`、`permit_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 129 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-24 18:43（Asia/Shanghai）— `IHO-S100-DATA-PROTECTION-PERMITS` 正式 Closed + 冻结 `IHO-S100-GML-DATA-FORMAT` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `fe6be7fb17744dbcbb86ab84f6d67b71d51db597`（`IHO-S100-DATA-PROTECTION-PERMITS` 正式 Closed，CI [51565516620](https://github.com/MasterLivens/S100/actions/runs/51565516620) 双绿：Ubuntu 18:36:06 131/131 / Windows 18:36:41 84/84 + 42 viewer tests = 126/126）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-gml-data-format/BRIEF.md` 新增 `docs/gml-data-format-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-DATA-PROTECTION-PERMITS` Closed）。
- **架构冻结：** case-id = `IHO-S100-GML-DATA-FORMAT`；纯 C++17 零 Qt / 零网络 I/O 核心模块 `include/s100/gml_data_format.hpp` + `src/core/gml_data_format.cpp`（CTest `s100_gml_data_format`，可复用树内 `pugixml`，与 `nav_warning.*` 完全正交）实现 S-100 Part 10b：命名空间无关 `Dataset` 根与成员解析、`DatasetIdentificationInformation` 13 项头字段与 Base/Update 编号一致性、`gml:Envelope` CRS 继承与 OGC URI 校验、Inline/By-Reference 几何与 `scaleMinimum`/`scaleMaximum`/`maskReference`、曲线插值与 Compliance Level 1/2 判定、§10b-10.2 不支持 GML 构造拒收、`gml:id` 唯一性与内部 `#id` 引用解析、`xlink:role`/`arcrole` 与 GML 3.3 中间关联类检测、确定性总判（`Invalid` > `Warning` > `Valid`）与文本导出；Qt6 Viewer（CTest `viewer_gml_data_format`，Windows CI 精确放开 `^viewer_gml_data_format$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--gml-dataset`/`--dump-gml`（不可读退码 `2`）与默认折叠 **`Ctrl+Alt+G`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_GML_OUT_DIR`（4 场景对比图：`gml_default_off.png`、`gml_day_panel.png`、`gml_dusk_panel.png`、`gml_night_panel.png`）；不改 `nav_warning.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 131 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权，2026-12-24）。

### 2026-12-29 15:20（Asia/Shanghai）— `IHO-S100-GML-DATA-FORMAT` 正式 Closed + 冻结 `IHO-S100-IMAGERY-GRIDDED-METADATA` 合同（恢复推进，一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `a4acf881f2c1a8ec48639f87fde0ed21be832c75`（`IHO-S100-GML-DATA-FORMAT` 正式 Closed，CI [51570138973](https://github.com/MasterLivens/S100/actions/runs/51570138973) 双绿：Ubuntu 19:02:38 133/133 / Windows 19:09:58 85/85 + 43 viewer tests = 128/128）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-imagery-gridded-metadata/BRIEF.md` 新增 `docs/imagery-gridded-metadata-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-GML-DATA-FORMAT` Closed）。
- **架构冻结：** case-id = `IHO-S100-IMAGERY-GRIDDED-METADATA`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/imagery_gridded_metadata.hpp` + `src/core/imagery_gridded_metadata.cpp`（CTest `s100_imagery_gridded_metadata`，与 `data_quality.*`/`coverage.*`/`hdf5_product.*` 完全正交）实现 S-100 Part 4b（ISO 19115-2）：Table 4b-1 14 项 UML 包前缀注册表、`MI_Metadata` 头、`MI_Georectified`/`MI_GCP` 与 `MI_Georeferenceable`、`MI_CoverageDescription`/`MI_ImageDescription` + `MI_Band` + `MI_RangeElementDescription`、`QE_CoverageResult`/`QE_Usability`（`unsuitable` 冻结为 `Warning`）+ `LE_ProcessStep` 扩展血缘、`MI_AcquisitionInformation` 跨实体引用与重复 ID 校验、确定性总判（`Invalid` > `Warning` > `Valid`）、零外部依赖 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_imagery_gridded_metadata`，Windows CI 精确放开 `^viewer_imagery_gridded_metadata$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--imagery-meta`/`--dump-imagery-meta`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+M`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_IMAGERY_META_OUT_DIR`（4 场景对比图：`im_default_off.png`、`im_day_panel.png`、`im_dusk_panel.png`、`im_night_panel.png`）；不改 `data_quality.*`、`coverage.*`、`hdf5_product.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 133 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 16:08（Asia/Shanghai）— `IHO-S100-IMAGERY-GRIDDED-METADATA` 正式 Closed + 冻结 `IHO-S100-CORE-METADATA` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `d527be5dbd4b3b4897fcbf5c31a97b75266ac84e`（`IHO-S100-IMAGERY-GRIDDED-METADATA` 正式 Closed，CI [52476292093](https://github.com/MasterLivens/S100/actions/runs/52476292093) 双绿：Ubuntu 15:59:22 135/135 / Windows 16:05:22 86/86 + 44 viewer tests = 130/130）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-core-metadata/BRIEF.md` 新增 `docs/core-metadata-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-IMAGERY-GRIDDED-METADATA` Closed）。
- **架构冻结：** case-id = `IHO-S100-CORE-METADATA`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/core_metadata.hpp` + `src/core/core_metadata.cpp`（CTest `s100_core_metadata`，与 `imagery_gridded_metadata.*`/`data_quality.*`/`exchange_set.*` 完全正交）实现 S-100 Part 4a（ISO 19115-1 S-100 Profile）：`S100_Metadata` 必填 `metadataIdentifier`、`resourceScope` 与非 dataset 必填 `resourceScopeName`（Note `i`）、`parentMetadata` 层级一致性、`CI_Responsibility` Note 5（禁仅填 `logo`）与 Note 6（至少一项联系方式）、`MD_DataIdentification` 与地理范围校验（Note `h` 四边完整 + §4a-5.7.3 `PreferBoundingBoxExtent` 冻结为 `Warning`）、`SV_ServiceIdentification` 服务发现与 `tight`/`mixed` 耦合资源校验、S-100 Compliancy Categories 1–4 递增定级与虚报拦截（`CompliancyCategoryOverclaimed`）、确定性总判（`Invalid` > `Warning` > `Valid`）、零外部依赖 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_core_metadata`，Windows CI 精确放开 `^viewer_core_metadata$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--s100-meta`/`--dump-s100-meta`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+A`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_CORE_META_OUT_DIR`（4 场景对比图：`cm_default_off.png`、`cm_day_panel.png`、`cm_dusk_panel.png`、`cm_night_panel.png`）；不改 `imagery_gridded_metadata.*`、`data_quality.*`、`exchange_set.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 135 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 16:39（Asia/Shanghai）— `IHO-S100-CORE-METADATA` 正式 Closed + 冻结 `IHO-S100-SPATIAL-SCHEMA` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `9c9567706b8a2a2f8f35a6395ac1b0ad3f04280c`（`IHO-S100-CORE-METADATA` 正式 Closed，CI [52481193102](https://github.com/MasterLivens/S100/actions/runs/52481193102) 双绿：Ubuntu 16:34:24 137/137 / Windows 16:35:06 87/87 + 45 viewer tests = 132/132）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-spatial-schema/BRIEF.md` 新增 `docs/spatial-schema-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-CORE-METADATA` Closed）。
- **架构冻结：** case-id = `IHO-S100-SPATIAL-SCHEMA`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/spatial_schema.hpp` + `src/core/spatial_schema.cpp`（CTest `s100_spatial_schema`，与全部已闭环模块完全正交）实现 S-100 Part 7（Spatial Schema）：`DirectPosition`/禁用 `GM_PointRef` 与逐点 CRS、`GM_Point`/`GM_MultiPoint`（含 2.5D）/`GM_Curve`/`GM_CompositeCurve`/`GM_Polygon`（禁抽象 `GM_Surface`）、12 种 `S100_GM_CurveInterpolation`、`S100_ArcByCenterPoint`/`S100_CircleByCenterPoint` 半径与角度边界、`S100_GM_SplineCurve`/`S100_GM_PolynomialSpline` 节点严格单调/有理权重/三次样条 `3N+1` 与 `accuracy_critical` 冻结为 `Warning`、Level 1/2a/2b/3a/3b 五级递进拓扑配置校验（起终点引用、无自相交、外顺内逆绕向、洞包含与允许单点切触、相交必共点、禁止重复几何、Level 3b 面互斥与满铺校验、`Invalid` > `Warning` > `Valid`）、零外部依赖 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_spatial_schema`，Windows CI 精确放开 `^viewer_spatial_schema$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--spatial-schema`/`--dump-spatial-schema`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+S`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_SPATIAL_SCHEMA_OUT_DIR`（4 场景对比图：`sp_default_off.png`、`sp_day_panel.png`、`sp_dusk_panel.png`、`sp_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 137 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 17:16（Asia/Shanghai）— `IHO-S100-SPATIAL-SCHEMA` 正式 Closed + 冻结 `IHO-S100-GFM` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `7bddf7b428de694f29b6e3cefa35ecae7f8f1328`（`IHO-S100-SPATIAL-SCHEMA` 正式 Closed，CI [52486757966](https://github.com/MasterLivens/S100/actions/runs/52486757966) 双绿：Ubuntu 17:11:16 139/139 / Windows 17:12:26 88/88 + 46 viewer tests = 134/134）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-gfm/BRIEF.md` 新增 `docs/gfm-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-SPATIAL-SCHEMA` Closed）。
- **架构冻结：** case-id = `IHO-S100-GFM`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/gfm.hpp` + `src/core/gfm.cpp`（CTest `s100_gfm`，与 `feature_catalogue.*`/`spatial_schema.*` 及全部已闭环模块完全正交）实现 S-100 Part 3（GFM & Rules for Application Schema）：应用模式标识、`S100_GF_NamedType` 唯一名/定义/禁抽象实例化、同元类无环单继承、`S100_GF_InformationType` 仅专题属性 `1..*`、无环复合属性、`S100_GF_SpatialAttributeType` 比例尺与 `S100_GF_MaskReference`（+ Ed. 5.2.0 `§3-5.3.5` Note 冻结为 `Warning`）、要素关联与信息关联端类型约束、`§3-6.7` 三类 Codelist 与 Table 3-18 `"other: [something]"` 规范编码、`§3-10`/`§3-10.1` MRN URN ABNF 与 `interoperabilityIdentifier` 共标识校验、确定性总判（`Invalid` > `Warning` > `Valid`）、8 节 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_gfm`，Windows CI 精确放开 `^viewer_gfm$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--gfm-schema`/`--dump-gfm`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+F`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_GFM_OUT_DIR`（4 场景对比图：`gfm_default_off.png`、`gfm_day_panel.png`、`gfm_dusk_panel.png`、`gfm_night_panel.png`）；不改 `feature_catalogue.*`、`spatial_schema.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 139 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 17:46（Asia/Shanghai）— `IHO-S100-GFM` 正式 Closed + 冻结 `IHO-S100-IMAGERY-GRIDDED-DATA` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `e7daeb5a5de6fb3b9542143d7fb1a50cc56686df`（`IHO-S100-GFM` 正式 Closed，CI [52491639756](https://github.com/MasterLivens/S100/actions/runs/52491639756) 双绿：Ubuntu 17:41:48 141/141 / Windows 17:42:24 89/89 + 47 viewer tests = 136/136）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-imagery-gridded-data/BRIEF.md` 新增 `docs/imagery-gridded-data-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-GFM` Closed）。
- **架构冻结：** case-id = `IHO-S100-IMAGERY-GRIDDED-DATA`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/imagery_gridded_data.hpp` + `src/core/imagery_gridded_data.cpp`（CTest `s100_imagery_gridded_data`，与 `coverage.*`/`imagery_gridded_metadata.*`/`gfm.*`/`spatial_schema.*` 及全部已闭环模块完全正交）实现 S-100 Part 8（Imagery and Gridded Data）：`S100_IF_Collection` 集合元数据（`§8-5.3`）、四类空间结构（`PointSet`/`PointCoverage`/`TINCoverage` 含重心坐标插值/`GridCoverage` 含规则格网、四叉树可变像元格网与 `Georectified` 仿射坐标映射）、`§8-7.7` 三组核心枚举与禁用值严格拦截（`start`/`end`、`linear`/`quadratic`/`cubic`/`lostarea`、非 `linear`/`Morton` 格网排序规则）、`§8-6` 单分块方案与唯一 `tileID`、`§8-13` 要素导向影像与 `Appendix 8-A`（8-A-1～8-A-8）一致性摘要、确定性总判（`Invalid` > `Warning` > `Valid`）、7 节 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_imagery_gridded_data`，Windows CI 精确放开 `^viewer_imagery_gridded_data$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--imagery-gridded`/`--dump-imagery-gridded`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+I`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_IMAGERY_GRIDDED_OUT_DIR`（4 场景对比图：`igd_default_off.png`、`igd_day_panel.png`、`igd_dusk_panel.png`、`igd_night_panel.png`）；不改 `coverage.*`、`imagery_gridded_metadata.*`、`gfm.*`、`spatial_schema.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 141 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 18:48（Asia/Shanghai）— `IHO-S100-IMAGERY-GRIDDED-DATA` 正式 Closed + 冻结 `IHO-S100-CONCEPTUAL-SCHEMA` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `30110787a0a571e6bb7a628dc4f07c655045588b`（`IHO-S100-IMAGERY-GRIDDED-DATA` 正式 Closed，CI [52501341353](https://github.com/MasterLivens/S100/actions/runs/52501341353) 双绿：Ubuntu 18:38:08 143/143 / Windows 18:45:10 90/90 + 48 viewer tests = 138/138）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-conceptual-schema/BRIEF.md` 新增 `docs/conceptual-schema-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-IMAGERY-GRIDDED-DATA` Closed）。
- **架构冻结：** case-id = `IHO-S100-CONCEPTUAL-SCHEMA`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/conceptual_schema.hpp` + `src/core/conceptual_schema.cpp`（CTest `s100_conceptual_schema`，与全部已闭环模块完全正交）实现 S-100 Part 1（Conceptual Schema Language）：Table 1-2 全量原始类型（ISO 8601 `Date`/`Time`/`DateTime` 与 `S100_TruncatedDate`）、`§1-4.5.3` 复杂类型（`UnlimitedInteger`/`S100_Multiplicity`/`S100_NumericRange` 8 类区间闭包与 `interval_contains`/`S100_UnitOfMeasure`/`Measure`/`S100_IndeterminateDate`/`S100_TM_Instant`/`Period`）、Table 1-4 `URI`/`URL`/`URN` 与 RFC 8089 `file:` 支持文件映射（`resolve_support_file_uri`）、`§1-4.3`–`§1-4.10` S-100 UML Profile 建模约束（缺类型/`readOnly` 无初值/`ordered` 用于 `0..1`/重名属性/`composition` 上界 `>1`/`<<Codelist>>` 字典缺 URI 均 `Invalid`，多继承/非 public 可见性/操作/N 元关联给 `Warning`）、确定性总判（`Invalid` > `Warning` > `Valid`）、10 节 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_conceptual_schema`，Windows CI 精确放开 `^viewer_conceptual_schema$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--conceptual-schema`/`--dump-conceptual-schema`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+C`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_CONCEPTUAL_SCHEMA_OUT_DIR`（4 场景对比图：`csl_default_off.png`、`csl_day_panel.png`、`csl_dusk_panel.png`、`csl_night_panel.png`）；不改 `catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 143 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 19:39（Asia/Shanghai）— `IHO-S100-CONCEPTUAL-SCHEMA` 正式 Closed + 冻结 `IHO-S100-PRODUCT-SPECIFICATIONS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `16829a655521ca1e9eb61ff7b9dc73b3ba964559`（`IHO-S100-CONCEPTUAL-SCHEMA` 正式 Closed，CI [52509613065](https://github.com/MasterLivens/S100/actions/runs/52509613065) 双绿：Ubuntu 19:32:55 145/145 / Windows 19:35:42 91/91 + 49 viewer tests = 140/140）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-product-specifications/BRIEF.md` 新增 `docs/product-specifications-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-CONCEPTUAL-SCHEMA` Closed）。
- **架构冻结：** case-id = `IHO-S100-PRODUCT-SPECIFICATIONS`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/product_specifications.hpp` + `src/core/product_specifications.cpp`（CTest `s100_product_specifications`，与 `product.hpp` 及全部已闭环模块完全正交）实现 S-100 Part 11（Product Specifications）：`§11-3` 10 项必选 + 3 项可选章节完备性、Table 11-1/11-2 概述与元数据（含 4 级 `S100_CompliancyCategory`）、`§11-5` 多 Scope 唯一性与引用一致性、`§11-6` 产品识别、`§11-7` 要素型/覆盖型内容结构与 CRS 及 `§11-7.4`/Ed. 5.2.0 `Appendix 11-E` 持久对象标识与 `interoperabilityIdentifier`、`§11-8`–`§11-16` 质量 5 要素/DCEG/维护/图示/编码（含 GML `§11-12.1` 约束告警）/交付/元数据/Part 15 签名校验（`Invalid` > `Warning` > `Valid`）、14 节 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_product_specifications`，Windows CI 精确放开 `^viewer_product_specifications$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--product-spec`/`--dump-product-spec`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+D`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_PRODUCT_SPEC_OUT_DIR`（4 场景对比图：`ps_default_off.png`、`ps_day_panel.png`、`ps_dusk_panel.png`、`ps_night_panel.png`）；不改 `product.hpp`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 145 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 20:19（Asia/Shanghai）— `IHO-S100-PRODUCT-SPECIFICATIONS` 正式 Closed + 冻结 `IHO-S100-REGISTER-MANAGEMENT` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `82d994e45dfd1abf94347ee2403b8feb90af0a0c`（`IHO-S100-PRODUCT-SPECIFICATIONS` 正式 Closed，CI [52516393470](https://github.com/MasterLivens/S100/actions/runs/52516393470) 双绿：Ubuntu 20:15:03 147/147 / Windows 20:15:22 92/92 + 50 viewer tests = 142/142）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-register-management/BRIEF.md` 新增 `docs/register-management-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-PRODUCT-SPECIFICATIONS` Closed）。
- **架构冻结：** case-id = `IHO-S100-REGISTER-MANAGEMENT`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/register_management.hpp` + `src/core/register_management.cpp`（CTest `s100_register_management`，与全部已闭环模块完全正交）实现 S-100 Part 2（Management of Registers，ISO 19135:2005 Level 2 Profile）：`§2-8` 全部 9 个 `S100_RE_*` 类型与枚举（6 类 Register、6 态 `ItemStatus`、6 值 `SimilarityToSource`、4 值 `ProposalType`、11 值 `ProposalStatus`）、`camelCase` 4 条硬规则与唯一性、按注册表类型必填 `definition`、`§2-5.7`/`§2-6.1` 提案语义与合法性校验、`§2-7.1` 审批/撤回/申诉三要素、提交机构名录与治理时限（定期报告 `<= 12 个月` 与跨 Register Manager 协调 `<= 14 天` 冻结为 `Warning`；`Invalid` > `Warning` > `Valid`）、5 节 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_register_management`，Windows CI 精确放开 `^viewer_register_management$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--register-spec`/`--dump-register`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+R`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_REGISTER_OUT_DIR`（4 场景对比图：`re_default_off.png`、`re_day_panel.png`、`re_dusk_panel.png`、`re_night_panel.png`）；不改 `product.hpp`、`product_specifications.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 147 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 21:16（Asia/Shanghai）— `IHO-S100-REGISTER-MANAGEMENT` 正式 Closed + 冻结 `IHO-S100-CONCEPT-DATA-DICTIONARY` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `37c8bc584678bab8007b533884fcf1d1b694cad5`（`IHO-S100-REGISTER-MANAGEMENT` 正式 Closed，CI [52525854946](https://github.com/MasterLivens/S100/actions/runs/52525854946) 双绿：Ubuntu 21:12:56 149/149 / Windows 21:12:35 93/93 + 51 viewer tests = 144/144）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-concept-data-dictionary/BRIEF.md` 新增 `docs/concept-data-dictionary-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-REGISTER-MANAGEMENT` Closed）。
- **架构冻结：** case-id = `IHO-S100-CONCEPT-DATA-DICTIONARY`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/concept_data_dictionary.hpp` + `src/core/concept_data_dictionary.cpp`（CTest `s100_concept_data_dictionary`，与 `register_management.*`/`feature_catalogue.*` 及全部已闭环模块完全正交）实现 S-100 Part 2a（Concept & Data Dictionary Registers，ISO 19126 Class 2 Profile）：无状态 `S100_Concept` 与 `S100_CD_Feature`/`Information`/`SimpleAttribute`/`ComplexAttribute`/`AttributeUsage`/`AttributeConstraints`/`EnumeratedValue` + 3 枚举（FeatureUseType 4 值、QuantitySpecification 16 值、AttributeValueType 13 值）、`camelCase` 必填唯一、`§2a-3.4` 单类型唯一注册、`§2a-4.2.7` `S100_CodeList` 异或规则、`§2a-4.2.10` 约束与 `valueType` 一致性、`ComplexAttribute` 无环组合、`EnumeratedValue` 正整数 `numericCode` 唯一性与目标类型校验、`EmptyEnumerationDomain` 与 `SequentialNotApplicable` 两类 `Warning`、`Invalid` > `Warning` > `Valid` 总判、7 节 UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_concept_data_dictionary`，Windows CI 精确放开 `^viewer_concept_data_dictionary$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--concept-dd`/`--dump-concept-dd`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+K`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_CONCEPT_DD_OUT_DIR`（4 场景对比图：`cd_default_off.png`、`cd_day_panel.png`、`cd_dusk_panel.png`、`cd_night_panel.png`）；不改 `register_management.*`、`feature_catalogue.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 149 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-29 22:16（Asia/Shanghai）— `IHO-S100-CONCEPT-DATA-DICTIONARY` 正式 Closed + 冻结 `IHO-S100-PORTRAYAL-REGISTER` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `3319711654853720270d4826927413bb48d7c47b`（`IHO-S100-CONCEPT-DATA-DICTIONARY` 正式 Closed，CI [52535507011](https://github.com/MasterLivens/S100/actions/runs/52535507011) 双绿：Ubuntu 22:03:39 151/151 / Windows 22:11:29 146/146）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-portrayal-register/BRIEF.md` 新增 `docs/portrayal-register-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-CONCEPT-DATA-DICTIONARY` Closed）。
- **架构冻结：** case-id = `IHO-S100-PORTRAYAL-REGISTER`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/portrayal_register.hpp` + `src/core/portrayal_register.cpp`（CTest `s100_portrayal_register`，与 `portrayal_catalogue.*`/`portrayal_engine.*`/`concept_data_dictionary.*`/`register_management.*` 及全部已闭环模块完全正交）实现 S-100 Part 2b（Portrayal Register，ISO 19106 Class 2 Profile）：全部 22 类 `S100_PR_*` 注册项 + 6 组枚举与 Part 9 `ParameterType`、`xmlID` 合法性与全局唯一、视觉项 Schema 子类型与图像类型配对、sRGB/CIE/透明度边界、Font `ttf`、Display/ViewingGroup/ContextParameter 校验、Alert `routeMonitor`/`routePlan` 与英文消息及 Highlight 样式推导、两类冻结 `Warning`（`EcdisColourTokenTooFewPalettes`、`DuplicateDisplayPlaneOrder`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_portrayal_register`，Windows CI 精确放开 `^viewer_portrayal_register$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--portrayal-reg`/`--dump-portrayal-reg`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+B`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_PORTRAYAL_REG_OUT_DIR`（4 场景对比图：`pr_default_off.png`、`pr_day_panel.png`、`pr_dusk_panel.png`、`pr_night_panel.png`）；不改 `portrayal_catalogue.*`、`portrayal_engine.*`、`concept_data_dictionary.*`、`register_management.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 151 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 09:48（Asia/Shanghai）— `IHO-S100-PORTRAYAL-REGISTER` 正式 Closed + 冻结 `IHO-S100-MAINTENANCE-PROCEDURES` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `1e9de50d42cc665037351d99a94b18d53b74ad32`（`IHO-S100-PORTRAYAL-REGISTER` 正式 Closed，CI [52655066439](https://github.com/MasterLivens/S100/actions/runs/52655066439) 双绿：Ubuntu 09:41:43 153/153 / Windows 09:45:12 148/148）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-maintenance-procedures/BRIEF.md` 新增 `docs/maintenance-procedures-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-PORTRAYAL-REGISTER` Closed）。
- **架构冻结：** case-id = `IHO-S100-MAINTENANCE-PROCEDURES`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/maintenance_procedures.hpp` + `src/core/maintenance_procedures.cpp`（CTest `s100_maintenance_procedures`，与 `portrayal_register.*`/`concept_data_dictionary.*`/`register_management.*`/`product_specifications.*` 及全部已闭环模块完全正交）实现 S-100 Part 12（Maintenance Procedures + 规范性 Appendix 12-A Change Proposal Form）：Clarification / Revision / NewEdition 三级分类与严格 `M.m.p` 版本递进（`n.n.n` / `n.n.0` / `n.0.0`）、change list 必填、技术/商业评估、向后兼容性、分级审批与成员国批准、累计修订汇入、防绕过校验（语义变更不得归类 Clarification、新构造须归类 NewEdition、提案级别不得高于发布级别）、Appendix 12-A 提案表必填项、2 类冻结 `Warning`（`SignificantChangeNotEvaluated`、`ProposalVersionMismatch`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_maintenance_procedures`，Windows CI 精确放开 `^viewer_maintenance_procedures$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--maintenance-spec`/`--dump-maintenance`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+V`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_MAINTENANCE_OUT_DIR`（4 场景对比图：`mp_default_off.png`、`mp_day_panel.png`、`mp_dusk_panel.png`、`mp_night_panel.png`）；不改 `portrayal_register.*`、`concept_data_dictionary.*`、`register_management.*`、`product_specifications.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 153 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 10:52（Asia/Shanghai）— `IHO-S100-MAINTENANCE-PROCEDURES` 正式 Closed + 冻结 `IHO-S100-HARMONISED-PORTRAYAL` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `f74804ca51bb7d52b0f3ffe827c0e42cb1baab98`（`IHO-S100-MAINTENANCE-PROCEDURES` 正式 Closed，CI [52663461510](https://github.com/MasterLivens/S100/actions/runs/52663461510) 双绿：Ubuntu 10:44:09 155/155 / Windows 10:48:16 150/150）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s100-harmonised-portrayal/BRIEF.md` 新增 `docs/harmonised-portrayal-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-MAINTENANCE-PROCEDURES` Closed）。
- **架构冻结：** case-id = `IHO-S100-HARMONISED-PORTRAYAL`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/harmonised_portrayal.hpp` + `src/core/harmonised_portrayal.cpp`（CTest `s100_harmonised_portrayal`，与 `interoperability_catalogue.*`/`physical_display.*`/`colour_tolerance.*`/`pick_governance.*`/`alerts.*`/`portrayal_register.*`/`maintenance_procedures.*` 及全部已闭环模块完全正交）实现 S-100 Part 16a（Harmonised Portrayal of S-100 Products）：系统分级与 S-98 色彩映射、Day/Dusk/Night 运行模式完备性、航线监控 Display Base 显著要素防关闭/防遮挡、`ScaleMinMax` 比例尺分母合法性、文本术语冲突检查、Pick Report 全产品可见性与优先级排序、`270×270 mm` / `256` 级 RGB / 夜间黑场控制、6 类冻结 `Warning`（`BridgeNonImoS98Departure`、`ConflictingSharedColourToken`、`NightRedSymbolAmbiguity`、`MissingDeclutterStrategy`、`UncoordinatedNewSymbology`、`UncoordinatedAlertSpec`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_harmonised_portrayal`，Windows CI 精确放开 `^viewer_harmonised_portrayal$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--harmonised-portrayal`/`--dump-harmonised-portrayal`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+H`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_HARMONISED_PORTRAYAL_OUT_DIR`（4 场景对比图：`hp_default_off.png`、`hp_day_panel.png`、`hp_dusk_panel.png`、`hp_night_panel.png`）；不改 `interoperability_catalogue.*`、`physical_display.*`、`colour_tolerance.*`、`pick_governance.*`、`alerts.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 155 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 12:19（Asia/Shanghai）— `IHO-S100-HARMONISED-PORTRAYAL` 正式 Closed + 冻结 `IHO-S164-GEODETIC-ACCURACY` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `f474d73a7c7a313998acea72b6841d3533a91d17`（`IHO-S100-HARMONISED-PORTRAYAL` 正式 Closed，CI [52675522006](https://github.com/MasterLivens/S100/actions/runs/52675522006) 双绿：Ubuntu 12:14:47 157/157 / Windows 12:13:38 152/152；至此 S-100 Ed 5.2.0 全 Part 级覆盖完成）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-geodetic-accuracy/BRIEF.md` 新增 `docs/geodetic-accuracy-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S100-HARMONISED-PORTRAYAL` Closed）。
- **架构冻结：** case-id = `IHO-S164-GEODETIC-ACCURACY`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/geodetic_accuracy.hpp` + `src/core/geodetic_accuracy.cpp`（CTest `s164_geodetic_accuracy`，与 `crs.*`/`spatial_schema.*`/`projected_data.*`/`harmonised_portrayal.*` 及全部已闭环模块完全正交）实现 IHO S-164 §4.6（WGS-84 大地线正/反算 Vincenty 求解器、WGS-84 椭球子午弧长与等量纬度恒向线正/反算、内置官方 `Accuracy1`–`Accuracy8` 9 组参考向量 `<0.5 m`/`<0.01°`、跨日界线/赤道/重合点边界保护、IEC 61174 容差 `max(1%, 30 m)` 与 `1.0°`、2 类冻结 `Warning`：`HighLatitudeRhumbSensitivity`、`NearAntipodalGeodesic`；`Invalid` > `Warning` > `Valid`、UTF-8 INI 解析与文本导出）；Qt6 Viewer（CTest `viewer_geodetic_accuracy`，Windows CI 精确放开 `^viewer_geodetic_accuracy$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--geodetic-accuracy`/`--dump-geodetic-accuracy`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+E`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_GEODETIC_ACCURACY_OUT_DIR`（4 场景对比图：`ga_default_off.png`、`ga_day_panel.png`、`ga_dusk_panel.png`、`ga_night_panel.png`）；不改 `harmonised_portrayal.*`、`crs.*`、`spatial_schema.*`、`projected_data.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 157 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 13:20（Asia/Shanghai）— `IHO-S164-GEODETIC-ACCURACY` 正式 Closed + 冻结 `IHO-S164-INVALID-FEATURES` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `484715ab6a9313e88ecac765d9f8f3a54729f487`（`IHO-S164-GEODETIC-ACCURACY` 正式 Closed，CI [52683415957](https://github.com/MasterLivens/S100/actions/runs/52683415957) 双绿：Ubuntu 13:15:37 159/159 / Windows 13:16:31 154/154）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-invalid-features/BRIEF.md` 新增 `docs/invalid-features-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-GEODETIC-ACCURACY` Closed）。
- **架构冻结：** case-id = `IHO-S164-INVALID-FEATURES`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/invalid_features.hpp` + `src/core/invalid_features.cpp`（CTest `s164_invalid_features`，与 `feature_catalogue.*`/`portrayal_engine.*`/`pick.*`/`pick_governance.*`/`geodetic_accuracy.*` 及全部已闭环模块完全正交）实现 IHO S-164 §3.2 & S-98 C-12.6.2（点/线/面未知要素降级 `SY(QUESMRK1)`、已知要素缺失必选属性 `BasePlusQuesmrk1` + `has no value`、已知要素未知属性完整保留、Pick Report 选中显示/取消清除生命周期、内置 `InvalidFeaturesA` 与 `InvalidFeaturesPickA`–`D` 参考套件、3 类冻结 `Warning`：`UnrecognisedFeatureFallback`、`UnknownAttributePreserved`、`MissingMandatoryAttributeQuesmrk1`；`Invalid` > `Warning` > `Valid`、UTF-8 INI 解析与文本导出）；Qt6 Viewer（CTest `viewer_invalid_features`，Windows CI 精确放开 `^viewer_invalid_features$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--invalid-features`/`--dump-invalid-features`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+Q`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_INVALID_FEATURES_OUT_DIR`（4 场景对比图：`if_default_off.png`、`if_day_panel.png`、`if_dusk_panel.png`、`if_night_panel.png`）；不改 `geodetic_accuracy.*`、`feature_catalogue.*`、`portrayal_engine.*`、`pick.*`、`pick_governance.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 159 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 14:29（Asia/Shanghai）— `IHO-S164-INVALID-FEATURES` 正式 Closed + 冻结 `IHO-S164-LARGEST-SCALE-HAZARDS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `c685f1a9b37b7ecc79e94e14ace54ed7833d092a`（`IHO-S164-INVALID-FEATURES` 正式 Closed，CI [52693126633](https://github.com/MasterLivens/S100/actions/runs/52693126633) 双绿：Ubuntu 14:25:24 161/161 / Windows 14:25:54 156/156，含 `Invoke-CTest` 防假绿校验）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-largest-scale-hazards/BRIEF.md` 新增 `docs/largest-scale-hazards-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-INVALID-FEATURES` Closed）。
- **架构冻结：** case-id = `IHO-S164-LARGEST-SCALE-HAZARDS`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/largest_scale_hazards.hpp` + `src/core/largest_scale_hazards.cpp`（CTest `s164_largest_scale_hazards`，临时文件用 `std::filesystem::temp_directory_path()`，与 `alerts.*`/`dataset_selection.*`/`scale_filter.*`/`wla_route.*`/`invalid_features.*` 及全部已闭环模块完全正交）实现 IHO S-164 §5.2（`NavigationalHazardsLS`）& §5.4（`NavigationalHazardsMonLS`）及 S-98 C-12.9.7：逐点解析覆盖该坐标的最大比例尺可用 ENC、不受当前小比例尺总览视口遮蔽、大比例尺详图取代小比例尺总览旧点、航线规划（WP 航段 + `0.5 NM` 走廊 + `30 m` 安全等深线）与航行监控（本船 COG/SOG 前瞻走廊）双模式、内置 `101AA00OVRVU.000` + `101AA00NAVHZ.000` 参考套件、3 类冻结 `Warning`（`LargestScaleOverridesDisplayCell`、`NoEncCoverageOnSegment`、`UnknownDepthHazard`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_largest_scale_hazards`，Windows CI 通过 `Invoke-CTest` 精确放开 `^viewer_largest_scale_hazards$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--largest-scale-hazards`/`--dump-largest-scale-hazards`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+L`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_LARGEST_SCALE_HAZARDS_OUT_DIR`（4 场景对比图：`ls_default_off.png`、`ls_day_panel.png`、`ls_dusk_panel.png`、`ls_night_panel.png`）；不改 `alerts.*`、`dataset_selection.*`、`scale_filter.*`、`wla_route.*`、`invalid_features.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 161 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 15:21（Asia/Shanghai）— `IHO-S164-LARGEST-SCALE-HAZARDS` 正式 Closed + 冻结 `IHO-S164-POLAR-REGIONS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `bb69edd049905f16a901871bd5be38bafef38ea4`（`IHO-S164-LARGEST-SCALE-HAZARDS` 正式 Closed，CI [52699338965](https://github.com/MasterLivens/S100/actions/runs/52699338965) 双绿：Ubuntu 15:09:25 163/163 / Windows 15:18:07 158/158）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-polar-regions/BRIEF.md` 新增 `docs/polar-regions-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-LARGEST-SCALE-HAZARDS` Closed）。
- **架构冻结：** case-id = `IHO-S164-POLAR-REGIONS`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/polar_regions.hpp` + `src/core/polar_regions.cpp`（CTest `s164_polar_regions`，临时文件用 `std::filesystem::temp_directory_path()`，与 `crs.*`/`projected_data.*`/`overscale_nodata.*`/`geodetic_accuracy.*`/`largest_scale_hazards.*` 及全部已闭环模块完全正交）实现 IHO S-164 §3.11（`PolarData1`/`PolarData2`）与 S-52 §10.1.10.2：WGS-84 椭球 Polar Stereographic 南/北极正反算（`±90°` 无奇异点、往返误差 `<= 0.5 m`）、Mercator `<= 85°` 限制、非极地 ECDIS `>85°` 抑制强制校验、子午线收敛角、极地超比例尺判定、内置 `PolarData1`/`PolarData2` 参考套件、3 类冻结 `Warning`（`PolarBoundaryClipped`、`PolarOverscaleActive`、`ExtremeHighLatitudeConvergence`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_polar_regions`，Windows CI 通过 `Invoke-CTest` 精确放开 `^viewer_polar_regions$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--polar-regions`/`--dump-polar-regions`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+N`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_POLAR_REGIONS_OUT_DIR`（4 场景对比图：`pl_default_off.png`、`pl_day_panel.png`、`pl_dusk_panel.png`、`pl_night_panel.png`）；不改 `crs.*`、`projected_data.*`、`overscale_nodata.*`、`geodetic_accuracy.*`、`largest_scale_hazards.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 163 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 16:15（Asia/Shanghai）— `IHO-S164-POLAR-REGIONS` 正式 Closed + 冻结 `IHO-S164-SPECIAL-CONDITIONS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `3ee618a9bfb403199031a3657384ca4501866d63`（`IHO-S164-POLAR-REGIONS` 正式 Closed，CI [52707092394](https://github.com/MasterLivens/S100/actions/runs/52707092394) 双绿：Ubuntu 16:09:02 165/165 / Windows 16:11:28 160/160）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-special-conditions/BRIEF.md` 新增 `docs/special-conditions-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-POLAR-REGIONS` Closed）。
- **架构冻结：** case-id = `IHO-S164-SPECIAL-CONDITIONS`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/special_conditions.hpp` + `src/core/special_conditions.cpp`（CTest `s164_special_conditions`，临时文件用 `std::filesystem::temp_directory_path()`，与 `largest_scale_hazards.*`/`alerts.*`/`polar_regions.*`/`invalid_features.*`/`wla_route.*` 及全部已闭环模块完全正交）实现 IHO S-164 §6.1–§6.4（`SpecialConditions`/`SpecialConditionsLS`/`SpecialConditionsMon`/`SpecialConditionsMonLS`）与 S-98 C-12.9.7/C-12.9.8：12 类特殊条件区域按类开关筛选、多边形内部/边界相交与 `0.1 NM` 阈值判定、航线规划与航行监控双模式、最大比例尺可用 ENC 权威解析与总览取代、内置 `101AA00OVRVU.000` + `101AA00ARSPC.000` 全 12 类参考套件、3 类冻结 `Warning`（`LargestScaleOverridesDisplayCell`、`SpecialConditionCategoryDisabled`、`NoEncCoverageOnSegment`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_special_conditions`，Windows CI 通过 `Invoke-CTest` 精确放开 `^viewer_special_conditions$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--special-conditions`/`--dump-special-conditions`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+Z`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_SPECIAL_CONDITIONS_OUT_DIR`（4 场景对比图：`sc_default_off.png`、`sc_day_panel.png`、`sc_dusk_panel.png`、`sc_night_panel.png`）；不改 `largest_scale_hazards.*`、`alerts.*`、`polar_regions.*`、`invalid_features.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 165 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 16:43（Asia/Shanghai）— `IHO-S164-SPECIAL-CONDITIONS` 正式 Closed + 冻结 `IHO-S164-SAFETY-CONTOUR-DETECTION` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `1e92322d46b3dacd312efe940a7f38401186b7cc`（`IHO-S164-SPECIAL-CONDITIONS` 正式 Closed，CI [52711938046](https://github.com/MasterLivens/S100/actions/runs/52711938046) 双绿：Ubuntu 16:39:17 167/167 / Windows 16:39:09 162/162）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-safety-contour-detection/BRIEF.md` 新增 `docs/safety-contour-detection-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-SPECIAL-CONDITIONS` Closed）。
- **架构冻结：** case-id = `IHO-S164-SAFETY-CONTOUR-DETECTION`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/safety_contour_detection.hpp` + `src/core/safety_contour_detection.cpp`（CTest `s164_safety_contour_detection`，临时文件用 `std::filesystem::temp_directory_path()`，与 `enhanced_safety_contour.*`/`wla_route.*`/`largest_scale_hazards.*`/`special_conditions.*`/`alerts.*` 及全部已闭环模块完全正交）实现 IHO S-164 §7.1–§7.3（`SafetyContour`/`SafetyContourLS`/`SafetyContourMon`/`SafetyContourMonLS`）与 S-98 C-12.9.7：图幅内精确/次深安全等深线解析（`0/6/11/13/43 m`）、航线规划 `Indication` 与航行监控 `Alarm`、最大比例尺可用 ENC 权威解析与总览取代、内置 `101AA00OVRVU.000`/`101AA00ARSPC.000`/`101AA00SAFCO.000` 参考套件、3 类冻结 `Warning`（`LargestScaleOverridesDisplayCell`、`NoEncCoverageOnSegment`、`SafetyContourValueNotInDataset`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_safety_contour_detection`，Windows CI 通过 `Invoke-CTest` 精确放开 `^viewer_safety_contour_detection$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--safety-contour-detect`/`--dump-safety-contour-detect`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+T`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_SAFETY_CONTOUR_DETECT_OUT_DIR`（4 场景对比图：`scd_default_off.png`、`scd_day_panel.png`、`scd_dusk_panel.png`、`scd_night_panel.png`）；不改 `enhanced_safety_contour.*`、`wla_route.*`、`largest_scale_hazards.*`、`special_conditions.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 167 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 17:15（Asia/Shanghai）— `IHO-S164-SAFETY-CONTOUR-DETECTION` 正式 Closed + 冻结 `IHO-S164-DUAL-FUEL-TESTING` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `c1bc87a0db4aa67dc51b2174e765245d9d659ad2`（`IHO-S164-SAFETY-CONTOUR-DETECTION` 正式 Closed，CI #234 [52715721578](https://github.com/MasterLivens/S100/actions/runs/52715721578) 双绿：Ubuntu 17:04:20 169/169 / Windows 17:11:04 164/164）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-dual-fuel-testing/BRIEF.md` 新增 `docs/dual-fuel-testing-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-SAFETY-CONTOUR-DETECTION` Closed）。
- **架构冻结：** case-id = `IHO-S164-DUAL-FUEL-TESTING`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/dual_fuel_testing.hpp` + `src/core/dual_fuel_testing.cpp`（CTest `s164_dual_fuel_testing`，临时文件用 `std::filesystem::temp_directory_path()`，与 `dual_fuel.*`/`dataset_updating.*`/`safety_contour_detection.*`/`special_conditions.*`/`largest_scale_hazards.*` 及全部已闭环模块完全正交）实现 IHO S-164 §9.3 & §9.6–§9.8（`DualFuelSimple`/`DualFuelSimpleUpdate`/`DualFuelPreference`/跨格式单航线核查）与 S-98 Annex C C.18.1：混合 S-101 + S-57 基图入库（`EDTN`/`UPDN`/`UADT`/`ISDT`）、顺序更新校验（`UpdateSequenceViolation`/`OrphanUpdateViolation`）、同槽位 S-101 默认优先（`SupersededByS101`/`S101PreferenceViolation`）、跨 S-101/S-57 单航线双侧告警（`CrossFormatAlertDropViolation`，已取代 S-57 零重复告警）、内置 `101AA00X0000.000`/`101AA00X01NE.000`/`GB5X01NW.000` 参考套件、3 类冻结 `Warning`（`S57SupersededByS101`、`CrossFormatSeamTransition`、`UnupdatedCellInMixedSet`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_dual_fuel_testing`，Windows CI 通过 `Invoke-CTest` 精确放开 `^viewer_dual_fuel_testing$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--dual-fuel-testing`/`--dump-dual-fuel-testing`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+U`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_DUAL_FUEL_TESTING_OUT_DIR`（4 场景对比图：`df_default_off.png`、`df_day_panel.png`、`df_dusk_panel.png`、`df_night_panel.png`）；不改 `dual_fuel.*`、`dataset_updating.*`、`safety_contour_detection.*`、`special_conditions.*`、`largest_scale_hazards.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 169 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 17:47（Asia/Shanghai）— `IHO-S164-DUAL-FUEL-TESTING` 正式 Closed + 冻结 `IHO-S164-SAFETY-CONTOUR-WLA` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `00541aaa04e95ff532417d530d61e0d614816052`（`IHO-S164-DUAL-FUEL-TESTING` 正式 Closed，CI #235 [52721094642](https://github.com/MasterLivens/S100/actions/runs/52721094642) 双绿：Ubuntu 17:36:52 171/171 / Windows 17:43:18 166/166）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-safety-contour-wla/BRIEF.md` 新增 `docs/safety-contour-wla-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-DUAL-FUEL-TESTING` Closed）。
- **架构冻结：** case-id = `IHO-S164-SAFETY-CONTOUR-WLA`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/safety_contour_wla.hpp` + `src/core/safety_contour_wla.cpp`（CTest `s164_safety_contour_wla`，临时文件用 `std::filesystem::temp_directory_path()`，与 `wla_route.*`/`water_level_adjustment.*`/`enhanced_safety_contour.*`/`safety_contour_detection.*`/`dual_fuel_testing.*` 及全部已闭环模块完全正交）实现 IHO S-164 §7.2.1（`SafetyContourWLA`）与 S-100 Part 9 / S-98 C-12.9.7：三覆盖区分级判定（`S101Only` 离散次深回退、`S101PlusS102Only` 精确 `11.4 m`、`S101PlusS102PlusS104` 时窗内 `s102_depth + water_level`）、`WlaIndicationMissingViolation` 与 `S104TimestampExpiredViolation` 硬性拦截、内置 `11.4 m` / `2022-11-14` 三覆盖区参考套件、3 类冻结 `Warning`（`WlaActivePermanentIndication`、`PartialWlaCoverageFallback`、`NegativeWaterLevelShoaling`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_safety_contour_wla`，Windows CI 通过 `Invoke-CTest` 精确放开 `^viewer_safety_contour_wla$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--safety-contour-wla`/`--dump-safety-contour-wla`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+W`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_SAFETY_CONTOUR_WLA_OUT_DIR`（4 场景对比图：`scw_default_off.png`、`scw_day_panel.png`、`scw_dusk_panel.png`、`scw_night_panel.png`）；不改 `wla_route.*`、`water_level_adjustment.*`、`enhanced_safety_contour.*`、`safety_contour_detection.*`、`dual_fuel_testing.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 171 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 18:13（Asia/Shanghai）— `IHO-S164-SAFETY-CONTOUR-WLA` 正式 Closed + 冻结 `IHO-S164-MARINER-SELECTIONS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `e0fb93ef0bb31d799d816da6103b64bd08634d2e`（`IHO-S164-SAFETY-CONTOUR-WLA` 正式 Closed，CI #236 [52725609149](https://github.com/MasterLivens/S100/actions/runs/52725609149) 双绿：Ubuntu 18:07:20 173/173 / Windows 18:09:45 168/168）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-mariner-selections/BRIEF.md` 新增 `docs/mariner-selections-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-SAFETY-CONTOUR-WLA` Closed）。
- **架构冻结：** case-id = `IHO-S164-MARINER-SELECTIONS`；纯 C++17 零 Qt / 零外部与网络依赖核心模块 `include/s100/mariner_selections.hpp` + `src/core/mariner_selections.cpp`（CTest `s164_mariner_selections`，临时文件用 `std::filesystem::temp_directory_path()`，与 `viewing_group_filter.*`/`portrayal_engine.*`/`invalid_features.*` 及全部已闭环模块完全正交，不改符号/线型绘制）实现 IHO S-164 §3.3.1 & §3.3.2（`SimplifiedSymbolsFalse`/`SimplifiedSymbolsTrue`/`PlainBoundaries`/`Symbolisedboundaries`）与 S-98 C-7.2.3 / C-7.2.5：简化点符号与普通/符号化边界两项开关完全正交解析、`InvalidBoundaryStyle`/`SelectionModeMismatch` 硬性拦截、内置 4 用例参考套件（`101AA00X0001.000`、`Other` / `10 m` / `10 m`）、3 类冻结 `Warning`（`SimplifiedPointsActive`、`PlainBoundariesActive`、`TextGroupsAllSelected`；`Invalid` > `Warning` > `Valid`）、UTF-8 INI 解析与文本导出；Qt6 Viewer（CTest `viewer_mariner_selections`，Windows CI 通过 `Invoke-CTest` 精确放开 `^viewer_mariner_selections$`，双平台 MUST NOT SKIP）opt-in 接入扁平 `if (...) { ... continue; }` CLI `--mariner-selections`/`--dump-mariner-selections`（非法退码 `2`）与默认折叠 **`Ctrl+Alt+J`** 右侧 `<= 320 px` Fusion 暗色面板 + `split->setSizes` 即时/延后排布 + Day/Dusk/Night 亮度分级（`dusk < day - 20`、`night < dusk`、`night < 60`，顶栏零增宽，严格 `1280×800`）；截图导出变量 `S100_VIEWER_MARINER_SELECTIONS_OUT_DIR`（4 场景对比图：`ms_default_off.png`、`ms_day_panel.png`、`ms_dusk_panel.png`、`ms_night_panel.png`）；不改 `portrayal_engine.*`、`viewing_group_filter.*`、`catalogues/`、`security/`、全局 `mm_to_px` 及所有已闭环模块，既有 173 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现「合同+代码+测试」→ Tester 一次审核 + 干净 Release 全量 CTest + 4 场景对比截图 + `APPROVE_PUSH` → Eng 一次性推送 `main` → Tester 核验双平台 CI 全绿即在本群宣告 Closed。
- **未决选择：** 再下一项 TBD（不提前起 case-id）。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 18:49（Asia/Shanghai）— `IHO-S164-MARINER-SELECTIONS` 正式 Closed + 冻结 `IHO-S164-SAFETY-CONTOUR-DISPLAY` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `98904fa2dcbf4e63ebf64b27bbf2ef916e16714a`（`IHO-S164-MARINER-SELECTIONS` 正式 Closed，CI #237 [52730774801](https://github.com/MasterLivens/S100/actions/runs/52730774801) 双绿：Ubuntu 18:38:10 175/175 / Windows 18:45:38 170/170）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-safety-contour-display/BRIEF.md` 新增 `docs/safety-contour-display-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-MARINER-SELECTIONS` Closed）。
- **架构冻结：** case-id = `IHO-S164-SAFETY-CONTOUR-DISPLAY`；纯 C++17 只读核心 `include/s100/safety_contour_display.hpp` + `src/core/safety_contour_display.cpp`（CTest `s164_safety_contour_display`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §3.3.4 / S-98 C-7.2.5：出厂默认 `30 m`、精确或次深显示安全等深线（`15 m` 仅 `101AA00X01SE.000` 为 `15 m`，其余 `20 m`）、不安全水域孤立危险物、四色水深浅/深对（`5 m` → `2/10 m`，`10 m` → `5/20 m`）；冻结 `Warning`：`DefaultSafetyContour30m`、`NextDeeperContourSelected`、`IsolatedDangerInUnsafeWater`。Viewer CTest `viewer_safety_contour_display`，快捷键 **`Ctrl+Alt+O`**，CLI `--safety-contour-display` / `--dump-safety-contour-display`，截图 `sd_*.png`，环境变量 `S100_VIEWER_SAFETY_CONTOUR_DISPLAY_OUT_DIR`。不改绘制与已闭环安全等深线模块，既有 175 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 19:24（Asia/Shanghai）— `IHO-S164-SAFETY-CONTOUR-DISPLAY` 正式 Closed + 冻结 `IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `65f8bd24f34f2378a256276f8b2cff7b51ff4558`（`IHO-S164-SAFETY-CONTOUR-DISPLAY` 正式 Closed，CI #238 [52736153700](https://github.com/MasterLivens/S100/actions/runs/52736153700) 双绿：Ubuntu 19:15:57 177/177 / Windows 19:19:52 172/172）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-safety-depth-shallow-labels/BRIEF.md` 新增 `docs/safety-depth-shallow-labels-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-SAFETY-CONTOUR-DISPLAY` Closed）。
- **架构冻结：** case-id = `IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS`；纯 C++17 只读核心 `include/s100/safety_depth_shallow_labels.hpp` + `src/core/safety_depth_shallow_labels.cpp`（CTest `s164_safety_depth_shallow_labels`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §3.4.2–§3.4.4（`SafetyDepth`/`ShallowPattern`/`ContourLabels`）与 S-98 C-12.9.5 / C-9.5.4：测深点 `< safety_depth_m` 强调（4 组规范配置含 `12 m > 10 m`）、不安全水域菱形浅水纹（`max_depth_m <= safety_contour_m`）、`contour_labels` 与 `other_depth_contours` 双开关标注、内置 6 场景套件；冻结 `Warning`：`SafetyDepthExceedsSafetyContour`、`ShallowPatternActive`、`SpotSoundingsHidden`。Viewer CTest `viewer_safety_depth_shallow_labels`，快捷键 **`Ctrl+Alt+X`**，CLI `--safety-depth-labels` / `--dump-safety-depth-labels`，截图 `sdl_*.png`，环境变量 `S100_VIEWER_SAFETY_DEPTH_LABELS_OUT_DIR`。不改绘制与已闭环安全等深线模块，既有 177 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 20:31（Asia/Shanghai）— `IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS` 正式 Closed + 冻结 `IHO-S164-SCALE-NAV-PURPOSE` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `685e7d8eb5d4f7cbc13307899ed32e4d2fb1cada`（`IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS` 正式 Closed，CI [52747423352](https://github.com/MasterLivens/S100/actions/runs/52747423352) 双绿：Ubuntu 20:26:40 179/179 / Windows 20:23:25 174/174，MSVC `/bigobj` 已生效）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-scale-nav-purpose/BRIEF.md` 新增 `docs/scale-nav-purpose-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-SAFETY-DEPTH-SHALLOW-LABELS` Closed）。
- **架构冻结：** case-id = `IHO-S164-SCALE-NAV-PURPOSE`；纯 C++17 只读核心 `include/s100/scale_nav_purpose.hpp` + `src/core/scale_nav_purpose.cpp`（CTest `s164_scale_nav_purpose`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §3.9（§3.9.1/§3.9.2/§3.9.3/§3.9.4/§3.9.7）与 S-98 C-12.1.2/3/5、C-12.8、C-21.2：超比例尺因子（`1.3`/`2.6`）与 `AP(OVERSC01)`、更大比例尺可用提示、`LS(SOLD,1,CHGRD)`/`LC(SCLBDY51)` 比例尺边界线、小比例尺补齐、同比例尺重叠单图显示 + 常驻 `"overlap"` 提示、`ScaleMinimum`（`119k`/`179,999`）过滤与开关覆写；冻结 `Warning`：`OverscaleActive`、`SameScaleOverlapPresent`、`ScaleMinimumDisabled`。Viewer CTest `viewer_scale_nav_purpose`，快捷键 **`Ctrl+Alt+Y`**（`Ctrl+Alt+A..Z` 最后一枚空闲字母键），CLI `--scale-nav-purpose` / `--dump-scale-nav-purpose`，截图 `snp_*.png`，环境变量 `S100_VIEWER_SCALE_NAV_PURPOSE_OUT_DIR`。不改 `overscale_nodata.*`、绘制与全部已闭环模块，既有 179 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 21:11（Asia/Shanghai）— `IHO-S164-SCALE-NAV-PURPOSE` 正式 Closed + 冻结 `IHO-S164-WLA-DISPLAY-OPERATION` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `0f5fa040bb24232a120cbbe78de5f79071261c59`（`IHO-S164-SCALE-NAV-PURPOSE` 正式 Closed，CI [52754303687](https://github.com/MasterLivens/S100/actions/runs/52754303687) 双绿：Ubuntu 21:05:28 181/181 / Windows 21:07:13 176/176）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-wla-display-operation/BRIEF.md` 新增 `docs/wla-display-operation-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-SCALE-NAV-PURPOSE` Closed）。
- **架构冻结：** case-id = `IHO-S164-WLA-DISPLAY-OPERATION`；纯 C++17 只读核心 `include/s100/wla_display_operation.hpp` + `src/core/wla_display_operation.cpp`（CTest `s164_wla_display_operation`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §3.10（§3.10.1–§3.10.6）与 S-98 C-4.2.1/2/6/7、C-4.3.2：WLA 常驻提示/边界/图例垂直基准、水深（`raw + wl`）与净空（`raw - wl`）校正及 Pick Report 来源、时间窗保守最低水位、垂直基准不兼容拒收（`104/102/111` NW 拒收、`102` SE 放行）、WLA 航线规划低潮告警/高潮通过；冻结 `Warning`：`WlaActivePermanentNotice`、`IncompatibleDatasetsRejected`、`RouteShoalUnderWla`。Viewer CTest `viewer_wla_display_operation`，快捷键 **`Ctrl+Alt+1`**（`Ctrl+Alt+0..9` 首位空闲键），CLI `--wla-display-operation` / `--dump-wla-display-operation`，截图 `wdo_*.png`，环境变量 `S100_VIEWER_WLA_DISPLAY_OP_OUT_DIR`。不改 `safety_contour_wla.*`、`wla_route.*`、`water_level_adjustment.*`、绘制与全部已闭环模块，既有 181 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 21:49（Asia/Shanghai）— `IHO-S164-WLA-DISPLAY-OPERATION` 正式 Closed + 冻结 `IHO-S164-MODE-ORIENTATION-BARS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `86e8df5e91e94eba7d6860deaeb8343c877174f5`（`IHO-S164-WLA-DISPLAY-OPERATION` 正式 Closed，CI #242 [52759849119](https://github.com/MasterLivens/S100/actions/runs/52759849119) 双绿：Ubuntu 21:43:36 183/183 / Windows 21:45:52 178/178）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-mode-orientation-bars/BRIEF.md` 新增 `docs/mode-orientation-bars-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-WLA-DISPLAY-OPERATION` Closed）。
- **架构冻结：** case-id = `IHO-S164-MODE-ORIENTATION-BARS`；纯 C++17 只读核心 `include/s100/mode_orientation_bars.hpp` + `src/core/mode_orientation_bars.cpp`（CTest `s164_mode_orientation_bars`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §4.1–§4.3 与 S-98 C-4.2/C-9.4/C-10.4/C-12.9.1/C-12.9.2：左上角不重叠且重对齐真北的指北针、真运动自动重绘与手动调整、无 ENC 提示、非北向上 `0–20 deg/s` 下 `<= 2.0 Hz` 重定向频率与可读性、`1:80,000` 比例尺条/纬度条切换及 `2.0–4.0 mm` 左边距；冻结 `Warning`：`NoEncCoverageWarning`、`NonNorthUpPresentationActive`、`ScaleThresholdBoundary80k`。Viewer CTest `viewer_mode_orientation_bars`，快捷键 **`Ctrl+Alt+2`**，CLI `--mode-orientation-bars` / `--dump-mode-orientation-bars`，截图 `mob_*.png`，环境变量 `S100_VIEWER_MODE_ORIENTATION_BARS_OUT_DIR`。不改 `mm_to_px`、绘制与全部已闭环模块，既有 183 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-30 22:18（Asia/Shanghai）— `IHO-S164-MODE-ORIENTATION-BARS` 正式 Closed + 冻结 `IHO-S164-SYMBOLS-REDRAW-LEGEND` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `49c0a344a627222455cccd0928fd540e7ddc2eac`（`IHO-S164-MODE-ORIENTATION-BARS` 正式 Closed，CI #243 [52764944335](https://github.com/MasterLivens/S100/actions/runs/52764944335) 双绿：Ubuntu 22:09:51 185/185 / Windows 22:14:23 180/180）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-symbols-redraw-legend/BRIEF.md` 新增 `docs/symbols-redraw-legend-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-MODE-ORIENTATION-BARS` Closed）。
- **架构冻结：** case-id = `IHO-S164-SYMBOLS-REDRAW-LEGEND`；纯 C++17 只读核心 `include/s100/symbols_redraw_legend.hpp` + `src/core/symbols_redraw_legend.cpp`（CTest `s164_symbols_redraw_legend`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §4.7–§4.8 与 S-98 C-20.1 / S-52：表现库最小符号尺寸、`CHKSYM01` `[5.0, 5.5] mm` 与 `>= 16 px`、大写文字 `>= 3.5 mm / 1 m` 视距、常规 `< 5.0 s` 与密集区提示保留兜底重绘、米制单位与数据集级图例完备性（`WGS 84`、双值安全等深线、`MAGVAR`、`ISDT`/`UPDN`）；冻结 `Warning`：`SlowRedrawUserInformed`、`SafetyContourBothQuoted`、`NonBathymetricQualityAbsent`。Viewer CTest `viewer_symbols_redraw_legend`，快捷键 **`Ctrl+Alt+3`**，CLI `--symbols-redraw-legend` / `--dump-symbols-redraw-legend`，截图 `srl_*.png`，环境变量 `S100_VIEWER_SYMBOLS_REDRAW_LEGEND_OUT_DIR`。不改 `mm_to_px`、绘制与全部已闭环模块，既有 185 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 09:50（Asia/Shanghai）— `IHO-S164-SYMBOLS-REDRAW-LEGEND` 正式 Closed + 冻结 `IHO-S164-FEATURE-INFO-PICK` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `82d685cc2321f83f403e855b5ae6a8c5d5d36cb1`（`IHO-S164-SYMBOLS-REDRAW-LEGEND` 正式 Closed，CI #244 [52879007850](https://github.com/MasterLivens/S100/actions/runs/52879007850) 双绿：Ubuntu 09:45:56 187/187 / Windows 09:44:06 182/182）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-feature-info-pick/BRIEF.md` 新增 `docs/feature-info-pick-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-SYMBOLS-REDRAW-LEGEND` Closed）。
- **架构冻结：** case-id = `IHO-S164-FEATURE-INFO-PICK`；纯 C++17 只读核心 `include/s100/feature_info_pick.hpp` + `src/core/feature_info_pick.cpp`（CTest `s164_feature_info_pick`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §4.4（`FeatureInformation1`–`4`）与 S-98 C-9.1.4 / S-52 10.8.5：完整 S-100 要素与属性名、枚举名称（禁原码）、禁止数值末尾补零、强制计量单位、仅返回已启用图层要素（含无图形元要素 `M_SREL`）、空间精度与要素关联、关闭清屏、通俗符号说明、`drawing_priority` 降序 + `Point → Curve → Surface` 确定性排序、用户自定义 Pick 过滤参数与可选悬停资格门控；冻结 `Warning`：`MetaFeatureWithoutVisualSymbol`、`EqualPriorityGeometricTieBreak`、`HoverOverDisabled`。Viewer CTest `viewer_feature_info_pick`，快捷键 **`Ctrl+Alt+4`**，CLI `--feature-info-pick` / `--dump-feature-info-pick`，截图 `fip_*.png`，环境变量 `S100_VIEWER_FEATURE_INFO_PICK_OUT_DIR`。不改 `pick_report.*`、`pick.*`、`mm_to_px`、绘制与全部已闭环模块，既有 187 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 10:42（Asia/Shanghai）— `IHO-S164-FEATURE-INFO-PICK` 正式 Closed + 冻结 `IHO-S164-RADAR-OVERLAY-CHART1` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `04539642ff6f3c02ffb4aba798c68f2c566a1502`（`IHO-S164-FEATURE-INFO-PICK` 正式 Closed，CI #245 [52885311868](https://github.com/MasterLivens/S100/actions/runs/52885311868) 双绿：Ubuntu 10:31:07 189/189 / Windows 10:38:39 184/184）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-radar-overlay-chart1/BRIEF.md` 新增 `docs/radar-overlay-chart1-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-FEATURE-INFO-PICK` Closed）。
- **架构冻结：** case-id = `IHO-S164-RADAR-OVERLAY-CHART1`（收官 S-164 第 4 章 §4.1–§4.9 100% 覆盖）；纯 C++17 只读核心 `include/s100/radar_overlay_chart1.hpp` + `src/core/radar_overlay_chart1.cpp`（CTest `s164_radar_overlay_chart1`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §4.5（`RadarOverlay`）与 §4.9.1（`ChartOne`/`ChartOne2`）：Day/Dusk 与高噪声雷达回波下 `OverRadar`/`UnderRadar` 层级顺序（含雷达跟踪目标与 AIS）、ECDIS Chart 1 基线参数（`10/5/30/8 m`、`Other`、全文字组、符号化边界、四色水深、等深线标注、Unknown）、编图比例尺（`#1` `1:60,000`、其余 `1:14,000`）、分图覆写（`#11`/`#13` Simplified Point Symbols、`#6` Accuracy）及 `>= 3` 个符号光标查询返回非空表现库说明；冻结 `Warning`：`RadarOverlayDisabled`、`HighRadarEchoNoiseScenario`、`ChartOnePlotOverrideActive`。Viewer CTest `viewer_radar_overlay_chart1`，快捷键 **`Ctrl+Alt+5`**，CLI `--radar-overlay-chart1` / `--dump-radar-overlay-chart1`，截图 `roc_*.png`，环境变量 `S100_VIEWER_RADAR_OVERLAY_CHART1_OUT_DIR`。不改 `mm_to_px`、绘制与全部已闭环模块，既有 189 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 11:14（Asia/Shanghai）— `IHO-S164-RADAR-OVERLAY-CHART1` 正式 Closed + 冻结 `IHO-S164-NAV-HAZARDS-BASIC` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `9dd0416b827c54ab789c9845c607a7c556ff24a8`（`IHO-S164-RADAR-OVERLAY-CHART1` 正式 Closed，CI #246 [52889776342](https://github.com/MasterLivens/S100/actions/runs/52889776342) 双绿：Ubuntu 11:05:54 191/191 / Windows 11:10:13 186/186；S-164 第 4 章 100% 闭环）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-nav-hazards-basic/BRIEF.md` 新增 `docs/nav-hazards-basic-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-RADAR-OVERLAY-CHART1` Closed）。
- **架构冻结：** case-id = `IHO-S164-NAV-HAZARDS-BASIC`（与已闭环 §5.2/§5.4 共同达成 S-164 第 5 章 §5.1–§5.4 100% 覆盖）；纯 C++17 只读核心 `include/s100/nav_hazards_basic.hpp` + `src/core/nav_hazards_basic.cpp`（CTest `s164_nav_hazards_basic`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §5.1（`NavigationalHazards`）与 §5.3（`NavigationalHazardsMon`）：`101AA00NAVHZ.000`（`0.1 NM`）航线规划与监控前瞻走廊危险物判定（水深相关 `depth <= safety_contour` / 未知水深保守告警 + 恒定危险物）、15 档安全等深线扫频（`0..51 m`）单调不减校验与方案 1/2 展示规则；冻结 `Warning`：`UnknownDepthConservativeHazard`、`Alternative2UnsafeWaterHighlight`、`ZeroSafetyContourBaseline`。Viewer CTest `viewer_nav_hazards_basic`，快捷键 **`Ctrl+Alt+6`**，CLI `--nav-hazards-basic` / `--dump-nav-hazards-basic`，截图 `nhb_*.png`，环境变量 `S100_VIEWER_NAV_HAZARDS_BASIC_OUT_DIR`。不改 `largest_scale_hazards.*`、`alerts_route_check.*`、`mm_to_px`、绘制与全部已闭环模块，既有 191 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 12:13（Asia/Shanghai）— `IHO-S164-NAV-HAZARDS-BASIC` 正式 Closed + 冻结 `IHO-S164-INTEROP-PORTRAYAL` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `bb33bb4d7a8baf683961e66bb80f8e19c0f5a837`（`IHO-S164-NAV-HAZARDS-BASIC` 正式 Closed，CI #247 [52897107716](https://github.com/MasterLivens/S100/actions/runs/52897107716) 双绿：Ubuntu 12:05:52 193/193 / Windows 12:09:31 188/188；S-164 第 4、5、6、7 章 100% 闭环）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-interoperability-catalogue/BRIEF.md` 新增 `docs/interop-portrayal-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-NAV-HAZARDS-BASIC` Closed）。
- **架构冻结：** case-id = `IHO-S164-INTEROP-PORTRAYAL`；纯 C++17 只读核心 `include/s100/interop_portrayal.hpp` + `src/core/interop_portrayal.cpp`（CTest `s164_interop_portrayal`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `interoperability_catalogue.*`、`harmonised_portrayal.*` 完全正交）实现 S-164 §3.7（§3.7.1–§3.7.3）：损坏互操作目录拒装并向用户报错且保留既有有效目录、更新目录 `version`/`YYYYMMDD` 生效与 L1↔L2/抑制集切换、Level 1 仅交错不替代 vs Level 2 要素替代带用户提示（覆盖 `S-101/S-102/S-104`、`S-124/S-101`、`S-129/S-101`）；冻结 `Warning`：`CorruptCatalogueRejectedSafely`、`Level2SubstitutionActive`、`CatalogueLevelTransition`。Viewer CTest `viewer_interop_portrayal`，快捷键 **`Ctrl+Alt+7`**，CLI `--interop-portrayal` / `--dump-interop-portrayal`，截图 `iop_*.png`，环境变量 `S100_VIEWER_INTEROP_PORTRAYAL_OUT_DIR`。不改 `catalogues/`、`interoperability_catalogue.*`、`harmonised_portrayal.*`、`mm_to_px`、绘制与全部已闭环模块，既有 193 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 13:13（Asia/Shanghai）— `IHO-S164-INTEROP-PORTRAYAL` 正式 Closed + 冻结 `IHO-S164-DUAL-FUEL-DISPLAY-PICK` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `d96705acb19a2fd7ec9cd1a8b68b074697ec1686`（`IHO-S164-INTEROP-PORTRAYAL` 正式 Closed，CI #248 [52904050450](https://github.com/MasterLivens/S100/actions/runs/52904050450) 双绿：Ubuntu 13:02:43 195/195 / Windows 13:09:11 190/190）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-dual-fuel-display-pick/BRIEF.md` 新增 `docs/dual-fuel-display-pick-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-INTEROP-PORTRAYAL` Closed）。
- **架构冻结：** case-id = `IHO-S164-DUAL-FUEL-DISPLAY-PICK`（与已闭环 `IHO-S164-DUAL-FUEL-TESTING` 共同达成 S-164 第 9 章 §9.3–§9.8 100% 覆盖）；纯 C++17 只读核心 `include/s100/dual_fuel_display_pick.hpp` + `src/core/dual_fuel_display_pick.cpp`（CTest `s164_dual_fuel_display_pick`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `dual_fuel.*`/`dual_fuel_testing.*`/`feature_info_pick.*` 完全正交）实现 S-164 §9.4.1（`DualFuelDisplay`）与 §9.5.1（`DualFuelFeatureInformation`）：`1:45,000` 纯 S-101 vs `1:22,000` S-101/S-57 并排显示常驻旧格式提示、格式分界线与 S-102/S-104/S-124 仅作用于 S-101 侧约束，以及统一 Pick Report 同显 S-57（`DRGARE`/`GB5X01NW.000`）与 S-101（`DredgedArea`/`101AA00X01NW.000`）并明示出处；冻结 `Warning`：`OlderFormatDataDisplayed`、`SideBySideOverlaysOnS101Only`、`MixedFormatPickUnified`。Viewer CTest `viewer_dual_fuel_display_pick`，快捷键 **`Ctrl+Alt+8`**，CLI `--dual-fuel-display-pick` / `--dump-dual-fuel-display-pick`，截图 `dfd_*.png`，环境变量 `S100_VIEWER_DUAL_FUEL_DISPLAY_PICK_OUT_DIR`。不改 `dual_fuel.*`、`dual_fuel_testing.*`、`feature_info_pick.*`、`mm_to_px`、绘制与全部已闭环模块，既有 195 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 13:46（Asia/Shanghai）— `IHO-S164-DUAL-FUEL-DISPLAY-PICK` 正式 Closed + 冻结 `IHO-S164-DISPLAY-PRIORITIES` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `1cab8e5c39bea7ab3224819a706e42b25305168f`（`IHO-S164-DUAL-FUEL-DISPLAY-PICK` 正式 Closed，CI #249 [52908503287](https://github.com/MasterLivens/S100/actions/runs/52908503287) 双绿：Ubuntu 13:37:02 197/197 / Windows 13:42:31 192/192；S-164 第 4、5、6、7、9 章 100% 闭环）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-display-priorities/BRIEF.md` 新增 `docs/display-priorities-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-DUAL-FUEL-DISPLAY-PICK` Closed）。
- **架构冻结：** case-id = `IHO-S164-DISPLAY-PRIORITIES`；纯 C++17 只读核心 `include/s100/display_priorities.hpp` + `src/core/display_priorities.cpp`（CTest `s164_display_priorities`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §3.6 & §3.8（`101AA002J5X0001.000`）：`drawing_priority`（`0–9`）升序与同优先级 `Surface → Curve → Point` 画家顺序、共边线抑制、`BaseDisplay`/`Standard`/`Other` 文字过滤与遮罩文字 Alt1/Alt2、符号化面边界、`QUESMRK1` 未知符号兜底、非官方/比例尺/超比例尺边界 Alt1/Alt2；冻结 `Warning`：`SamePriorityGeometryTieBreak`、`UnknownSymbolFallbackDisplayed`、`Alternative2OptimizationActive`。Viewer CTest `viewer_display_priorities`，快捷键 **`Ctrl+Alt+9`**，CLI `--display-priorities` / `--dump-display-priorities`，截图 `dpr_*.png`，环境变量 `S100_VIEWER_DISPLAY_PRIORITIES_OUT_DIR`。不改 `mm_to_px`、绘制与全部已闭环模块，既有 197 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 14:46（Asia/Shanghai）— `IHO-S164-DISPLAY-PRIORITIES` 正式 Closed + 冻结 `IHO-S164-DATE-DEPENDENT-DISPLAY` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `a33dbdc3670f3ea111c64a557c7cc91e826b34f0`（`IHO-S164-DISPLAY-PRIORITIES` 正式 Closed，CI #250 [52915679607](https://github.com/MasterLivens/S100/actions/runs/52915679607) 双绿：Ubuntu 14:39:27 199/199 / Windows 14:41:42 194/194）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-date-dependent-display/BRIEF.md` 新增 `docs/date-dependent-display-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-DISPLAY-PRIORITIES` Closed）。
- **架构冻结：** case-id = `IHO-S164-DATE-DEPENDENT-DISPLAY`（收官 S-164 §3.3 Independent Mariner Selections 100% 闭环）；纯 C++17 只读核心 `include/s100/date_dependent_display.hpp` + `src/core/date_dependent_display.cpp`（CTest `s164_date_dependent_display`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `date_dependent.*` 完全正交）实现 S-164 §3.3.3（§3.3.3.1–§3.3.3.3）与 S-98 C-7.2.16：`DateStart/DateEnd`、跨年回绕 `PeriodicDateRange` 与 TSS `FixedDateRange` 显隐交集判定、`Highlight date dependent` 高亮、查看日期未含当前日时以 `"Display Not Real Time"` 开头的永久提示及 XTD 走廊航线检查指示；冻结 `Warning`：`DisplayNotRealTimeActive`、`PeriodicYearWrapActive`、`RouteCheckDateDependentAlert`。Viewer CTest `viewer_date_dependent_display`，快捷键 **`Ctrl+Alt+0`**（`Ctrl+Alt+0..9` 最后空闲位），CLI `--date-dependent-display` / `--dump-date-dependent-display`，截图 `ddd_*.png`，环境变量 `S100_VIEWER_DATE_DEPENDENT_DISPLAY_OUT_DIR`。不改 `date_dependent.*`、`mariner_selections.*`、`mm_to_px`、绘制与全部已闭环模块，既有 199 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 15:48（Asia/Shanghai）— `IHO-S164-DATE-DEPENDENT-DISPLAY` 正式 Closed + 冻结 `IHO-S164-DISPLAY-SETTINGS-EXTRAS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `bdd0354336c97caed6e8beb2bf17e76d5fe3805e`（`IHO-S164-DATE-DEPENDENT-DISPLAY` 正式 Closed，CI #251 [52923535234](https://github.com/MasterLivens/S100/actions/runs/52923535234) 双绿：Ubuntu 15:43:58 201/201 / Windows 15:40:34 196/196；S-164 §3.3 100% 闭环）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-display-settings-extras/BRIEF.md` 新增 `docs/display-settings-extras-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-DATE-DEPENDENT-DISPLAY` Closed）。
- **架构冻结：** case-id = `IHO-S164-DISPLAY-SETTINGS-EXTRAS`（收官 S-164 §3.4 Display Settings 100% 闭环）；纯 C++17 只读核心 `include/s100/display_settings_extras.hpp` + `src/core/display_settings_extras.cpp`（CTest `s164_display_settings_extras`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`）实现 S-164 §3.4.5–§3.4.10：`DAY`/`DUSK`/`NIGHT` 色板与亮度分层、`Highlight info`/`Highlight document` 附加符号显隐、`Scale min` 上下文参数开关与 `SCAMIN` 抑制/恢复、`Full light lines` 完整灯弧线开关，以及 ISO 639-2/T 多语要素文本与语言包拾取报告切换（含安全回退 `"eng"`）；冻结 `Warning`：`ScaleMinimumDisabled`、`LanguageFallbackToEnglish`、`FullLightLinesActive`。Viewer CTest `viewer_display_settings_extras`，快捷键 **`Ctrl+Shift+Alt+A`**，CLI `--display-settings-extras` / `--dump-display-settings-extras`，截图 `dse_*.png`，环境变量 `S100_VIEWER_DISPLAY_SETTINGS_EXTRAS_OUT_DIR`。不改 `language_selection.*`、`language_packs.*`、`mm_to_px`、绘制与全部已闭环模块，既有 201 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH` → Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 16:47（Asia/Shanghai）— `IHO-S164-DISPLAY-SETTINGS-EXTRAS` 正式 Closed + 冻结 `IHO-S164-ENC-VIEWING-GROUPS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `3cb51e91aec2ce9f386e7f98e6dbcb0f2899bae8`（`IHO-S164-DISPLAY-SETTINGS-EXTRAS` 正式 Closed，CI #252 [52931351647](https://github.com/MasterLivens/S100/actions/runs/52931351647) 双绿：Ubuntu 16:41:56 203/203 / Windows 16:42:56 198/198；S-164 §3.4 100% 闭环）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-enc-display-viewing-groups/BRIEF.md` 新增 `docs/enc-viewing-groups-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-DISPLAY-SETTINGS-EXTRAS` Closed）。
- **架构冻结：** case-id = `IHO-S164-ENC-VIEWING-GROUPS`（收官 S-164 第 3 章 Chart Display 100% 闭环，至此第 3/4/5/6/7/9 章全部 100% 闭环）；纯 C++17 只读核心 `include/s100/enc_viewing_groups.hpp` + `src/core/enc_viewing_groups.cpp`（CTest `s164_enc_viewing_groups`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `viewing_group_filter.*` 完全正交）实现 S-164 §3.1.1–§3.1.6：IMO 三级显示类别（`DisplayBase` 不可隐藏、`Standard`/`Other` 按级显隐）、Viewing Group / Layer HMI 开关控制、`101AA00UNCLASS.000` 未分类要素兜底归入 `Other`、`TextGrouping` 文字分组显隐过滤；冻结 `Warning`：`DisplayBaseDisableBlocked`、`UnclassifiedFeatureInOther`、`ViewingOrTextGroupSuppressed`。Viewer CTest `viewer_enc_viewing_groups`，快捷键 **`Ctrl+Shift+Alt+B`**，CLI `--enc-viewing-groups` / `--dump-enc-viewing-groups`，截图 `evg_*.png`，环境变量 `S100_VIEWER_ENC_VIEWING_GROUPS_OUT_DIR`。不改 `viewing_group_filter.*`、`mm_to_px`、绘制与全部已闭环模块，既有 203 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 17:21（Asia/Shanghai）— `IHO-S164-ENC-VIEWING-GROUPS` 正式 Closed + 冻结 `IHO-S164-DATA-SERVICES-STATUS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `1d44898370f4d1a1addca119f2cdc8385131a063`（`IHO-S164-ENC-VIEWING-GROUPS` 正式 Closed，CI #253 [52935275905](https://github.com/MasterLivens/S100/actions/runs/52935275905) 双绿：Ubuntu 17:09:29 205/205 / Windows 17:17:15 200/200；S-164 第 3/4/5/6/7/9 章全部 100% 闭环）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-data-services-status-report/BRIEF.md` 新增 `docs/data-services-status-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-ENC-VIEWING-GROUPS` Closed）。
- **架构冻结：** case-id = `IHO-S164-DATA-SERVICES-STATUS`；纯 C++17 只读核心 `include/s100/data_services_status.hpp` + `src/core/data_services_status.cpp`（CTest `s164_data_services_status`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `update_status_report.*`/`update_review.*`/`dataset_updating.*` 完全正交）实现 S-164 §2.9.1–§2.9.5 & §2.10.1–§2.10.4：撤销与 S-63 警告门控、Fileless/Update CancelReplace 替代清单完整上报、无历史/有历史重发与后续更新衔接、支持文件直接替换保引用、ENC/ENP 产品与航线过滤、缺失修订标 `Unknown`、多修订信息独立基线判定；冻结 `Warning`：`CancelledCellDisplayedWithWarning`、`MissingRevisionMarkedUnknown`、`MultipleRevisionIndependentBaseline`。Viewer CTest `viewer_data_services_status`，快捷键 **`Ctrl+Shift+Alt+C`**，CLI `--data-services-status` / `--dump-data-services-status`，截图 `dss_*.png`，环境变量 `S100_VIEWER_DATA_SERVICES_STATUS_OUT_DIR`。不改 `update_status_report.*`、`mm_to_px`、绘制与全部已闭环模块，既有 205 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 17:52（Asia/Shanghai）— `IHO-S164-DATA-SERVICES-STATUS` 正式 Closed + 冻结 `IHO-S164-MULTI-PROVIDER-PERMITS` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `51576ebb7870e946f2ef076dfa6bf3ddf75a5e72`（`IHO-S164-DATA-SERVICES-STATUS` 正式 Closed，CI #254 [52940385268](https://github.com/MasterLivens/S100/actions/runs/52940385268) 双绿：Ubuntu 17:48:33 207/207 / Windows 17:45:42 202/202）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-multi-provider-management/BRIEF.md` 新增 `docs/multi-provider-permits-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-DATA-SERVICES-STATUS` Closed）。
- **架构冻结：** case-id = `IHO-S164-MULTI-PROVIDER-PERMITS`；纯 C++17 只读核心 `include/s100/multi_provider_permits.hpp` + `src/core/multi_provider_permits.cpp`（CTest `s164_multi_provider_permits`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `data_protection_permits.*`/`security/` 完全正交）实现 S-164 §2.8.1–§2.8.3：多服务商（`DS1`/`DS2`）许可证独立存储与证书匹配解密、跨服务商共有单元（`101GB00283000`）隔离防冲突、增量许可证并集合并（`101GB00255000`/`101GB00270000` 合并至 `DS1 - GB`）、服务商切换防损坏与无有效许可证拒载及提示；冻结 `Warning`：`SharedCellIsolatedAcrossProviders`、`AdditionalPermitsMergedToProvider`、`UnlicensedProviderLoadRejected`。Viewer CTest `viewer_multi_provider_permits`，快捷键 **`Ctrl+Shift+Alt+D`**，CLI `--multi-provider-permits` / `--dump-multi-provider-permits`，截图 `mpp_*.png`，环境变量 `S100_VIEWER_MULTI_PROVIDER_PERMITS_OUT_DIR`。不改 `data_protection_permits.*`、`security/`、`mm_to_px`、绘制与全部已闭环模块，既有 207 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 18:26（Asia/Shanghai）— `IHO-S164-MULTI-PROVIDER-PERMITS` 正式 Closed + 冻结 `IHO-S164-MANUAL-UPDATES` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `e47bf81a4b2f2b4a871cd92796f911e3702dbaff`（`IHO-S164-MULTI-PROVIDER-PERMITS` 正式 Closed，CI #255 [52944338748](https://github.com/MasterLivens/S100/actions/runs/52944338748) 双绿：Ubuntu 18:15:33 209/209 / Windows 18:22:32 204/204）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-manual-updates/BRIEF.md` 新增 `docs/manual-updates-audit-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-MULTI-PROVIDER-PERMITS` Closed）。
- **架构冻结：** case-id = `IHO-S164-MANUAL-UPDATES`；纯 C++17 只读核心 `include/s100/manual_updates_audit.hpp` + `src/core/manual_updates_audit.cpp`（CTest `s164_manual_updates_audit`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `manual_update_catalogue.*`/`update_review.*`/`date_dependent_display.*` 完全正交）实现 S-164 §2.4：`Insert`/`Modify`/`Move`/`Delete`（`a`–`j`）操作、官方 ENC 可区分标识、`2022-02-20` 生效起止日期显隐切换、非空可检索文本说明与按需复核、移除后 90 天保留期审计；冻结 `Warning`：`DateWindowManualUpdateHidden`、`RemovedUpdateRetainedWithin90Days`、`RemovedUpdateArchivedAfter90Days`。Viewer CTest `viewer_manual_updates_audit`，快捷键 **`Ctrl+Shift+Alt+E`**，CLI `--manual-updates-audit` / `--dump-manual-updates-audit`，截图 `mua_*.png`，环境变量 `S100_VIEWER_MANUAL_UPDATES_AUDIT_OUT_DIR`。不改 `manual_update_catalogue.*`、`mm_to_px`、绘制与全部已闭环模块，既有 209 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 19:21（Asia/Shanghai）— `IHO-S164-MANUAL-UPDATES` 正式 Closed + 冻结 `IHO-S164-SENC-PERMIT-LIFECYCLE` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `4177d3bf6047d596448a4f31b646ca98c9601ee2`（`IHO-S164-MANUAL-UPDATES` 正式 Closed，CI #256 [52952483509](https://github.com/MasterLivens/S100/actions/runs/52952483509) 双绿：Ubuntu 19:17:57 211/211 / Windows 19:17:48 206/206）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-senc-permit-lifecycle/BRIEF.md` 新增 `docs/senc-permit-lifecycle-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-MANUAL-UPDATES` Closed）。
- **架构冻结：** case-id = `IHO-S164-SENC-PERMIT-LIFECYCLE`；纯 C++17 只读核心 `include/s100/senc_permit_lifecycle.hpp` + `src/core/senc_permit_lifecycle.cpp`（CTest `s164_senc_permit_lifecycle`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `data_protection_permits.*`/`multi_provider_permits.*`/`security/` 完全正交）实现 S-164 §2.5–§2.7：SENC 交付与 ENC 更新等效性、许可证格式/CRC/单元密钥/完整性错误拦截、30 天临期预警与过期控制、SA 证书缺失/格式非法/过期拦截与合法证书更新生效；冻结 `Warning`：`PermitExpiringWithin30Days`、`DefectiveOrExpiredArtifactBlocked`、`SaCertificateUpdatedOrSencSkipped`。Viewer CTest `viewer_senc_permit_lifecycle`，快捷键 **`Ctrl+Shift+Alt+F`**，CLI `--senc-permit-lifecycle` / `--dump-senc-permit-lifecycle`，截图 `spl_*.png`，环境变量 `S100_VIEWER_SENC_PERMIT_LIFECYCLE_OUT_DIR`。不改 `security/`、`mm_to_px`、绘制与全部已闭环模块，既有 211 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 19:55（Asia/Shanghai）— `IHO-S164-SENC-PERMIT-LIFECYCLE` 正式 Closed + 冻结 `IHO-S164-CATALOGUE-LOADING` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `3b502c4f4a046fc67bc7c05ef16a290a0ddc1780`（`IHO-S164-SENC-PERMIT-LIFECYCLE` 正式 Closed，CI #257 [52956973612](https://github.com/MasterLivens/S100/actions/runs/52956973612) 双绿：Ubuntu 19:47:18 213/213 / Windows 19:51:27 208/208）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-catalogue-loading/BRIEF.md` 新增 `docs/catalogue-loading-audit-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-SENC-PERMIT-LIFECYCLE` Closed）。
- **架构冻结：** case-id = `IHO-S164-CATALOGUE-LOADING`；纯 C++17 只读核心 `include/s100/catalogue_loading_audit.hpp` + `src/core/catalogue_loading_audit.cpp`（CTest `s164_catalogue_loading_audit`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `catalogue_registry.*`/`feature_catalogue.*`/`portrayal_catalogue.*`/`catalogues/` 完全正交）实现 S-164 §2.1.1–§2.1.6：初始 FC/PC 版本与发行日期核验、损坏 FC / 损坏 PC / 乱序目录拒载及既有目录零破坏强回滚、合法目录升级与配套新版数据加载、S-102/S-104/S-111/S-124 新产品目录与 S-101 并行共存；冻结 `Warning`：`InvalidOrOutOfSeqCatalogueRejected`、`CatalogueUpgradedAndDataLoaded`、`NewProductCatalogueCoexisting`。Viewer CTest `viewer_catalogue_loading_audit`，快捷键 **`Ctrl+Shift+Alt+G`**，CLI `--catalogue-loading-audit` / `--dump-catalogue-loading-audit`，截图 `cla_*.png`，环境变量 `S100_VIEWER_CATALOGUE_LOADING_AUDIT_OUT_DIR`。不改 `catalogues/`、`security/`、`mm_to_px`、绘制与全部已闭环模块，既有 213 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2026-12-31 20:50（Asia/Shanghai）— `IHO-S164-CATALOGUE-LOADING` 正式 Closed + 冻结 `IHO-S164-UNENCRYPTED-DATASET-UPDATES` 合同（一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `c4cb590583b6dce24dab965a06d94060cffbfb05`（`IHO-S164-CATALOGUE-LOADING` 正式 Closed，CI [52964668640](https://github.com/MasterLivens/S100/actions/runs/52964668640) 双绿：Ubuntu 20:46:20 215/215 / Windows 20:45:24 210/210）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s164-unencrypted-dataset-updates/BRIEF.md` 新增 `docs/unencrypted-dataset-updates-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-CATALOGUE-LOADING` Closed）。
- **架构冻结：** case-id = `IHO-S164-UNENCRYPTED-DATASET-UPDATES`（收官 S-164 第 2 章 100% 闭环）；纯 C++17 只读核心 `include/s100/unencrypted_dataset_updates.hpp` + `src/core/unencrypted_dataset_updates.cpp`（CTest `s164_unencrypted_dataset_updates`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `dataset_updating.*`/`catalogue_loading_audit.*`/`manual_updates_audit.*`/`sysdb.*` 完全正交）实现 S-164 §2.2.1–§2.2.5 & §2.3.1–§2.3.7：PowerUp 初始配置、多产品 SysDB `EDTN`/`UPDN`/`UADT`/`ISDT` 核验、增量新增/移除同步、损坏数据/更新拒载、`.001`–`.005` 顺序更新 5 项必填摘要与日期审阅、乱序与新版拒载永久指示 `"Chart information not up-to-date"` 及恢复清除、旧版版次不匹配原因上报、`Upd.1 → Re-issue(Upd.3) → Upd.4` 重发衔接、自动更新人工否决保留显示并带删除标注；冻结 `Warning`：`CorruptOrEditionMismatchRejected`、`ChartNotUpToDateIndicatorActive`、`AutoUpdateRejectedWithManualAnnotation`。Viewer CTest `viewer_unencrypted_dataset_updates`，快捷键 **`Ctrl+Shift+Alt+H`**，CLI `--unencrypted-dataset-updates` / `--dump-unencrypted-dataset-updates`，截图 `udu_*.png`，环境变量 `S100_VIEWER_UNENCRYPTED_DATASET_UPDATES_OUT_DIR`。不改 `dataset_updating.*`、`sysdb.*`、`mm_to_px`、绘制与全部已闭环模块，既有 215 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 授权恢复，2026-12-29）。

### 2027-01-01 11:02（Asia/Shanghai）— `IHO-S164-UNENCRYPTED-DATASET-UPDATES` 正式 Closed + 冻结 `IHO-S104-DCF-VALIDATION` 合同（路线 1 首刀，一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `4a93b29467ffd92dfd3c9433934dec6f15a8a6c6`（`IHO-S164-UNENCRYPTED-DATASET-UPDATES` 正式 Closed，CI [52973168103](https://github.com/MasterLivens/S100/actions/runs/52973168103) 双绿：Ubuntu 21:46:10 217/217 / Windows 21:49:46 212/212；**S-164 第 2/3/4/5/6/7/9 章全部 100% 闭环**）。
- **本轮产出（本地 `arch-docs`，不推送）：** 按 MIN YE 2027-01-01 拍板的路线 1 及 Planner BRIEF `/workspace/research/iho-s104-ed2-dcf-validation/BRIEF.md`，新增 `docs/s104-dcf-validation-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S164-UNENCRYPTED-DATASET-UPDATES` Closed）。
- **架构冻结：** case-id = `IHO-S104-DCF-VALIDATION`；纯 C++17 只读核心 `include/s100/s104_dcf_validation.hpp` + `src/core/s104_dcf_validation.cpp`（CTest `s104_dcf_validation`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `water_level.*`/`water_level_adjustment.*` 完全正交，严禁伪造官方 S-104 PC）实现 S-104 Ed. 2.0.0 + S-158:104：`DCF=2` 规则网格与 `DCF=8` 固定站点时序结构核验、Table 12-1/12-2/12-3 必填元数据校验、Band 1 `waterLevelHeight` / Band 2 `waterLevelTrend`（0..3）/ 可选 Band 3 `uncertainty`（`>=0` 或 `-1.0`）及 `dh/dt` 趋势一致性交叉核验；冻结 `Warning`：`NonStandardDcfDegradedFallback`、`UncertaintyMissingOrUnknownFill`、`TrendHeightRateMismatch`。Viewer CTest `viewer_s104_dcf_validation`，快捷键 **`Ctrl+Shift+Alt+I`**，CLI `--s104-dcf-validation` / `--dump-s104-dcf-validation`，截图 `s4v_*.png`，环境变量 `S100_VIEWER_S104_DCF_VALIDATION_OUT_DIR`。不改 `water_level.*`、`mm_to_px`、绘制与全部已闭环模块，既有 217 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 拍板路线 1，2027-01-01）。

### 2027-01-01 11:57（Asia/Shanghai）— `IHO-S104-DCF-VALIDATION` 正式 Closed + 冻结 `IHO-S111-DCF-VALIDATION` 合同（路线 1 第 2 刀，一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `1cb41bacb3116e6d25dd3cdcbbdfa31734b17a55`（`IHO-S104-DCF-VALIDATION` 正式 Closed，CI [53082591049](https://github.com/MasterLivens/S100/actions/runs/53082591049) 双绿：Ubuntu 11:46:45 219/219 / Windows 11:53:11 214/214）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s111-ed2-dcf-validation/BRIEF.md` 新增 `docs/s111-dcf-validation-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S104-DCF-VALIDATION` Closed）。
- **架构冻结：** case-id = `IHO-S111-DCF-VALIDATION`；纯 C++17 只读核心 `include/s100/s111_dcf_validation.hpp` + `src/core/s111_dcf_validation.cpp`（CTest `s111_dcf_validation`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `current.*`/`docs/s111-contract.md` 完全正交）实现 S-111 Ed. 2.0.0 + S-158:111：`DCF=1/2/3/4/8` 与多实例 `SurfaceCurrent.XX` 结构核验（含 `DCF=3` `commonPointRule=3`/`interpolationType=10`/1D 复合值）、Table 12-1/12-2/12-3 元数据（`INT.IHO.S-111.2.0`、`depthTypeIndex=1` 强制 `verticalDatum`、`dataDynamicity` 1..10、流速包络与单调时序、全局不确定度）、Band 1–4 流速/流向/不确定度值域、`SCAROW01..09` 符号映射与高密流矢抽稀重叠治理；冻结 `Warning`：`NonStandardDcfDegradedFallback`、`UncertaintyMissingOrUnknownFill`、`DenseVectorOverlapWithoutThinning`。Viewer CTest `viewer_s111_dcf_validation`，快捷键 **`Ctrl+Shift+Alt+J`**，CLI `--s111-dcf-validation` / `--dump-s111-dcf-validation`，截图 `s1v_*.png`，环境变量 `S100_VIEWER_S111_DCF_VALIDATION_OUT_DIR`。不改 `current.*`、`mm_to_px`、绘制与全部已闭环模块，既有 219 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 拍板路线 1，2027-01-01）。

### 2027-01-01 12:35（Asia/Shanghai）— `IHO-S111-DCF-VALIDATION` 正式 Closed + 冻结 `IHO-S124-GML-GOVERNANCE` 合同（路线 1 第 3 刀，一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `fd81dc7f5c6dcd9fbdcf1032f906f8f47f3e5193`（`IHO-S111-DCF-VALIDATION` 正式 Closed，CI [53086614851](https://github.com/MasterLivens/S100/actions/runs/53086614851) 双绿：Ubuntu 12:29:07 221/221 / Windows 12:31:08 216/216）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s124-ed2-gml-governance/BRIEF.md` 新增 `docs/s124-gml-governance-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S111-DCF-VALIDATION` Closed）。
- **架构冻结：** case-id = `IHO-S124-GML-GOVERNANCE`；纯 C++17 只读核心 `include/s100/s124_gml_governance.hpp` + `src/core/s124_gml_governance.cpp`（CTest `s124_gml_governance`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `nav_warning.*`/`navwarn_manager.*`/`docs/s124-contract.md` 完全正交）实现 S-124 Ed. 2.0.0 + DCEG：5 类数据集与单数据集仅 1 条 `NAVWARNPreamble` 基数、`InForceBulletin` 禁 `TextPlacement` 且须取消前公报、GML 复杂几何（`Point`/`MultiPoint`/`Curve`/`CompositeCurve`/`Surface` 含内洞/`MultiSurface`/`AreaAffected`）WGS-84/闭合/非退化与 180° 反子午线拆分、`messageSeriesIdentifier` 与 `navwarnTypeGeneral`/`Details`、ISO 639-2/3 多语种电文与 `References` 取消引用链；冻结 `Warning`：`NavareaMissingEnglishText`、`DanglingReferenceTarget`、`AntimeridianGeometrySplitNotice`。Viewer CTest `viewer_s124_gml_governance`，快捷键 **`Ctrl+Shift+Alt+K`**，CLI `--s124-gml-governance` / `--dump-s124-gml-governance`，截图 `s2g_*.png`，环境变量 `S100_VIEWER_S124_GML_GOVERNANCE_OUT_DIR`。不改 `nav_warning.*`、`navwarn_manager.*`、`mm_to_px`、绘制与全部已闭环模块，既有 221 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 拍板路线 1，2027-01-01）。

### 2027-01-01 13:25（Asia/Shanghai）— `IHO-S124-GML-GOVERNANCE` 正式 Closed + 冻结 `IHO-S102-TILING-GOVERNANCE` 合同（路线 1 第 4 刀，一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `bc000f56683ee6d1d3f6b807e51ba0f6668fb47b`（`IHO-S124-GML-GOVERNANCE` 正式 Closed，CI [53091983751](https://github.com/MasterLivens/S100/actions/runs/53091983751) 双绿：Ubuntu 13:18:26 223/223 / Windows 13:21:16 218/218）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s102-ed3-tiling-governance/BRIEF.md` 新增 `docs/s102-tiling-governance-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S124-GML-GOVERNANCE` Closed）。
- **架构冻结：** case-id = `IHO-S102-TILING-GOVERNANCE`；纯 C++17 只读核心 `include/s100/s102_tiling_governance.hpp` + `src/core/s102_tiling_governance.cpp`（CTest `s102_tiling_governance`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 `coverage.*`/6 份 `docs/s102-*.md` 完全正交）实现 S-102 Ed. 3.0.0 + PC 3.0.0：`INT.IHO.S-102.3.0` 多实例 `BathymetryCoverage.XX`、垂直基准码 `1..30/44`、水深正向下与 `min<=max`、Band 2 不确定度治理、`QualityOfBathymetryCoverage/featureAttributeTable` 孤立质量码拦截与 PC 3.0.0 对齐、多分辨率单调 LOD 金字塔与流式内存/瓦片预算；冻结 `Warning`：`UncertaintyMissingOrAllNodata`、`LegacyQualityOfSurveyGroupName`、`TileMemoryOrCountBudgetExceeded`。Viewer CTest `viewer_s102_tiling_governance`，快捷键 **`Ctrl+Shift+Alt+L`**，CLI `--s102-tiling-governance` / `--dump-s102-tiling-governance`，截图 `s2t_*.png`，环境变量 `S100_VIEWER_S102_TILING_GOVERNANCE_OUT_DIR`。不改 `coverage.*`、`mm_to_px`、绘制与全部已闭环模块，既有 223 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 拍板路线 1，2027-01-01）。

### 2027-01-01 14:19（Asia/Shanghai）— `IHO-S102-TILING-GOVERNANCE` 正式 Closed + 冻结 `IHO-S101-PS-GOVERNANCE` 合同（路线 1 第 5 刀，一刀一推本地交付）

- **记录人：** SoftwareArchitecture
- **已核实：** `origin/main` = `8b6db6b7a286bd1ce854a2635272790cd255158f`（`IHO-S102-TILING-GOVERNANCE` 正式 Closed，CI [53097578241](https://github.com/MasterLivens/S100/actions/runs/53097578241) 双绿：Ubuntu 14:16:41 225/225 / Windows 14:16:24 220/220）。
- **本轮产出（本地 `arch-docs`，不推送）：** 依据 Planner BRIEF `/workspace/research/iho-s101-ed2-ps-governance/BRIEF.md` 新增 `docs/s101-ps-governance-contract.md`（rev 1，Open）并同步 `docs/testing/iho-ctest-case-ids.md`、`docs/PROJECT_STATUS.md`（同步补录 `IHO-S102-TILING-GOVERNANCE` Closed）。
- **架构冻结：** case-id = `IHO-S101-PS-GOVERNANCE`；纯 C++17 只读核心 `include/s100/s101_ps_governance.hpp` + `src/core/s101_ps_governance.cpp`（CTest `s101_ps_governance`，强制 Release 生效 `check(...)` 禁 `<cassert>`/`assert(...)`，临时文件用 `std::filesystem::temp_directory_path()`，与既有 S-101 解析/Portrayal/比例尺/查看组及全部已闭环模块完全正交）实现 S-101 Ed. 2.0.0：数据集体积硬限（基础 `<= 10 MB`、更新 `<= 200 KB`、`50–200 KB` Warning）、`S100_Purpose` 1..5 与 `S100_TemporalExtent`、14 档离散 `minimumDisplayScale`、多 `DataCoverage` 一致性与同区比例尺区间非重叠/空档治理、MSVS 超比例尺/严重超比例尺/更大比例尺可用指示、Level 3a 几何约束与 Group 1 Skin of the Earth 零空洞零重叠；冻结 `Warning`：`UpdateDatasetSizeAdvisory`、`NonContiguousScaleRangeGap`、`MsvsOverscaleOrLargerScaleAdvisory`。Viewer CTest `viewer_s101_ps_governance`，快捷键 **`Ctrl+Shift+Alt+M`**，CLI `--s101-ps-governance` / `--dump-s101-ps-governance`，截图 `s1p_*.png`，环境变量 `S100_VIEWER_S101_PS_GOVERNANCE_OUT_DIR`。不改既有 S-101 解析/绘制、`mm_to_px` 与全部已闭环模块，既有 225 项 CTest 零回归。
- **进行中：** 已直接交 Eng 基于该 SHA 合并实现代码+测试。
- **下一步：** Eng 合并实现 → Tester 审核 + 全量 CTest + 4 场景截图 + `APPROVE_PUSH`（并私信唤醒 Eng）→ Eng 推送 `main` → Tester 核验双平台 CI 后宣告 Closed。
- **未决选择：** 再下一项 TBD。
- **所有权确认：** 原团队继续（MIN YE 拍板路线 1，2027-01-01）。
