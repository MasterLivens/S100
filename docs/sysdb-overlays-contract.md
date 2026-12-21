# S-98 §8.1.1 / §12.2 / §12.12: SystemDatabase multi-product non-ENC overlays (S-102 / S-104 / S-111 / S-124) (rev 1) (Open — IHO-S100-SYSDB-OVERLAYS)

Owner: SoftwareArchitecture (2026-12-21). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-SYSDB-OVERLAYS`**. CTests: **`s100_sysdb_overlays`** (native `s100_core`) + **`viewer_sysdb_overlays`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or `OVERLAYS-*` failure-face prefixes.

**Status: Open (2026-12-21, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`088f0904823b3444e7cb6735f0efb459009aa817`** (`IHO-S100-OVERSCALE-NODATA` formally Closed; CI [50717746454](https://github.com/MasterLivens/S100/actions/runs/50717746454) dual-green: Ubuntu 2026-12-21 11:01:13 Asia/Shanghai 55/55 / Windows 11:01:46 Asia/Shanghai 46/46 + 4 viewer tests). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-sysdb-overlays/BRIEF.md`. Add pure C++17 non-ENC overlay selection (`s100_core`) and `--sysdb` Qt viewer overlay rendering for S-102, S-104, S-111, and S-124 on top of the permanent S-101 ENC base layer, with per-product UI/CLI toggles, S-98 §12.2 display-scale filtering, per-`dataset_key` caching, S-104/S-111 time-frame propagation, and Day/Dusk/Night palette support, while keeping single-cell mode and all 9 existing `viewer_*` tests at zero regression.

---

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 §8.1.1 | S-101 ENC is the permanent base layer (cannot be turned off). Non-ENC products (S-102 Bathymetric Surface, S-104 Water Level, S-111 Surface Currents, S-124 Navigational Warnings) are independently toggleable overlays. |
| S-98 Ed 2.0.0 §12.2 | Non-ENC `minimumDisplayScale` / `maximumDisplayScale` define the intended display scale interval (`msvs_denom <= min_denom` when `min_denom` present; `msvs_denom >= max_denom` when `max_denom` present); when omitted, display by default on viewport intersection. Non-ENC data is **not** subject to Appendix E `AssignMasks`. |
| S-98 Ed 2.0.0 §12.12 | S-124 Navigational Warnings can be toggled independently; cancelled S-124 series must not be displayed (`SystemDatabase::coverages()` already excludes cancelled series). |
| S-98 Ed 2.0.0 §13.1 | S-104 and S-111 time-series datasets support frame/time selection via existing `--s104-frame`/`--s104-time`/`--s111-frame`/`--s111-time` and timeline controls. |

Relation to Closed tips: builds read-only on `SystemDatabase::coverages()`, existing single-product loaders/portrayal, and `--sysdb` viewer wiring. Do **not** alter `mm_to_px`, single-cell rendering, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-SYSDB-OVERLAYS`**. Pure C++17 Qt-free core module: `include/s100/sysdb_overlays.hpp` + `src/core/sysdb_overlays.cpp`, tested by native **`s100_sysdb_overlays`** (Ubuntu + Win, MUST NOT SKIP). Viewer integration in `src/viewer/` (`--sysdb` mode only), tested by offscreen Qt6 **`viewer_sysdb_overlays`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_sysdb_overlays$"` in `.github/workflows/ci.yml` next to `viewer_overscale_nodata`, keeping `-E "viewer_"` for legacy excluded viewer tests untouched). Failure face = bare CHECK / assert. |
| 2 | **Draw order, default visibility & UI/CLI toggles:** In `--sysdb` mode, draw bottom → top: (1) `NODTA`+`NODATA03` background; (2) S-101 ENC base layer (Annex E masks + `OVERSC01` + `CHGRD` scale boundary, **permanently ON**); (3) non-ENC overlays in fixed rank order **`S-102` → `S-104` → `S-111` → `S-124`** (all unmasked by S-101 Appendix E masks); (4) unclipped on-canvas HUD (`No ENC Available`, `X1.x`). All 4 non-ENC products default to **ON** (`true`). Provide toolbar checkboxes for `S-102`, `S-104`, `S-111`, `S-124` (no off toggle for S-101) plus CLI `--overlays-off <list>` and `--overlays-on <list>` accepting case-insensitive comma-separated tokens `s102`, `s104`, `s111`, `s124`, `all` (evaluated in CLI order). Passing `s101` to `--overlays-off` or any unknown token prints an error to `stderr` and exits `2`. |
| 3 | **Multi-coverage / multi-dataset selection, deduplication & deterministic ordering:** Core `select_sysdb_overlays(db_or_coverages, viewport, msvs_denom, visibility)` filters `db.coverages()` (already excluding cancelled series) to enabled non-ENC products (`S102`, `S104`, `S111`, `S124`) whose coverage intersects `viewport` and satisfies S-98 §12.2 (`min_denom > 0 => msvs_denom <= min_denom`; `max_denom > 0 => msvs_denom >= max_denom`; `msvs_denom == 0` skips scale filtering; absent/zero scale bounds match by default). Deduplicate by `dataset_key` (each qualifying dataset is selected once even if it has multiple matching coverage records), keep **all** qualifying distinct datasets, and sort deterministically by **`(product_draw_rank: S102 < S104 < S111 < S124, dataset_key ascending)`**. |
| 4 | **Overlay caching, S-104/S-111 time-frame propagation & Pick scope:** Cache loaded/portrayed non-ENC datasets per `dataset_key` (with negative cache for failed loads) so pan/zoom/toggle does not re-parse HDF5/GML or re-run Lua portrayal every frame. Reuse `--s104-frame`/`--s104-time`/`--s111-frame`/`--s111-time` and timeline sliders: changing the active frame/time updates all selected/cached S-104 (or S-111) datasets in `--sysdb` mode and re-portrays only that product. Keep `Pick` unchanged in this tip. |
| 5 | **Screenshot gate & required scenes:** Export env var = **`S100_VIEWER_SYSDB_OVERLAYS_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH`: (1) `overlays_all_on.png` (S-101 + non-ENC overlays ON); (2) `overlays_all_off.png` (`--overlays-off all`, S-101 base intact & overlays hidden); (3) `overlays_scale_filtered.png` (MSVS outside non-ENC `min/maxDisplayScale` hides overlay automatically); (4) `overlays_night_palette.png` (Night palette compatibility). Zero regression on all 9 existing `viewer_*` tests. |
| 6 | **Out of this tip:** S-98 Appendix D Water Level Adjustment (WLA) / S-102 Enhanced Safety Contour depth substitution, WMO S-411/S-412 decoders & catalogues, online download / SECOM, Part 16 Interoperability Catalogue XML parsing, single-cell path / `mm_to_px` changes, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Core product filter, viewport & §12.2 scale interval (`s100_sysdb_overlays`):** Excludes S-101 & cancelled series; filters by `OverlayVisibility` per product; intersects viewport; enforces `minimum_display_scale` (`msvs <= min`) and `maximum_display_scale` (`msvs >= max`); defaults to visible when scale bounds absent; skips scale check when `msvs == 0` | MUST |
| 2 | **Core deduplication & deterministic ordering (`s100_sysdb_overlays`):** Multiple matching coverages for the same `dataset_key` deduplicate to 1 entry; multiple distinct datasets per product all survive; output strictly ordered by `(S102 < S104 < S111 < S124, dataset_key ascending)` | MUST |
| 3 | **Viewer offscreen rendering & toggles (`viewer_sysdb_overlays`, Ubuntu + Win MUST NOT SKIP):** Imports S-101 + non-ENC fixtures into a temp `SystemDatabase` and verifies pixel differences for: (a) `overlays_all_on` vs `overlays_all_off` (overlays visible when ON, cleanly hidden when OFF while S-101 base remains); (b) MSVS outside non-ENC `min/maxDisplayScale` auto-hides the overlay; (c) Night palette renders cleanly; (d) `--overlays-off s101` / unknown token exits `2` | MUST |
| 4 | **Zero regression & screenshot gate:** All 9 existing `viewer_*` tests (Ubuntu) + 4 existing narrow-opened Windows `viewer_*` tests + all native `s100_core` tests pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_sysdb_overlays$`; SoftwareTester comparison screenshots verified before `APPROVE_PUSH` | MUST |

---

## Out of this tip

- S-98 Appendix D WLA & S-102 Enhanced Safety Contour depth substitution.
- WMO S-411 (ice) / S-412 (weather) catalogues & decoders.
- Online download / SECOM (IEC 63173-2), Part 16 Interoperability Catalogue XML.
- Single-cell path or `mm_to_px` changes.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_sysdb_overlays` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_sysdb_overlays` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_overscale_nodata` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent `OVERLAYS-*` failure codes or extra CTest names.
