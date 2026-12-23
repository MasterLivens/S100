# S-98 §12.5 + Appendix F: Multi-Product Graphical Indexes & GML Coverage Polygons (rev 1) (Open — IHO-S100-GRAPHICAL-INDEX)

Owner: SoftwareArchitecture (2026-12-23). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-GRAPHICAL-INDEX`**. CTests: **`s100_graphical_index`** (native `s100_core`) + **`viewer_graphical_index`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-23, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`aa0f756bf0ea6982c8707df4a2f833341d21f4f7`** (`IHO-S100-UPDATE-REVIEW` formally Closed; CI [51252150039](https://github.com/MasterLivens/S100/actions/runs/51252150039) dual-green: Ubuntu 2026-12-23 13:06:53 Asia/Shanghai 75/75 / Windows 13:06:26 Asia/Shanghai 56/56 + 14 viewer tests = 70/70). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-graphical-index/BRIEF.md`. Add pure C++17 Qt-free S-98 Appendix F GML Coverage Polygon parsing (`<S100XC:boundingPolygon>` / `<gml:Polygon>` exterior + `0..N` interior holes, EPSG:4326 `lat lon` → `(lon, lat)` axis swap, closed-ring & coordinate range validation) and S-98 §12.5.1–§12.5.2 multi-product Graphical Index building (`Installed` from read-only `SystemDatabase` + `AvailableNotInstalled` from external `CATALOG.XML` / S-128 XML deduplicated against installed, per-product filtering across `S-101`/`S-102`/`S-104`/`S-111`/`S-124`, Day/Dusk/Night palette differentiation, deterministic text dump); wire opt-in into Qt6 Viewer (`--graphical-index`, `--graphical-index-products`, `--graphical-index-catalog`, `--dump-graphical-index`, `Ctrl+G`) with zero regression on all 75 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 §12.5.1 | Graphical indexes of ENCs include all installed datasets in the System Database and optionally include ENC discovery metadata from Exchange Catalogue (`CATALOG.XML`) and S-128 datasets (available but not installed), clearly **distinguished** from installed datasets. |
| IHO S-98 Ed 2.0.0 §12.5.2 | Graphical indexes of other S-100 products: mandatory capability for `S-102` and `S-104`, optional support for `S-111` and `S-124`; simultaneous display supports individual per-product selection and clear visual differentiation. |
| IHO S-98 Ed 2.0.0 Appendix F | GML Coverage Polygons: `<S100XC:boundingPolygon>` → `<gex:polygon>` → `<gml:Polygon>` with single `<gml:exterior>` and `0..N` `<gml:interior>` `<gml:LinearRing>` `<gml:posList srsName="...EPSG/0/4326">`, space-separated `lat lon` pairs, `>= 4` pairs, closed ring (first == last). |

Relation to Closed tips: reads `SystemDatabase::coverages()` strictly read-only (`SysdbCoverageRecord` from `IHO-S100-COVERAGE-SCALE`). Do **not** alter `catalogues/`, `mm_to_px`, `pick.hpp`/`pick.cpp`, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-GRAPHICAL-INDEX`**. Pure C++17 Qt-free core module: **`include/s100/graphical_index.hpp`** + **`src/core/graphical_index.cpp`**. Native CTest: **`s100_graphical_index`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_graphical_index`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_graphical_index$"` in `.github/workflows/ci.yml` right next to `viewer_update_review`). Failure face = bare `CHECK` / `assert`. `SystemDatabase` and loaded `Dataset` objects are strictly read-only. |
| 2 | **Pure C++17 Appendix F GML Coverage Polygon parser (`graphical_index.hpp/.cpp`):** Namespace-tolerant parser (`parse_gml_coverage_polygon(...)` / `parse_catalog_graphical_index(...)`) extracting `<S100XC:boundingPolygon>` / `<gml:Polygon>` single `<gml:exterior>` + `0..N` `<gml:interior>` `<gml:LinearRing><gml:posList>` rings (with `EX_GeographicBoundingBox` bbox fallback when a catalogue dataset lacks `boundingPolygon`). Strict validation: EPSG:4326 `lat lon` → internal `(lon, lat)` axis swap, even finite number count, `>= 4` pairs (`>= 8` numbers), closed ring (first == last within `1e-9`), range check (`|lat| <= 90`, `|lon| <= 180`). Rejects malformed / unclosed / odd-count / out-of-range polygons with clear diagnostic messages; computes WGS84 `Bounds` envelope from exterior ring. |
| 3 | **Pure C++17 Multi-Product Graphical Index builder, filtering, palette styles & text dump (`graphical_index.hpp/.cpp`):** `GraphicalIndexStatus { Installed, AvailableNotInstalled }`, `GraphicalIndexGeometrySource { Polygon, BoundingBox }`. `build_graphical_index(const SystemDatabase* sysdb, const std::vector<GraphicalIndexEntry>& catalog_entries)` collects `Installed` entries from read-only `sysdb->coverages()` (preserving `polygon` exterior+holes, `bounds`, `edition`, `applied_update`, `optimum_display_scale` / `minimum_display_scale` / `maximum_display_scale`) and appends `AvailableNotInstalled` entries from `CATALOG.XML` / S-128 XML whose `(product, dataset_key)` identity is **not** already installed (zero duplication). `GraphicalIndexFilter` supports independent per-product booleans (`S-101`, `S-102`, `S-104`, `S-111`, `S-124`, all `true` by default) plus `show_installed` (`true`) and `show_available` (`true`). `graphical_index_style(ProductId, GraphicalIndexStatus, Palette)` returns distinct deterministic per-product hues across Day/Dusk/Night palettes, solid outline for `Installed`, and dashed outline + `[Avail]` tag for `AvailableNotInstalled`. `format_graphical_index_text(...)` outputs deterministic text sorted by `(product, status, dataset_key)` with per-product & Installed/Available totals, geometry source, ring counts (exterior + holes), scale range, and WGS84 bounds. |
| 4 | **Qt6 Viewer opt-in CLI, Night panel & anti-widening lock (`src/viewer/main.cpp`):** Validated opt-in CLI flags (invalid product token, missing/unreadable catalog path, or bad args → `stderr` + exit code **`2`**): `--graphical-index` (enables chart overlay + opens right-side panel), `--graphical-index-products <csv>` (case-insensitive comma-separated subset of `S-101,S-102,S-104,S-111,S-124`), `--graphical-index-catalog <path>` (repeatable path to `CATALOG.XML` or S-128 XML), `--dump-graphical-index` (prints deterministic `format_graphical_index_text(...)` to `stdout` and exits `0`). Collapsible right-side `Graphical Index` panel is **default hidden** (zero regression on all 19 existing `viewer_*` tests), toggleable via **`Ctrl+G`**, fixed width `<= 320 px` (`320 px`), Day/Dusk/Night palette-aware (Night panel mean luma **`< 60`**), showing per-product checkboxes with colour swatches/counts, `Installed`/`Available` toggles with solid-vs-dashed legend, and dataset footprint list. Chart overlay renders exterior polygons + interior holes (odd-even fill / hole outlines) and bboxes in WGS84→screen space (solid for `Installed`, dashed + `[Avail]` for `AvailableNotInstalled`). **Do not** add toolbar widgets that widen `QMainWindow` beyond **`1280×800`** on Ubuntu or Windows. |
| 5 | **Screenshot gate, required 4 scenes & scope boundary:** Export env var = **`S100_VIEWER_GRAPHICAL_INDEX_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly **`1280×800`**): (1) `gi_default_off.png` (default hidden panel, zero overlay, zero-regression baseline); (2) `gi_all_products.png` (Installed multi-product footprints `S-101`+`S-102`+`S-104`+`S-111`+`S-124` + Available-but-not-installed dashed Appendix F GML polygon with interior hole + right panel, clear pixel diff vs scene 1); (3) `gi_filtered_products.png` (`--graphical-index-products S-101,S-102` proving independent per-product selection & clear pixel diff vs scene 2); (4) `gi_night_index.png` (Night palette with dark panel mean luma `< 60`, readable footprints, `1280×800` unchanged). Zero regression on all **75** existing CTests. Out of scope: S-57 Dual-Fuel graphical index, online SECOM browsing/download, ECDIS Chart 1 / Colour Differentiation Test Diagram (§19.6.2) & `BLKADJ01` (§19.3), route-corridor filtering / safety-checking alerts (§16), WLA Option 3, S-411/S-412. Next after this slice remains **TBD**. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Appendix F GML Coverage Polygon parser (`s100_graphical_index`):** Verifies EPSG:4326 `(lat, lon)` → `(lon, lat)` axis swap, exterior + interior hole rings, closed-ring check, WGS84 bounds calculation, and rejection of unclosed / `<4` pair / odd-count / out-of-range coordinates with diagnostics | MUST |
| 2 | **Multi-product index builder, deduplication, filtering & text dump (`s100_graphical_index`):** Verifies `SystemDatabase` installed datasets across `S-101`/`S-102`/`S-104`/`S-111`/`S-124`, external `CATALOG.XML` / S-128 available-but-not-installed entries deduplicated against installed, per-product and Installed/Available filtering, distinct Day/Dusk/Night styles (solid vs dashed), and deterministic `format_graphical_index_text(...)` | MUST |
| 3 | **Viewer offscreen rendering, CLI validation & Night luma (`viewer_graphical_index`, Ubuntu + Win MUST NOT SKIP):** Invalid `--graphical-index-products` token or missing `--graphical-index-catalog` path exits **`2`** with `stderr`; `--dump-graphical-index` prints deterministic summary to `stdout` and exits `0`; all 4 exported scenes are strictly `1280×800` with verified pixel diffs (`diff12 > 0`, `diff23 > 0`) and Night panel mean luma `< 60` | MUST |
| 4 | **Zero regression & screenshot gate:** All **75** existing CTests (including all 19 existing `viewer_*` tests on Ubuntu and 14 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_graphical_index$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_graphical_index` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_graphical_index` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_update_review` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
