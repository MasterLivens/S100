# S-98 Appendix C: ECDIS Update Status Reports (ENC / ENP + S-128 Completeness) (rev 1) (Open — IHO-S100-UPDATE-STATUS-REPORT)

Owner: SoftwareArchitecture (2026-12-23). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-UPDATE-STATUS-REPORT`**. CTests: **`s100_update_status_report`** (native `s100_core`) + **`viewer_update_status_report`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-23, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`e79375d7b44b074be707829ea9b99608b2bbe8f5`** (`IHO-S100-IMO-LEGEND` formally Closed; CI [51244067471](https://github.com/MasterLivens/S100/actions/runs/51244067471) dual-green: Ubuntu 2026-12-23 12:14:35 Asia/Shanghai 71/71 / Windows 12:14:48 Asia/Shanghai 54/54 + 12 viewer tests = 66/66). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-update-status-report/BRIEF.md`. Add pure C++17 Qt-free S-128 catalogue reference parsing with product-independent multi-source merging, Appendix C ENC (`S-101`/`S-102`/`S-104`) and ENP (`S-111`/`S-124` and other non-S-128 products) Update Status Reports implementing the exact Table 18 5-state matrix (`Up to Date`, `Not Up to Date` including the mandatory `> 28 days` / 4-week staleness rule, `Withdrawn`, `Cancelled`, `Unknown`), per-`Data Server` tables, optional single-product completeness checking (e.g. S-124 in-force bulletins), and deterministic plain-text formatting; wire opt-in into Qt6 Viewer (`--update-status-report <enc|enp>`, `--s128-ref`, `--report-date`, `--completeness-product`, `--vessel-name`, `--vessel-id`, `--dump-update-status-report`, `Ctrl+U`) with zero regression on all 71 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 Appendix C (Report Contents, Table 3 / Table 17) | Two mandatory report types: **ENC Update Status Report** (`S-101`, `S-102`, `S-104`) and **ENP Update Status Report** (all other S-100 products held in System Database except S-128 itself, e.g. `S-111`, `S-124`). Header includes Report Name, Vessel Name, Identifier, Update Reference Date, Date of Report, and Content (`Full System Database contents`). |
| IHO S-98 Ed 2.0.0 Appendix C (Product Independence & Completeness) | Multiple S-128 catalogue sources combine per product independently: a newer single-product S-128 updates only that product's reference date & revision baseline without invalidating other products referenced by an earlier mixed S-128. Completeness lists catalogued datasets not installed in System Database, filterable to a single product (e.g. S-124). |
| IHO S-98 Ed 2.0.0 Appendix C (Table 4 / Table 18, Tables 19–20) | Five statuses: `Up to Date` (latest Edition/Update AND product S-128 reference date `<= 28 days` before Report Date), `Not Up to Date` (version lag OR S-128 reference date `> 28 days` before Report Date), `Withdrawn`, `Cancelled`, `Unknown`. Summary totals (`X/N`) + per-`Data Server` tables ordered by Product then Dataset Name (`-` update column for non-updating products such as S-102/S-104/S-111). |

Relation to Closed tips: reads `SystemDatabase::index()` (`SysdbSeriesRecord`) and optional stored exchange-set metadata read-only; never alters `SystemDatabase` on-disk format or Closed import/signature rules. Do **not** alter `mm_to_px`, official `catalogues/` XML/SVG/Lua, `pick.hpp`/`pick.cpp`, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-UPDATE-STATUS-REPORT`**. Pure C++17 Qt-free core module: **`include/s100/update_status_report.hpp`** + **`src/core/update_status_report.cpp`**. Native CTest: **`s100_update_status_report`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_update_status_report`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_update_status_report$"` in `.github/workflows/ci.yml` right next to `viewer_imo_legend`). Failure face = bare `CHECK` / `assert`. |
| 2 | **Pure C++17 S-128 parser & product-independent merger (`update_status_report.hpp/.cpp`):** `load_s128_catalogue_ref(path, out, err)` parses S-128 Catalogue of Nautical Products XML/GML (and S-124 in-force bulletin XML/GML), extracting `producer_code` / `data_server`, `issue_date` (`YYYY-MM-DD`), and dataset records (`product`, `dataset_name`, `edition`, optional `update`, `issue_date`, `withdrawn`, `cancelled`). `merge_s128_catalogue_refs(refs)` combines multiple references **independently per `ProductId`**: tracks the newest S-128 `issue_date` per product among sources containing that product and selects the newest record per `(product, dataset_name)` without overwriting or invalidating unrelated products from earlier mixed S-128 files. |
| 3 | **Pure C++17 Appendix C evaluator & deterministic formatter (`update_status_report.hpp/.cpp`):** `UpdateReportType { ENC, ENP }` (`ENC` = `S-101`/`S-102`/`S-104`; `ENP` = `S-111`/`S-124` and other non-S-128 products; S-128 excluded from both). `DatasetUpdateStatus { UpToDate, NotUpToDate, Withdrawn, Cancelled, Unknown }`. Table 18 precedence: (1) `series.cancelled` or S-128 `cancelled` → `Cancelled`; (2) S-128 `withdrawn` → `Withdrawn`; (3) no S-128 match → `Unknown`; (4) version matches (`edition >= ref.edition`, and for update-supporting products like `S-101`, `applied_update >= ref.update` when editions equal) **AND** calendar day age `days_between(product_ref_date, report_date) <= 28` (day 28 = `UpToDate`, day 29 = `NotUpToDate`) → `UpToDate`, else `NotUpToDate`. Completeness lists catalogued non-cancelled, non-withdrawn datasets missing from active `SystemDatabase` series (filterable by `completeness_product`). `format_update_status_report_text(report)` outputs Appendix C Header, `Chart Status Summary` (`Total`, `X/N` counts, optional `Missing (Completeness)`), and per-`Data Server` tables sorted by `(Data Server, Product, Dataset Name)` with `"-"` for non-updating products (`S-102`/`S-104`/`S-111`). |
| 4 | **Qt6 Viewer opt-in CLI, Night panel & anti-widening lock (`src/viewer/main.cpp`):** Validated CLI flags (invalid report type, invalid `--report-date` not `YYYY-MM-DD`, unknown `--completeness-product`, missing/unreadable `--s128-ref` file, or missing flag value → `stderr` + exit code **`2`**): `--update-status-report <enc|enp>` (opens collapsible right-side `Update Status Report` panel; **default hidden** so all 17 existing `viewer_*` tests have zero pixel regression; toggleable via `Ctrl+U`; fixed width `320 px`), `--s128-ref <path>` (repeatable), `--report-date <YYYY-MM-DD>`, `--completeness-product <S-101|S-102|S-104|S-111|S-124|all>`, `--vessel-name <name>`, `--vessel-id <id>`, and `--dump-update-status-report <path>`. Panel respects Day/Dusk/Night palettes with Night panel mean luma **`< 60`**. **Do not** add toolbar widgets that widen `QMainWindow` beyond **`1280×800`** on Ubuntu or Windows. |
| 5 | **Screenshot gate, required 4 scenes & scope boundary:** Export env var = **`S100_VIEWER_UPDATE_STATUS_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly **`1280×800`**): (1) `usr_default_hidden.png` (default `--sysdb` with panel hidden, zero regression baseline); (2) `usr_enc_report.png` (`--update-status-report enc` with S-128 ref: ENC panel showing Up to Date / Not Up to Date / Withdrawn / Unknown summary & table, clear pixel diff vs scene 1); (3) `usr_enp_completeness.png` (`--update-status-report enp --completeness-product S-124`: ENP panel with S-124 completeness missing items, clear pixel diff vs scene 2); (4) `usr_night_panel.png` (Night palette with `--update-status-report enc`: dark Night panel mean luma `< 60`, legible text, `1280×800` unchanged). Zero regression on all **71** existing CTests. Out of scope: route-corridor filtering (`Start WP`/`End WP`), §12.12 Manual/Auto Update Review (`CHRVID01`/`CHRVDEL1`), WLA Option 3, S-411/S-412, SECOM. Next after this slice remains **TBD**. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **ENC/ENP separation & 5-state Table 18 + 28-day boundary (`s100_update_status_report`):** ENC covers `S-101`/`S-102`/`S-104`, ENP covers `S-111`/`S-124`, S-128 excluded from both; verifies `UpToDate`, `NotUpToDate` (version lag), `NotUpToDate` (staleness boundary: 28 days = `UpToDate`, 29 days = `NotUpToDate`), `Withdrawn`, `Cancelled`, `Unknown` | MUST |
| 2 | **Product independence, completeness & formatting (`s100_update_status_report`):** Mixed S-128 + newer single-product S-104 S-128 preserves S-101 `UpToDate` while advancing S-104 reference date; single-product completeness (`S-124`) detects missing warnings; per-Data-Server grouping, `"-"` update placeholder for non-updating products, and deterministic text formatting verified | MUST |
| 3 | **Viewer offscreen rendering, CLI validation & Night luma (`viewer_update_status_report`, Ubuntu + Win MUST NOT SKIP):** Invalid `--update-status-report` / `--report-date` / missing `--s128-ref` exits **`2`**; `--dump-update-status-report` verifies ENC & ENP headers, summary counts, Data Server tables & completeness output; all 4 exported scenes are strictly `1280×800` with verified pixel diffs (scene 1 vs 2, scene 2 vs 3) and Night panel mean luma `< 60` | MUST |
| 4 | **Zero regression & screenshot gate:** All **71** existing CTests (including all 17 existing `viewer_*` tests on Ubuntu and 12 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_update_status_report$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_update_status_report` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_update_status_report` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_imo_legend` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
