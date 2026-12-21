# S-98 Appendix D-2: Water Level Adjustment (WLA Option 1 & Option 2, S-102 ∩ S-104) (rev 1) (Open — IHO-S100-WATER-LEVEL-ADJUSTMENT)

Owner: SoftwareArchitecture (2026-12-21). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-WATER-LEVEL-ADJUSTMENT`**. CTests: **`s100_water_level_adjustment`** (native `s100_core`) + **`viewer_water_level_adjustment`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or `WLA-*` failure-face prefixes.

**Status: Open (2026-12-21, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`4692d83c3ba09df02aed573aa97d7c6cf87a7cd8`** (`IHO-S100-ENHANCED-SAFETY-CONTOUR` formally Closed; CI [50736774128](https://github.com/MasterLivens/S100/actions/runs/50736774128) dual-green: Ubuntu 2026-12-21 13:43:04 Asia/Shanghai 59/59 / Windows 13:45:03 Asia/Shanghai 48/48 + 6 viewer tests). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-water-level-adjustment/BRIEF.md`. Implement S-98 Ed 2.0.0 Appendix D-2 Water Level Adjustment (WLA, default OFF) supporting Option 1 (single UTC time) and Option 2 (UTC time period `[from, to]`): pure C++17 core (`s100_core`) + incremental S-104 `verticalDatum` read + `--sysdb` Qt viewer integration driving ESC recomputation on `s102_depth + min(s104_wl)` over `S-102 ∩ S-104`, dashed `DEPWL`→`DEPSC` WLA boundary, permanent HUD indication, and `setSystemDatabase` cache cleanup, while keeping single-cell mode and all 11 existing `viewer_*` tests at zero regression.

---

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 §8.1.1 & Appendix D-2 (lines 144–145, 514, 1149–1243) | ECDIS must support Water Level Adjustment (WLA) using S-102 + S-104 over `S-102 ∩ S-104` after S-102 depth replacement. **WLA must default to OFF** and be easily turned off at any time. |
| Option 1 & Option 2 temporal & shallowest-safety rules | Option 1 (single UTC time): if no exact frame, take minimum (shallowest) of bracketing adjacent frames; reject if time outside S-104 time range. Option 2 (UTC period `[from, to]`): take minimum across all frames inside `[from, to]` plus immediately preceding and following bracketing frames; reject if S-104 time range does not cover `[from, to]`. For each S-102 cell intersecting S-104 cells, `adjusted_depth = s102_depth + min(s104_wl)`; non-intersecting S-102 cells stay unadjusted. |
| Vertical datum, §12.2 scale, boundary & permanent indication | Skip WLA and display `"Incompatible vertical datums"` when S-102 & S-104 vertical datums are both present and differ; obey §12.2 `min/maxDisplayScale`; outline adjusted area with `DEPWL`; when WLA is active, recompute ESC from adjusted depths and show permanent indication `WLA HH:MM DD Mon YYYY` (Option 1) or `WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY` (Option 2). |

Relation to Closed tips: builds on `WaterLevelDataset`, `CoverageGrid`, `compute_enhanced_safety_contour`, `select_sysdb_overlays`, and `--sysdb` viewer wiring; adds optional `vertical_datum` to `WaterLevelDataset` (backward-compatible). Do **not** alter `mm_to_px`, official `catalogues/` XML, single-cell rendering, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-WATER-LEVEL-ADJUSTMENT`**. Pure C++17 Qt-free core module: `include/s100/water_level_adjustment.hpp` + `src/core/water_level_adjustment.cpp` + incremental optional `std::optional<int> vertical_datum` on `WaterLevelDataset` (`include/s100/water_level.hpp` + `src/core/hdf5_s104.cpp`), tested by native **`s100_water_level_adjustment`** (Ubuntu + Win, MUST NOT SKIP). Viewer integration in `src/viewer/` (`--sysdb` mode only, also clearing `sysdb_overlay_cache_`, `sysdb_overlay_failed_keys_`, `esc_cache_`, and WLA cache in `MapWidget::setSystemDatabase`), tested by offscreen Qt6 **`viewer_water_level_adjustment`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_water_level_adjustment$"` in `.github/workflows/ci.yml` next to `viewer_enhanced_safety_contour`). Failure face = bare CHECK / assert. |
| 2 | **CLI options, validation & `--sysdb` toolbar UI:** Default state = **OFF** (`WlaMode::Off`). CLI options: `--no-wla` (default), `--wla-time <iso_utc>` (Option 1), `--wla-from <iso_utc>` + `--wla-to <iso_utc>` (Option 2). Validation (print error to `stderr` and exit `2`): mixing `--wla-time` with `--wla-from`/`--wla-to`, providing only one of `--wla-from`/`--wla-to`, malformed ISO-8601 UTC timestamp, or `from > to`. Toolbar (`--sysdb` mode only; hidden in single-cell mode): compact WLA mode control (`Off` / `Time` / `Period`, default `Off`) + UTC time input(s) allowing immediate one-click turn-off. |
| 3 | **WLA ON while ESC OFF:** When WLA is ON and ESC is ON, WLA feeds the adjusted S-102 grid (`adjusted_depth = s102_depth + min(s104_wl)` inside `S-102 ∩ S-104`) into `compute_enhanced_safety_contour`, draws the WLA coverage boundary, and shows the permanent WLA HUD. When WLA is ON and ESC is OFF (`--no-esc`), WLA still evaluates against active `S-102 ∩ S-104`, draws the WLA coverage boundary, and shows the permanent WLA HUD (or datum/time-range warning), while ESC contour generation & S-101 depth suppression remain OFF. |
| 4 | **WLA boundary styling (`DEPWL` fallback) & permanent HUD:** **Do NOT edit official XML files in `catalogues/`.** WLA boundary line: look up `"DEPWL"` in the active palette first, falling back to `"DEPSC"` (Day/Dusk/Night compatible), drawn as **`0.32 mm` dashed (`Qt::DashLine`)** to distinguish visually from the solid `0.32 mm` ESC S-102 boundary. Permanent WLA HUD: painted last, unclipped, in the **bottom-left corner** (clear of top-left `No ENC Available` and top-right `X1.x` `SCLBR` HUD), Day/Dusk/Night palette-compatible (`CHBLK` text on subtle `NODTA`/`UIBCK` badge; `SCLBR` accent for warnings). Exact strings (UTC, English 3-letter month): Option 1 = `WLA HH:MM DD Mon YYYY`; Option 2 = `WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY`; datum mismatch = `Incompatible vertical datums`; time out of range = `WLA unavailable: time out of range`. |
| 5 | **Screenshot gate & required scenes:** Export env var = **`S100_VIEWER_WLA_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH`: (1) `wla_off.png` (WLA OFF default + ESC ON baseline); (2) `wla_option1.png` (`--wla-time`: shifted ESC, dashed WLA boundary, bottom-left `WLA HH:MM DD Mon YYYY` HUD); (3) `wla_option2_period.png` (`--wla-from`/`--wla-to`: shallowest-across-period ESC + `WLA from ... to ...` HUD); (4) `wla_night_palette.png` (Night palette compatibility). Zero regression on all 11 existing `viewer_*` tests. |
| 6 | **Out of this tip:** WLA Option 3 (route plan integration), S-101 feature attribute substitution & Pick Report `[S-102]`/`[WLA ...]` formatting (lines 1244–1277), voyage recording, MSC.530(106) alarms, interactive S-104 producer priority picker, WMO S-411/S-412, SECOM, Part 16 IC XML, editing `catalogues/` XML or `mm_to_px`, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Core Option 1 & Option 2 temporal + spatial shallowest math (`s100_water_level_adjustment`):** Default OFF returns unadjusted; Option 1 exact frame & midpoint bracketing take min(adjacent); Option 2 period includes interior + immediately preceding & following frames and takes min; time/period outside S-104 range rejects WLA with out-of-range status; `S-102 ∩ S-104` cells get `s102_depth + min(s104_wl)` while non-intersecting S-102 cells stay unadjusted; adjusted grid shifts `compute_enhanced_safety_contour` edges accurately | MUST |
| 2 | **Core datum gate, §12.2 scale gate, overlap detection & HUD formatting (`s100_water_level_adjustment`):** Mismatched vertical datums disable WLA and report `"Incompatible vertical datums"`; MSVS outside S-104 §12.2 `min/maxDisplayScale` excludes S-104 from WLA; overlapping S-104 sets `has_s104_overlap = true`; Option 1 & Option 2 format exact S-98 UTC strings (`WLA HH:MM DD Mon YYYY` / `WLA from ... to ...`); S-104 HDF5 `verticalDatum` read works while keeping missing-datum fixtures valid | MUST |
| 3 | **Viewer offscreen rendering & CLI validation (`viewer_water_level_adjustment`, Ubuntu + Win MUST NOT SKIP):** Verifies pixel differences for: (a) `wla_off` vs `wla_option1` (shifted ESC + dashed WLA boundary + bottom-left HUD); (b) `wla_option2_period` (shallowest period ESC + `WLA from ... to ...` HUD); (c) Night palette compatibility; (d) invalid/conflicting `--wla-*` CLI flags exit `2` | MUST |
| 4 | **Zero regression & screenshot gate:** All 11 existing `viewer_*` tests (Ubuntu) + 6 existing narrow-opened Windows `viewer_*` tests + all native `s100_core` tests pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_water_level_adjustment$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Out of this tip

- WLA Option 3 (route plan integration), Pick Report `[S-102]`/`[WLA ...]` formatting, voyage recording, MSC.530(106) alarms.
- Interactive S-104 producer priority UI, WMO S-411/S-412, SECOM, Part 16 IC XML.
- Editing official `catalogues/` XML, single-cell path, or `mm_to_px`.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_water_level_adjustment` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_water_level_adjustment` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_enhanced_safety_contour` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent `WLA-*` failure codes or extra CTest names.
