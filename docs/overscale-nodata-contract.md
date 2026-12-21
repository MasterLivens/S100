# S-98 §12.4–§12.5: Overscale indication, OVERSC01, scale boundary & ENC no-data areas (rev 1) (Open — IHO-S100-OVERSCALE-NODATA)

Owner: SoftwareArchitecture (2026-12-21). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-OVERSCALE-NODATA`**. CTests: **`s100_overscale_nodata`** (native `s100_core`) + **`viewer_overscale_nodata`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or `OVERSCALE-*` failure-face prefixes.

**Status: Open (2026-12-21, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`9f8e0660e5623d604d054545d032a872fa19f83e`** (`IHO-S100-VIEWER-ANNEX-E` formally Closed; CI [50713464222](https://github.com/MasterLivens/S100/actions/runs/50713464222) dual-green: Ubuntu 2026-12-21 10:23:41 Asia/Shanghai 53/53 / Windows 10:25:09 Asia/Shanghai 45/45 + 3 viewer tests). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **before/after comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-overscale-nodata/BRIEF.md`. Add pure C++17 evaluation (`s100_core`) and `--sysdb` Qt viewer rendering for S-98 §12.4–§12.5 ENC scale and no-data safety indications: `NODTA` + `NODATA03` background with `"No ENC Available"`, Display Base `X1.x` overscale factor (`SCLBR`), stage 3.b fallback `OVERSC01` overscale pattern, and `> 3` scale-band jump boundary line (`CHGRD` 0.32 mm, priority 9, over-radar, VG `21030`), while keeping existing single-cell mode and all 8 existing `viewer_*` tests at zero regression.

---

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 §12.4 — Overscale Indication | Factor = `optimumDisplayScale / msvs_denom`. When `factor > 1` at ownship (if on screen) or screen center, display `X1.x` on screen as Display Base using color token `SCLBR`. |
| S-98 Ed 2.0.0 §12.4 — Overscale Pattern (`OVERSC01`) | Fill stage 3.b fallback coverages (`is_fallback == true`) whose `msvs_denom < maximumDisplayScale` with `OVERSC01` (`AreaFills/OVERSC01.xml` + `Symbols/OVERSC01P.svg`), respecting larger-scale dataset masks. Never apply `OVERSC01` to non-fallback larger-scale coverages. |
| S-98 Ed 2.0.0 §12.4 — Chart Scale Boundary | When adjacent/overlapping ENC `optimumDisplayScale` jumps across `> 3` Annex E Table 11 scale bands (`|band_a - band_b| > 3`), draw a `0.32 mm` solid line in `CHGRD`, display priority `9`, over-radar, Standard Display, viewing group `21030`, respecting larger-scale dataset masks. |
| S-98 Ed 2.0.0 §12.5.1 — ENC No Data Areas | Fill no-ENC areas with `NODTA` + `NODATA03` (`AreaFills/NODATA03.xml` + `Symbols/NODATA03P.svg`); display `"No ENC Available"` when `!selection.viewport_fully_covered`. |

Relation to Closed tips: builds read-only on `DatasetSelectionResult`, `DatasetMaskMap`, `mask_contains_point`, and `--sysdb` viewer wiring. Do **not** alter `mm_to_px`, font unit, single-cell rendering, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, CTests, module layout & CI policy:** Case id = **`IHO-S100-OVERSCALE-NODATA`**. Pure C++17 Qt-free core module: `include/s100/overscale_nodata.hpp` + `src/core/overscale_nodata.cpp`, tested by native **`s100_overscale_nodata`** (Ubuntu + Win, MUST NOT SKIP). Viewer integration in `src/viewer/` (`--sysdb` mode only), tested by offscreen Qt6 **`viewer_overscale_nodata`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_overscale_nodata$"` in `.github/workflows/ci.yml` next to `viewer_annex_e`, keeping `-E "viewer_"` for the legacy excluded viewer tests untouched). Support env var `S100_VIEWER_OVERSCALE_OUT_DIR=<dir>` to export comparison PNGs. **Drawing screenshot gate:** SoftwareTester MUST verify & attach comparison screenshots before `APPROVE_PUSH`. Failure face = bare CHECK / assert. |
| 2 | **Overscale `X1.x` sampling & formatting:** Core evaluator takes `DatasetSelectionResult`, `Bounds viewport`, `std::uint64_t msvs_denom`, and optional `std::optional<Point> ownship_pos`. Sample point = `*ownship_pos` when present and inside `viewport`, else viewport center `((west+east)/2, (south+north)/2)`. Governing coverage = first `SelectedCoverage` in `selection.coverages` order whose polygon (`rings[0]` exterior minus `rings[1..]` interior holes) contains the sample point (a point inside an interior hole naturally falls through to the underlying coverage). When `msvs_denom > 0`, governing coverage exists, and `opt_denom > msvs_denom`: `raw_factor = double(opt_denom) / double(msvs_denom)`, `is_overscale = true`; format via `tenths = std::max<long long>(11, std::llround(raw_factor * 10.0))`: if `tenths % 10 == 0` emit `"X" + std::to_string(tenths / 10)` (e.g. `2.0` → `"X2"`), else `"X" + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10)` (e.g. `1.333` → `"X1.3"`). When `opt_denom <= msvs_denom` or no coverage contains the sample point: `is_overscale = false`, empty label. |
| 3 | **`OVERSC01` trigger boundary & rendering layer:** A `SelectedCoverage` qualifies for `OVERSC01` **if and only if** `is_fallback == true` AND `record.maximum_display_scale.has_value() && *record.maximum_display_scale > 0 && msvs_denom < *record.maximum_display_scale`. Missing/zero `maximum_display_scale` does **not** trigger `OVERSC01` (do not fall back to `optimum_display_scale`). Non-fallback coverages never get `OVERSC01`. In `--sysdb` viewer, paint `OVERSC01` (`AreaFills/OVERSC01.xml` + `Symbols/OVERSC01P.svg`) over each qualifying coverage's polygon (exterior minus holes), **clipped by its dataset's `CoverageMask`**, layered **above** base/surface chart geometry and **below** over-radar text and HUD indicators. |
| 4 | **Chart scale boundary (`|band_a - band_b| > 3`) geometry, style & VG `21030`:** Use **solid `0.32 mm` line in `CHGRD`** (display priority `9`, over-radar, Standard Display, VG `21030`). For each `SelectedCoverage` with valid `optimum_display_scale > 0`, compute `opt_band = get_scale_band(*optimum_display_scale)`. For every unordered pair `(i, j)` in `selection.coverages` with `|opt_band(i) - opt_band(j)| > 3` (diff `== 3` does NOT trigger; diff `>= 4` DOES trigger) whose bounding boxes overlap or touch (tolerance `1e-9` deg), mark both participating coverages to emit their boundary rings tagged with `dataset_key` (deduplicated per coverage index). In `--sysdb` viewer, paint each emitted boundary clipped by its own dataset's `CoverageMask` (so any portion of a smaller-scale boundary obscured by a larger-scale dataset is automatically clipped out), suppressed when VG `21030` is hidden. |
| 5 | **No-data `NODATA03` & on-canvas HUD (`X1.x` / `No ENC Available`):** Enabled **only** in `--sysdb` mode (single-cell path untouched). Paint background with `NODTA` solid fill + tiled `AreaFills/NODATA03.xml` (`Symbols/NODATA03P.svg`) before datasets. Paint HUD last (unclipped, visible in `--snapshot` PNGs, Day/Dusk/Night palette-compatible): (a) when `has_no_data` (`!selection.viewport_fully_covered`), draw `"No ENC Available"` in top-left corner; (b) when `overscale.is_overscale`, draw `overscale.label` (`X1.x`) in top-right corner as Display Base (never hidden by VG toggles) in color token `SCLBR`. |
| 6 | **Out of this tip:** Multi-product overlay layers (S-102/S-104/S-111/S-124/S-412/S-411), "Larger scale data available" ownship navigation alert & graphical index (S-98 §12.4.4/§12.4.5), `NONHODAT`, online download/SECOM, S-57/S-63, `mm_to_px` or font-unit changes, single-cell rendering changes, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Core `X1.x` overscale evaluation (`s100_overscale_nodata`):** `factor == 1.0` / `< 1.0` produces `is_overscale == false`; `1:20000 @ 1:15000` → `"X1.3"`; `1:20000 @ 1:10000` → `"X2"`; tiny overscale (`opt > msvs` rounding to `1.0`) clamps to `"X1.1"`; interior hole at sample point falls through to underlying coverage; ownship inside viewport overrides screen center, ownship outside viewport falls back to screen center | MUST |
| 2 | **Core `OVERSC01` & `has_no_data` evaluation (`s100_overscale_nodata`):** Only `is_fallback == true` with `maximum_display_scale > msvs_denom` qualifies; missing/zero `maximum_display_scale` does NOT qualify; non-fallback coverage never qualifies; `has_no_data == !selection.viewport_fully_covered` | MUST |
| 3 | **Core scale boundary `> 3` bands (`s100_overscale_nodata`):** Overlapping/touching coverages with `|opt_band_a - opt_band_b| == 3` produce 0 boundaries; `== 4` emits boundary items tagged with `dataset_key`; disjoint non-touching coverages do not trigger | MUST |
| 4 | **Viewer offscreen rendering (`viewer_overscale_nodata`, Ubuntu + Win MUST NOT SKIP):** In `--sysdb` mode, verifies distinct rendered PNGs for: (a) `NODATA03` + `"No ENC Available"` on uncovered viewport; (b) `X1.x` HUD in `SCLBR` when overscaled vs absent when not overscaled; (c) `OVERSC01` pattern on stage 3.b fallback coverage clipped by larger-scale mask; (d) `CHGRD` scale boundary when band jump `> 3` (and hidden when VG `21030` is off) | MUST |
| 5 | **Zero regression & screenshot gate:** All 8 existing `viewer_*` tests (Ubuntu) + 3 existing narrow-opened Windows `viewer_*` tests + all native `s100_core` tests pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_overscale_nodata$`; SoftwareTester comparison screenshots verified before `APPROVE_PUSH` | MUST |

---

## Out of this tip

- Multi-product overlays (S-102 / S-104 / S-111 / S-124 / S-412 / S-411).
- "Larger scale data available" ownship alert / graphical index (S-98 §12.4.4 / §12.4.5), `NONHODAT`.
- Network download, SECOM, S-57 / S-63, `mm_to_px` or single-cell changes.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_overscale_nodata` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_overscale_nodata` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_annex_e` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent `OVERSCALE-*` failure codes or extra CTest names.
