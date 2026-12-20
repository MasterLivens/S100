# S-98 Annex E: rendering masks `AssignMasks` (rev 1) (Closed — IHO-S100-ANNEX-E-MASKS)

Owner: SoftwareArchitecture (2026-12-20). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-ANNEX-E-MASKS`**. CTest: **`s100_annex_e_masks`** — do **not** invent a second CTest name or `MASKS-*` / `ANNEXEMASK-*` failure-face prefixes.

**Status: Closed / Done (2026-12-20)** — Eng tip-truth on `main` is **`83ac90e91fe54e432df8fd9781efb85e904e80ac`**. Eng CI [50633925865](https://github.com/MasterLivens/S100/actions/runs/50633925865) dual-green (Ubuntu 2026-12-20 21:57:58 Asia/Shanghai, 51/51 Passed / Windows 21:57:42 Asia/Shanghai, 44/44 Passed + 2 viewer tests; `s100_annex_e_masks` Passed on both). Open `1ffc173` / Open CI [50631521833](https://github.com/MasterLivens/S100/actions/runs/50631521833) dual-green. Base before Open `93a261f` (`IHO-S100-ANNEX-E-SELECT` Closed). Next: **TBD** (do **not** invent). This Closed docs commit is local until Tester gates that SHA; do **not** treat Eng CI `50633925865` as a test of the later Closed docs SHA. Formal Closed is after this Closed docs commit is on `main` and its Close CI is dual-green.

**Planner BRIEF:** `/workspace/research/iho-s100-annex-e-masks/BRIEF.md`. Given the selected `DataCoverage` records from `SelectDataCoverages`, compute per-coverage and per-dataset obscuring masks per S-98 Ed 2.0.0 Annex E `AssignMasks` inside pure C++17 `s100_core`. **This tip computes masks only; it does not implement `RenderChartImage`, `RenderInstruction`, viewer clipping/masking, overscale indication, or overlay layers.**

---

## Slice close — IHO-S100-ANNEX-E-MASKS 2026-12-20

**Status: Closed / Done** (docs close after Eng tip-truth).

- Evidence: `origin/main` `83ac90e`; Eng CI [50633925865](https://github.com/MasterLivens/S100/actions/runs/50633925865) Ubuntu+Win dual-green; native `s100_annex_e_masks` Passed on both. Open tip `1ffc173` / Open CI [50631521833](https://github.com/MasterLivens/S100/actions/runs/50631521833) dual-green.
- Landed: pure C++17 Qt-free `s100_core` module (`include/s100/dataset_masks.hpp`, `src/core/dataset_masks.cpp`, internal shared planar polygon header `src/core/planar_poly_internal.hpp`, `tests/test_annex_e_masks.cpp`); `assign_masks` overloads for `std::vector<SysdbCoverageRecord>` and `DatasetSelectionResult` (unused `viewport` omitted), missing/zero `minimumDisplayScale` = `1:∞` ordering & strict `eff_min(cov) > eff_min(obs)` obscuration, positive-area intersection only, projected hole-preserving `MaskPolygon` list with per-dataset deduplicated union and exact union helpers (`mask_contains_point`, `mask_union_area`), preserving `dataset_selection.hpp` API & behavior unchanged.
- Not in this close: `RenderChartImage`/`RenderInstruction` viewer clipping/masking, overscale indication (`OVERSC01`), overlay layers, network download / SECOM, S-57 / S-63, drawing or `mm_to_px` changes. No further case-id. Prior Closed tips stay Closed.

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 Annex E — Rendering Algorithm / `AssignMasks` | First step of the Rendering Algorithm consumes the output of the Dataset Loading Algorithm (`SelectDataCoverages`) and assigns an obscuring mask to each `DataCoverage` and each selected dataset. |
| S-98 Ed 2.0.0 Annex E — `AssignMasks` Steps 1–2 | Collect all `DataCoverage` records from the selected datasets into `dataCoverages` and sort them by `minimumDisplayScale` from **smallest scale to largest scale** (`sortedCoverages`). |
| S-98 Ed 2.0.0 Annex E — `AssignMasks` Step 3 | For each `dataCoverage`, initialize `dataCoverage.mask` empty; for each `obscuringCoverage` with `obscuringCoverage != dataCoverage`, `scale(dataCoverage) < scale(obscuringCoverage)`, and non-empty `projection(polygon(dataCoverage)) ∩ projection(polygon(obscuringCoverage))`, union `projection(polygon(obscuringCoverage))` into `dataCoverage.mask`. |
| S-98 Ed 2.0.0 Annex E — `AssignMasks` Step 4 | For each dataset, initialize `dataset.mask` empty and union `dataCoverage.mask` across all `DataCoverage` records belonging to that dataset. |
| S-98 Ed 2.0.0 Annex E — Scale convention | Scale attributes store positive denominators (`22000` = 1:22,000; larger denominator = smaller scale). Missing `minimumDisplayScale` is treated as `1:∞` (smallest possible scale). |

Relation to Closed tips: builds read-only on `DatasetSelectionResult` / `SysdbCoverageRecord` from `IHO-S100-ANNEX-E-SELECT` and `IHO-S100-COVERAGE-SCALE`. Do **not** reopen `IHO-S100-ANNEX-E-SELECT`, `IHO-S100-COVERAGE-SCALE`, `IHO-S100-SYSDB-IMPORT`, `IHO-S101-FONT-UNIT`, `IHO-S101-FONT-SIZE`, or `IHO-SCAMIN-FILTER`.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, CTest & module layout:** Case id = **`IHO-S100-ANNEX-E-MASKS`**; CTest = **`s100_annex_e_masks`** (native `s100_tests s100_annex_e_masks`, Ubuntu + Windows, MUST NOT SKIP, no Win O1 a/b, no new `viewer_*`, no `ci.yml` change). New pure C++17 Qt-free `s100_core` files: **`include/s100/dataset_masks.hpp`** and **`src/core/dataset_masks.cpp`** (plus **`tests/test_annex_e_masks.cpp`**). Shared internal planar polygon helpers may be factored into a non-public header under `src/core/` without changing `dataset_selection.hpp` behavior or public API. **No** new third-party geometry libraries, **no** Qt dependency, **no** on-disk `SystemDatabase` format changes. Failure face = bare CHECK / cmake `FATAL_ERROR`. |
| 2 | **Scale ordering & missing `minimumDisplayScale`:** Define `eff_min(cov) = (cov.minimum_display_scale && *cov.minimum_display_scale > 0) ? *cov.minimum_display_scale : +∞` (consistent with Annex E `1:∞` for undefined `minimumDisplayScale`). Larger `eff_min` = smaller scale. Sort `sortedCoverages` deterministically from **smallest scale to largest scale** by `(eff_min descending [missing/+∞ first], record.key ascending, source_rank ascending, original_index ascending)`. Strict comparison `scale(dataCoverage) < scale(obscuringCoverage)` holds iff **`eff_min(dataCoverage) > eff_min(obscuringCoverage)`**: (a) a coverage with missing/zero `minimumDisplayScale` IS obscured by any overlapping coverage with a finite positive `minimumDisplayScale`; (b) two coverages both missing `minimumDisplayScale` do **not** obscure each other; (c) two coverages with equal finite `minimumDisplayScale` (even with different `optimumDisplayScale`) do **not** obscure each other. Coverage identity (`dataCoverage != obscuringCoverage`) is by input coverage instance (`original_index`), not dataset key. |
| 3 | **Positive-area intersection only:** Reuse the positive-area planar intersection rule from `IHO-S100-ANNEX-E-SELECT`: `obscuringCoverage` obscures `dataCoverage` iff `area(proj(dataCoverage) ∩ proj(obscuringCoverage)) > area_eps`. Disjoint coverages and coverages touching only along a shared edge or vertex (zero-area intersection) do **not** obscure each other. If a coverage record has empty `polygon` and valid positive-area `bounds`, treat `bounds` as a 4-vertex rectangle exterior ring. Zero-area or degenerate coverage polygons never obscure anything and produce an empty mask without crashing. |
| 4 | **Mask representation & exact union semantics:** Represent `CoverageMask` as a deterministic list of projected `MaskPolygon` footprints (`struct MaskPolygon { std::vector<Ring> rings; };` where `rings[0]` is exterior and `rings[1..]` are interior holes, already projected via `ProjectionFn`, default WGS84 identity) whose geometric union defines the mask. When `obscuringCoverage` obscures `dataCoverage`, append `proj(polygon(obscuringCoverage))` to `dataCoverage.mask.polygons` in sorted obscuring order. For each dataset (`DatasetMask`), form `dataset.mask` as the union of its per-coverage masks, deduplicating identical obscuring coverage instances (`original_index`) while preserving deterministic order. Provide two exact union query helpers in `dataset_masks.hpp`: `bool mask_contains_point(const CoverageMask& mask, Point projected_point)` (true iff `projected_point` lies inside the solid area of at least one `MaskPolygon`) and `double mask_union_area(const CoverageMask& mask)` (exact planar area of the geometric union of `mask.polygons`, accounting for overlaps and subtracting interior holes). Preserve deterministic `dataset_masks` ordering (first-appearance `dataset_key` order) plus a `find_dataset_mask(dataset_key)` lookup helper. |
| 5 | **Interior rings (holes):** Interior rings (holes) MUST be respected on both `dataCoverage` and `obscuringCoverage`. A hole in `obscuringCoverage` is **not** solid obscuring area: (a) a smaller-scale coverage lying strictly inside that hole has zero-area intersection and is **not** masked; (b) projected holes are preserved in `MaskPolygon::rings[1..]`, so `mask_contains_point` returns `false` inside the hole and `mask_union_area` excludes the hole area; (c) if another strictly larger-scale obscuring coverage covers that hole, the union mask DOES cover the hole (`mask_contains_point == true`). Similarly, holes in `dataCoverage` are excluded when testing positive-area intersection. |
| 6 | **Unused `viewport` parameter:** Annex E `AssignMasks(dataSets, viewport, projection)` does not use `viewport` in its body. Omit the unused `viewport` parameter from the core C++17 API and do **not** clip masks to a viewport. Expose two clean overloads: `assign_masks(const std::vector<SysdbCoverageRecord>& coverages, const ProjectionFn& projection = {})` and `assign_masks(const DatasetSelectionResult& selection, const ProjectionFn& projection = {})`. Must produce identical deterministic results on Ubuntu and Windows. |
| 7 | **Out of this tip:** `RenderChartImage`, `RenderInstruction`, viewer clipping/masking or drawing changes, overscale indication (`OVERSC01` / `X1.3` / `SCLBR`), scale boundary lines, no-data shading, overlay layers (S-102/S-104/S-111/S-124/S-412/S-411), network download / SECOM, S-57 / S-63, `mm_to_px` changes, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Disjoint & edge-touching coverages:** Non-overlapping coverages and coverages touching only along a shared edge or vertex (zero-area intersection) produce empty `coverage_masks` and empty `dataset_masks` (`empty() == true`, `mask_union_area == 0`) | MUST |
| 2 | **Scale ordering & one-way obscuration:** When a smaller-scale coverage (larger `minimum_display_scale` denominator, e.g. `180000`) overlaps a larger-scale coverage (e.g. `45000`), only the smaller-scale coverage receives the larger-scale coverage's projected footprint as its mask; the larger-scale coverage's mask is empty; `coverage_masks` is sorted smallest-to-largest scale (`eff_min` descending) | MUST |
| 3 | **Equal & missing `minimumDisplayScale`:** Overlapping coverages with equal `minimum_display_scale` (even with different `optimum_display_scale`) do **not** obscure each other; a coverage with missing/zero `minimum_display_scale` (`1:∞`) sorts first and IS obscured by an overlapping coverage with finite positive `minimum_display_scale`, while two coverages both missing `minimum_display_scale` do not obscure each other | MUST |
| 4 | **Multi-coverage dataset union & overlap accounting:** When one dataset has multiple coverages obscured by different or overlapping larger-scale coverages, `dataset_masks` for that `dataset_key` equals the exact geometric union of its per-coverage masks (`mask_union_area` does not double-count overlapping obscuring footprints, and identical obscuring instances are deduplicated) | MUST |
| 5 | **Interior ring (hole) preservation:** When an obscuring larger-scale coverage has an interior ring (hole): (a) a point inside the hole is not masked (`mask_contains_point == false`) and `mask_union_area` excludes the hole area; (b) a smaller-scale coverage lying strictly inside the hole receives an empty mask; (c) if a second strictly larger-scale coverage covers the hole, the union mask contains a point inside the hole (`mask_contains_point == true`) | MUST |
| 6 | **Projection callback & degenerate inputs:** A non-identity 2D `ProjectionFn` (e.g. affine scale/offset) transforms both intersection tests and output `MaskPolygon` coordinates into projected space; empty input, empty-polygon records with valid `bounds`, and zero-area/degenerate polygons never crash | MUST |
| 7 | **End-to-end `select_datasets_for_viewport` → `assign_masks` integration:** Run `select_datasets_for_viewport` over a `SystemDatabase` containing real S-101 sample `101AA00DS0003.000` (2 coverages with `min=180000`, one with an interior ring) plus an overlapping coverage at a different `minimum_display_scale`, then pass the `DatasetSelectionResult` to `assign_masks(selection)` and verify expected coverage/dataset masks and that `101AA00DS0003.000`'s two equal-`min` coverages do not obscure each other | MUST |
| 8 | **Existing tests unchanged:** All existing native tests pass unchanged, including `s100_annex_e_select`, `s100_coverage_scale`, `s100_sysdb_import`, `s101_font_unit`, `s101_font_size`, `scamin_filter` | MUST |

---

## Out of this tip

- `RenderChartImage`, `RenderInstruction`, viewer clipping or mask rendering (future drawing tips require Tester before/after screenshots).
- Overscale indication (`OVERSC01`), scale boundary lines, no-data shading.
- Overlay layers (S-102 / S-104 / S-111 / S-124 switchable overlays; weather S-412; ice S-411).
- Network download, SECOM (IEC 63173-2).
- S-57 / S-63, encryption, permits.
- Any drawing change or `mm_to_px` change. No screenshot gate for this tip.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_annex_e_masks` | native `s100_tests`; Ubuntu + Win; MUST NOT SKIP; no O1 a/b |
| existing native tests | unchanged |
| `viewer_*` | untouched |
| `.github/workflows/ci.yml` | no change |

---

## Failure face

Bare `CHECK` / `assert` / `cmake FATAL_ERROR`. Do **not** invent `MASKS-*` / `ANNEXEMASK-*` failure codes or a second CTest name.
