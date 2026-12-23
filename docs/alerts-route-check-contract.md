# S-98 §12.10.2–§12.10.5 & §16: Alert Catalogue, Route Safety Checking & Look-Ahead Highlighting (rev 1) (Open — IHO-S100-ALERTS-ROUTE-CHECK)

Owner: SoftwareArchitecture (2026-12-23). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-ALERTS-ROUTE-CHECK`**. CTests: **`s100_alerts_route_check`** (native `s100_core`) + **`viewer_alerts_route_check`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-23, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`24dcc5fed38d4786b18b8606ef7c168cd8b70687`** (`IHO-S100-GRAPHICAL-INDEX` formally Closed; CI [51269174589](https://github.com/MasterLivens/S100/actions/runs/51269174589) dual-green: Ubuntu 2026-12-23 14:52:55 Asia/Shanghai 77/77 / Windows 14:55:19 Asia/Shanghai 57/57 + 15 viewer tests = 72/72). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-alerts-route-check/BRIEF.md`. Add pure C++17 Qt-free S-100 Alert Catalog parsing (`catalogues/S-101/PC_2.0.0/AlertCatalog-S101.xml`), `DrawingInstruction::alert_reference` association, Route Planning corridor & Route Monitoring look-ahead buffer checking, opt-in S-98 §12.10.5 Table 3 ZOC horizontal accuracy extension (`A1=5m, A2=20m, B=50m, C/D/U=500m`), `viewingGroup` highlight-off `*HighlightOffMsg` notices, and S-98 §16 multi-object union + Alert-before-Indication ordering; wire opt-in into Qt6 Viewer (`--alert-mode`, `--route`, `--own-ship`, `--lookahead-min`, `--cross-track-m`, `--alert-zoc-extend`, `--alert-hide-vg`, `--dump-alerts`, `Ctrl+Shift+A`) with Fusion-styled dark panel + `QSplitter` relayout and zero regression on all 77 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 §12.10.2–§12.10.4 (IMO MSC.530(106)) | Support product Portrayal Catalogue Alert Catalog (`AlertCatalog-S101.xml`: `SafetyContour`, `ProhAre`, `NavHazard`); Route Planning corridor check yields `Indication`; Route Monitoring look-ahead buffer check yields `routeMonitor` priority (`Alarm`/`Warning`/`Caution`/`Indication`, with user priority override for `ProhAre`/`NavHazard`). |
| IHO S-98 Ed 2.0.0 §12.10.5 (Table 3) | Opt-in ENC horizontal accuracy extension using underlying `QualityOfBathymetricData` `horizontalPositionUncertainty` or Table 3 defaults (`A1=5 m`, `A2=20 m`, `B=50 m`, `C/D/U=500 m`) across intersected quality zones without missing hazards. |
| IHO S-98 Ed 2.0.0 §16 | Multi-object hits highlight the union of matched spatial objects; when an object triggers both Alert (`Alarm`/`Warning`/`Caution`) and `Indication`, **Alert highlight draws before Indication highlight**; disabling optional graphical highlight (`viewingGroup`) emits `*HighlightOffMsg`. |

Relation to Closed tips: reads `catalogues/S-101/PC_2.0.0/AlertCatalog-S101.xml`, `PortrayalCatalogue`, `DrawingInstruction::alert_reference` / `geometries`, and `Dataset` strictly read-only. Do **not** alter `catalogues/`, `mm_to_px`, `pick.hpp`/`pick.cpp`, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-ALERTS-ROUTE-CHECK`**. Pure C++17 Qt-free core module: **`include/s100/alerts.hpp`** + **`src/core/alerts.cpp`**. Native CTest: **`s100_alerts_route_check`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_alerts_route_check`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_alerts_route_check$"` in `.github/workflows/ci.yml` right next to `viewer_graphical_index`). Failure face = bare `CHECK` / `assert`. `Dataset`, `SystemDatabase`, and `catalogues/` are strictly read-only. |
| 2 | **Pure C++17 Alert Catalog loader & `AlertReference` parser (`alerts.hpp/.cpp`):** Namespace-tolerant `load_alert_catalog(const std::filesystem::path& xml_path, AlertCatalog& out, LoadError* err)` and `load_alert_catalog_for_pc(const std::filesystem::path& pc_root, AlertCatalog& out, LoadError* err)` (resolving `<alertCatalog><fileName>` from `portrayal_catalogue.xml`). Parses `<messages>`, `<highlights>` (`id`, `style`, `optional`, `msg`, `viewing_groups`), and `<alerts>` (`id`, `route_monitor` / `route_plan` `msg`, `highlight`, `default_priority`, `allowed_priorities`). `parse_alert_reference(std::string_view raw)` parses `"<alertId>"` and `"<alertId>,<plan_vg>,<monitor_vg>"`. Priorities enum: `AlertPriority { Alarm, Warning, Caution, Indication }` (`Alarm > Warning > Caution > Indication`). |
| 3 | **Pure C++17 Route Planning / Monitoring check engine, ZOC Table 3 & S-98 §16 ordering (`alerts.hpp/.cpp`):** `RouteAlertCheckRequest` carries `AlertCheckMode { Off, RoutePlan, RouteMonitor }`, `route` waypoints (`>= 2` for `RoutePlan`), `own_ship` (`lon, lat, course_deg, speed_kn` + `lookahead_min` for `RouteMonitor`), `cross_track_m`, `bool zoc_extend`, `std::set<int> hidden_viewing_groups`, and optional priority overrides (`ProhAre`, `NavHazard`, validated against `allowed_priorities`). `evaluate_route_alerts(const AlertCatalog&, const Dataset&, const std::vector<DrawingInstruction>&, const RouteAlertCheckRequest&) -> RouteAlertCheckResult` builds local equirectangular (`cos(lat)`) corridor / look-ahead buffer (`distance_m = speed_kn * 1852.0 * (lookahead_min / 60.0)`), applies opt-in S-98 Table 3 ZOC extension (`A1=5, A2=20, B=50, C/D/U=500 m` or explicit `horizontalPositionUncertainty` from intersecting `QualityOfBathymetricData` features, recording active ZOC category & meters), intersects Point/Curve/Surface geometries (`DrawingInstruction::geometries` with read-only `Dataset` fallback), sorts hits deterministically by `(severity, alert_id, feature_id)`, orders highlights strictly **Alert (`Alarm`/`Warning`/`Caution`) before `Indication`** (union of matched spatial objects), emits `*HighlightOffMsg` when matching highlight `viewingGroup` is hidden, and formats deterministic text via `format_alert_check_text(...)`. |
| 4 | **Qt6 Viewer opt-in CLI, Night panel & cross-platform layout lock (`src/viewer/main.cpp`):** Validated opt-in CLI flags (invalid mode/route/own-ship/numeric range → `stderr` + exit code **`2`**): `--alert-mode <off|plan|monitor>` (default `off`), `--route <lon,lat;lon,lat;...>`, `--own-ship <lon,lat,course_deg,speed_kn>`, `--lookahead-min <minutes>` (default `10.0`, `> 0`), `--cross-track-m <meters>` (default `200.0`, `>= 0`), `--alert-zoc-extend`, `--alert-hide-vg <csv>`, `--dump-alerts` (prints deterministic `format_alert_check_text(...)` to `stdout` and exits `0`). Collapsible right-side `Alerts & Route Check` panel is **default hidden** (zero regression on all 20 existing `viewer_*` tests), toggleable via **`Ctrl+Shift+A`**, fixed width `<= 320 px` (`320 px`), Day/Dusk/Night palette-aware. **Mandatory cross-platform layout rule (from `24dcc5f`):** apply `QStyleFactory::create("Fusion")` to the panel & all children with explicit dark stylesheet/palette, and invoke `split->setSizes(...)` immediately + via `QTimer::singleShot(0, ...)` on `setVisible(true)` so Windows Night panel stays right-aligned with mean luma **`< 60`** on the first push. **Do not** widen `QMainWindow` beyond **`1280×800`** on Ubuntu or Windows. |
| 5 | **Screenshot gate, required 4 scenes & scope boundary:** Export env var = **`S100_VIEWER_ALERTS_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly **`1280×800`**): (1) `alert_default_off.png` (default `--alert-mode off`, hidden panel, zero overlay, zero-regression baseline); (2) `alert_route_plan.png` (`--alert-mode plan --route ...`: planned corridor + `Indication` highlights + right panel, clear pixel diff vs scene 1); (3) `alert_monitor_zoc.png` (`--alert-mode monitor --own-ship ... --lookahead-min ... --alert-zoc-extend`: look-ahead buffer + ZOC extended boundary + Alert-before-Indication highlights + right panel, clear pixel diff vs scene 2); (4) `alert_night_panel.png` (Night palette with dark panel mean luma `< 60`, readable highlights, `1280×800` unchanged). Zero regression on all **77** existing CTests. Out of scope: manual update alert integration, S-102/S-104 joint ZOC substitution, WLA Option 3 route-time coupling, audible/BAM serial protocol, interactive mouse waypoint editing, ECDIS Chart 1 / `BLKADJ01` (§19.3). Next after this slice remains **TBD**. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Alert Catalog, `AlertReference`, Route Plan/Monitor & ZOC Table 3 (`s100_alerts_route_check`):** Verifies `AlertCatalog-S101.xml` parsing, `AlertReference` 1-token and 3-token parsing, Route Planning corridor hits (`Indication`), Route Monitoring Look-Ahead hits (varying course/speed/lookahead), ZOC Table 3 extension (miss without extension → hit with `--alert-zoc-extend`), `ProhAre`/`NavHazard` priority override, `viewingGroup` hidden → `*HighlightOffMsg`, Alert-before-Indication highlight ordering on shared object, and end-to-end real `testdata/s101` portrayal `AlertReference` check | MUST |
| 2 | **Viewer offscreen rendering, CLI validation & Night luma (`viewer_alerts_route_check`, Ubuntu + Win MUST NOT SKIP):** Invalid `--alert-mode` / `--route` / `--own-ship` / `--lookahead-min` / `--cross-track-m` / `--alert-hide-vg` exits **`2`** with `stderr`; `--dump-alerts` prints deterministic summary to `stdout` and exits `0`; all 4 exported scenes are strictly `1280×800` with verified pixel diffs (`diff12 > 0`, `diff23 > 0`) and Night panel mean luma `< 60` | MUST |
| 3 | **Zero regression & screenshot gate:** All **77** existing CTests (including all 20 existing `viewer_*` tests on Ubuntu and 15 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_alerts_route_check$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_alerts_route_check` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_alerts_route_check` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_graphical_index` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
