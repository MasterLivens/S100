# S-98 Annex E: dataset loading selection algorithm (rev 1) (Closed — IHO-S100-ANNEX-E-SELECT)

Owner: SoftwareArchitecture (2026-12-20). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-ANNEX-E-SELECT`**. CTest: **`s100_annex_e_select`** — do **not** invent a second CTest name or `ANNEXE-*` / `SELECT-*` failure-face prefixes.

**Status: Closed / Done (2026-12-20)** — Eng tip-truth on `main` is **`18dd3f9103c28014ce04fc38705f50e29b60bc45`**. Eng CI [50624445344](https://github.com/MasterLivens/S100/actions/runs/50624445344) dual-green (Ubuntu 2026-12-20 20:24:20 Asia/Shanghai, 50/50 Passed / Windows 20:26:41 Asia/Shanghai, 43/43 Passed + 2 viewer tests; `s100_annex_e_select` Passed on both). Open `3901ff6` / Open CI [50621974893](https://github.com/MasterLivens/S100/actions/runs/50621974893) dual-green. Base before Open `6d1764d` (`IHO-S100-COVERAGE-SCALE` Closed). Next: **TBD** (do **not** invent). This Closed docs commit is local until Tester gates that SHA; do **not** treat Eng CI `50624445344` as a test of the later Closed docs SHA. Formal Closed is after this Closed docs commit is on `main` and its Close CI is dual-green.

**Planner BRIEF:** `/workspace/research/iho-s100-annex-e-selection/BRIEF.md`. Given a viewport and mariner's selected viewing scale (MSVS), select which stored datasets to load using the S-98 Ed 2.0.0 Annex E Dataset Loading Algorithm over `SystemDatabase::coverages()`. **This tip performs loading selection only; it does not implement rendering masks (`AssignMasks`/`RenderChartImage`), overscale indication, or viewer integration.**

---

## Slice close — IHO-S100-ANNEX-E-SELECT 2026-12-20

**Status: Closed / Done** (docs close after Eng tip-truth).

- Evidence: `origin/main` `18dd3f9`; Eng CI [50624445344](https://github.com/MasterLivens/S100/actions/runs/50624445344) Ubuntu+Win dual-green; native `s100_annex_e_select` Passed on both. Open tip `3901ff6` / Open CI [50621974893](https://github.com/MasterLivens/S100/actions/runs/50621974893) dual-green.
- Landed: pure C++17 Qt-free `s100_core` module (`include/s100/dataset_selection.hpp`, `src/core/dataset_selection.cpp`, `tests/test_annex_e_select.cpp`); Table 11 15 scale bands with `msvs_denom >= 10,000,000 → 1` (`0 → 0`), `scale_bands`, `select_data_coverages` with optional 2D projection callback (WGS84 identity default), deterministic planar polygon boolean subtraction preserving interior holes (Eberly hole bridging + ear-clipping + convex half-plane difference), positive-area intersection only, deterministic ordering & `dataset_keys` first-selected deduplication, and read-only `SystemDatabase` wrapper defaulting to `ProductId::S101` + `primary == true`.
- Not in this close: Annex E Part 2 rendering/masking (`AssignMasks`/`RenderChartImage`), overscale indication (`OVERSC01`), overlay layers, network download / SECOM, S-57 / S-63, drawing or `mm_to_px` changes. No further case-id. Prior Closed tips stay Closed.

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 Annex E — Table 11 (Scale Bands) | 15 scale bands (index 1..15) defined by scale denominators (`22000` = 1:22,000; larger denominator = smaller scale): 1 `(∞, 10,000,000]`, 2 `(10,000,000, 3,500,000]`, 3 `(3,500,000, 1,500,000]`, 4 `(1,500,000, 700,000]`, 5 `(700,000, 350,000]`, 6 `(350,000, 180,000]`, 7 `(180,000, 90,000]`, 8 `(90,000, 45,000]`, 9 `(45,000, 22,000]`, 10 `(22,000, 12,000]`, 11 `(12,000, 8,000]`, 12 `(8,000, 4,000]`, 13 `(4,000, 3,000]`, 14 `(3,000, 2,000]`, 15 `(2,000, 1,000]`. |
| S-98 Ed 2.0.0 Annex E — `GetScaleBand(scale)` | Maps MSVS to initial scale band `1..15` (with boundary fix at `1:10,000,000`, Decision 2 below). |
| S-98 Ed 2.0.0 Annex E — `scaleBands(dataCoverage)` | Returns all bands `1..15` whose scale interval has positive-width intersection with `(minimumDisplayScale, optimumDisplayScale]` (missing `minimumDisplayScale` treated as `1:∞ = 0`). |
| S-98 Ed 2.0.0 Annex E — `SelectDataCoverages(collection, scale, viewport, projection)` | Loops `ScaleBand` downward from `GetScaleBand(scale)` to `1` while `viewport ≠ ∅`: for each coverage with `ScaleBand ∈ scaleBands(cov)` and positive-area `projection(cov) ∩ viewport`, adds it to `S` and subtracts `projection(cov)` from `viewport`. |
| S-98 Ed 2.0.0 §12.1.1 (non-ENC layers) | Non-ENC layers (S-102/S-104/S-111/S-124) have no mandated Annex E selection algorithm. |

Relation to Closed `IHO-SCAMIN-FILTER`: SCAMIN filters individual drawing instructions inside an **already loaded** dataset. Annex E selects which datasets to **load** before portrayal. Do **not** reopen SCAMIN, `IHO-S100-COVERAGE-SCALE`, or `IHO-S100-SYSDB-IMPORT`.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, CTest & module layout:** Case id = **`IHO-S100-ANNEX-E-SELECT`**; CTest = **`s100_annex_e_select`** (native `s100_tests s100_annex_e_select`, Ubuntu + Windows, MUST NOT SKIP, no Win O1 a/b, no new `viewer_*`, no `ci.yml` change). New Qt-free `s100_core` files: `include/s100/dataset_selection.hpp` and `src/core/dataset_selection.cpp` (plus `tests/test_annex_e_select.cpp`). Do **not** modify on-disk `SystemDatabase` formats (`index` / `coverages`). Failure face = bare CHECK / cmake `FATAL_ERROR`. |
| 2 | **Table 11 & `GetScaleBand(msvs_denom)` boundary fix:** Fix the S-98 Annex E pseudocode gap at `1:10,000,000` by mapping `scale <= 1:10,000,000` (**`msvs_denom >= 10,000,000`**) to **band `1`** (matching Table 11 Band 1 `(∞, 10,000,000]`). For `index = 2..15`, return `index` iff `optDenom[index] <= msvs_denom && msvs_denom < minDenom[index]`; for `0 < msvs_denom < 2,000` (including `<= 1,000`), return **`15`**. For `msvs_denom == 0`, return **`0`** (invalid). |
| 3 | **`scaleBands(min_denom, opt_denom)`:** Compare strictly by **scale** (larger denominator = smaller scale). If `!opt_denom.has_value() || *opt_denom == 0`, return empty. If `min_denom.has_value() && *min_denom > 0 && *min_denom <= *opt_denom` (empty/inverted interval), return empty. Otherwise let `eff_min = (min_denom && *min_denom > 0) ? *min_denom : +∞`. Include band `1` iff `eff_min > 10,000,000`. For `index = 2..15`, include `index` iff `min(eff_min, minDenom[index]) > max(*opt_denom, optDenom[index])` (positive-width overlap). Return bands sorted ascending (`1..15`). |
| 4 | **Projection callback & pure-C++17 polygon difference (with holes):** `select_data_coverages` accepts an optional 2D projection callback `std::function<Point(Point)>` defaulting to identity `(lon, lat) -> (lon, lat)` in WGS84 degrees. Implement deterministic planar polygon boolean subtraction (`remaining_viewport = remaining_viewport \ projected(coverage)`) in pure C++17 inside `s100_core` with **no** new third-party library dependencies and **no** Qt dependency. Both exterior rings and interior rings (**holes**) of `DataCoverage` polygons MUST be respected: a hole is **not** subtracted from `remaining_viewport`, so a smaller-scale coverage covering that hole in a lower band MUST still be selected. Require **positive-area** intersection (`area > eps`); touching only at an edge or vertex does not select a coverage. Stop early as soon as remaining viewport area `<= eps`. If a candidate record has empty `polygon` and valid positive-area `bounds`, treat `bounds` as a 4-vertex rectangle exterior ring. Must produce identical results on Ubuntu and Windows. |
| 5 | **Deterministic ordering & deduplication:** Sort eligible candidates deterministically before the band loop by `(record.key, source_rank, original_index)` (`DatasetFeature < CatalogueDataCoverage < CatalogueBoundingBox < DatasetBounds`). Within each band `b` from `initial_band` down to `1`, iterate in that order; each selected coverage records `{ record, matched_band = b, is_fallback = (b < initial_band) }`. Deduplicate `dataset_keys` in **first-selected order**. Also expose `initial_band` and `viewport_fully_covered` (true iff remaining viewport area `<= eps`). |
| 6 | **ENC-only default for `SystemDatabase` wrapper:** Provide both a pure `select_data_coverages(candidates, msvs_denom, viewport, projection)` function and a read-only `SystemDatabase` convenience entry (`select_datasets_for_viewport(db, viewport, msvs_denom, projection)`). The `SystemDatabase` entry defaults to **`ProductId::S101` + `record.primary == true`**; non-ENC products (S-102 / S-104 / S-111 / S-124) are excluded here and left to future overlay layers. |
| 7 | **Degenerate / invalid inputs:** `msvs_denom == 0`, invalid or zero-area viewport (`!bounds.valid`, `east <= west`, `north <= south`, or degenerate polygon with area `<= eps`), missing/zero `optimum_display_scale`, inverted scales (`min_denom <= opt_denom`), or zero-area coverage polygons must never crash; invalid MSVS or viewport returns an empty result (`coverages = {}`, `dataset_keys = {}`, `viewport_fully_covered = false`). |
| 8 | **Out of this tip:** Annex E Part 2 rendering/masking (`AssignMasks`, `RenderChartImage`, `RenderInstruction`, viewer integration), overscale indication (`OVERSC01` / `X1.3` / `SCLBR`), scale boundaries / no-data shading, overlay layers (S-102/S-104/S-111/S-124/S-412/S-411), network download / SECOM, S-57 / S-63, drawing or `mm_to_px` changes, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Table 11 & `GetScaleBand` boundaries:** Verify all 15 bands including exact boundaries `10,000,000 → 1`, `9,999,999 → 2`, `3,500,000 → 2`, `3,499,999 → 3`, ..., `22,000 → 9`, `21,999 → 10`, `2,000 → 14`, `1,999 → 15`, `1,000 → 15`, `500 → 15`, `20,000,000 → 1`, and `0 → 0` | MUST |
| 2 | **`scaleBands` rules:** Verify `min=180000 / opt=45000 → {7, 8}`, `min=180000 / opt=22000 → {7, 8, 9}`, missing `min` with `opt=45000 → {1..8}`, missing `opt → {}`, inverted `min <= opt → {}`, and `min=50,000,000 / opt=20,000,000 → {1}` | MUST |
| 3 | **Single-band full coverage early stop:** When a higher-scale coverage in `initial_band` fully covers the viewport, only that coverage is selected, `viewport_fully_covered == true`, and overlapping lower-band coverages are **not** selected | MUST |
| 4 | **Partial coverage Stage 3.b fallback:** When `initial_band` only covers part of the viewport, selection decrements `ScaleBand` and selects a lower-band coverage covering the remaining part (`is_fallback == true`, `matched_band < initial_band`); `dataset_keys` preserves deterministic first-selected order without duplicates | MUST |
| 5 | **Interior ring (hole) preservation:** When a higher-scale `DataCoverage` has an interior ring (hole) inside the viewport, the hole is **not** subtracted from the remaining viewport, and a smaller-scale coverage in a lower band covering the hole IS selected (`is_fallback == true`) | MUST |
| 6 | **Disjoint / edge-touching / degenerate inputs:** Coverages outside the viewport or touching only along an edge/vertex (zero-area intersection) are not selected; `msvs_denom == 0` and invalid/zero-area viewports return empty results without crashing | MUST |
| 7 | **End-to-end `SystemDatabase` integration:** Import a signed exchange set containing real S-101 sample `101AA00DS0003.000` (which has 2 `DataCoverage` polygons including one with an interior ring: `min=180000/opt=45000` and `min=180000/opt=22000`) plus a non-ENC dataset; `select_datasets_for_viewport` selects S-101 primary coverages accurately across scales (e.g. MSVS `22000` vs `45000`), excludes non-ENC and non-primary catalogue-bbox duplicates, and returns deterministic deduplicated `dataset_keys` | MUST |
| 8 | **Existing tests unchanged:** All existing native tests pass unchanged, including `s100_coverage_scale`, `s100_sysdb_import`, `s101_font_unit`, `s101_font_size`, `scamin_filter` | MUST |

---

## Out of this tip

- S-98 Annex E Part 2 rendering / masking (`AssignMasks`, `RenderChartImage`, `RenderInstruction`, viewer integration).
- Overscale indication (`OVERSC01`), scale boundary lines, no-data shading.
- Overlay layers (S-102 / S-104 / S-111 / S-124 switchable overlays; weather S-412; ice S-411).
- Network download, SECOM (IEC 63173-2).
- S-57 / S-63, encryption, permits.
- Any drawing change or `mm_to_px` change. No screenshot gate for this tip.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_annex_e_select` | native `s100_tests`; Ubuntu + Win; MUST NOT SKIP; no O1 a/b |
| existing native tests | unchanged |
| `viewer_*` | untouched |
| `.github/workflows/ci.yml` | no change |

---

## Failure face

Bare `CHECK` / `assert` / `cmake FATAL_ERROR`. Do **not** invent `ANNEXE-*` / `SELECT-*` failure codes or a second CTest name.
