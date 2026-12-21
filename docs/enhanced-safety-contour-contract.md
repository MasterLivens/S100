# S-98 Appendix D-1: Enhanced Safety Contour (S-102 depth replacement & safety contour generation) (rev 1) (Open — IHO-S100-ENHANCED-SAFETY-CONTOUR)

Owner: SoftwareArchitecture (2026-12-21). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-ENHANCED-SAFETY-CONTOUR`**. CTests: **`s100_enhanced_safety_contour`** (native `s100_core`) + **`viewer_enhanced_safety_contour`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or `ESC-*` failure-face prefixes.

**Status: Open (2026-12-21, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`5900103b95f576bbe897c871e8bc44553c109552`** (`IHO-S100-SYSDB-OVERLAYS` formally Closed; CI [50720909163](https://github.com/MasterLivens/S100/actions/runs/50720909163) dual-green: Ubuntu 2026-12-21 11:27:11 Asia/Shanghai 57/57 / Windows 11:29:06 Asia/Shanghai 47/47 + 5 viewer tests). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-enhanced-safety-contour/BRIEF.md`. Implement S-98 Ed 2.0.0 Appendix D-1 Enhanced Safety Contour (ESC): pure C++17 rectangular-grid nearest-neighbor safety contour edge generation + vertical-datum check + §12.2 scale gating (`s100_core`), and `--sysdb` Qt viewer integration with default-ON ESC, S-101 depth-feature suppression strictly inside active S-102 coverage bounds, user safety contour control, and S-102 coverage boundary rendering, while keeping single-cell mode and all 10 existing `viewer_*` tests at zero regression.

---

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 §8.1.1 & Appendix D-1 (lines 144–145, 514, 1111–1148) | ECDIS must support Enhanced Safety Contour (ESC) from S-102 bathymetry grids. ESC is **enabled by default**. |
| S-98 Appendix D-1 items 4–6, 8–12 | Nearest-neighbor rectangular grid cells (regardless of `interpolationType`); select shared edges where adjacent valid cells straddle `safety_contour_m`, plus dataset-boundary / undefined-neighbor edges where valid cell `depth <= safety_contour_m`; suppress S-101 `DepthArea`, `DredgedArea`, `DepthContour`, `QualityOfBathymetricData` (and their safety contours, shallow-water patterns, CATZOC patterns, dredged depth text, and contour labels) inside S-102 coverage while leaving areas outside S-102 untouched; skip ESC where vertical datums differ; obey §12.2 `min/maxDisplayScale`; outline S-102 coverage with `DEPWL`. |

Relation to Closed tips: builds read-only on `CoverageGrid`, `SystemDatabase`, `select_sysdb_overlays` (§12.2 scale filtering), and `--sysdb` viewer wiring. Do **not** alter `mm_to_px`, official `catalogues/` XML files, single-cell rendering, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-ENHANCED-SAFETY-CONTOUR`**. Pure C++17 Qt-free core module: `include/s100/enhanced_safety_contour.hpp` + `src/core/enhanced_safety_contour.cpp`, tested by native **`s100_enhanced_safety_contour`** (Ubuntu + Win, MUST NOT SKIP). Viewer integration in `src/viewer/` (`--sysdb` mode only), tested by offscreen Qt6 **`viewer_enhanced_safety_contour`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_enhanced_safety_contour$"` in `.github/workflows/ci.yml` next to `viewer_sysdb_overlays`). Failure face = bare CHECK / assert. |
| 2 | **ESC toggle, safety contour UI/CLI & defaults:** ESC defaults to **ON (`true`)** in `--sysdb` mode (active whenever S-102 overlay is enabled and ESC is ON). Default safety contour = **`30.0` m** (matching S-101 PC 2.0.0 `SafetyContour` default). Toolbar controls (`--sysdb` mode only; hidden in single-cell mode): checkbox **`ESC`** (default checked) + double spinbox **`Safety Contour (m)`** (`0.0`–`500.0`, step `0.5`, default `30.0`). CLI: `--no-esc`, `--esc`, and `--safety-contour <meters>` (finite `>= 0.0`; invalid/negative/NaN prints error to `stderr` and exits `2`). |
| 3 | **S-102 overlap scope:** Keep interactive `"OVERLAP"` text & producer-priority picker **out of this tip**. In core, expose deterministic overlap detection (`has_s102_overlap`) and take shallowest depth (`min(depth)`) when merging same-cell multi-grid overlap within a dataset. |
| 4 | **S-101 suppression stage, feature identification & vertical-datum check:** Suppress inside active ESC-eligible S-102 coverage rectangles at `--sysdb` paint time (without mutating S-101 `Dataset` or single-cell rendering) by subtracting active ESC S-102 coverage rectangles from the `QPainter` clip path (`Qt::IntersectClip` composed with Annex E `CoverageMask` clip) for S-101 instructions whose `Feature::code` is in `{DepthArea, DredgedArea, DepthContour, QualityOfBathymetricData}` (covering their areas, safety contours, shallow-water patterns, CATZOC patterns, dredged depth text, and depth contour labels). Outside S-102 coverage, S-101 depth features remain 100% intact. Vertical datum check: core accepts optional `s101_sounding_datum` and `s102_vertical_datum`; if **both** are present and differ, `datum_compatible = false` and ESC/suppression is skipped for that pair. |
| 5 | **Edge generation & missing `DEPWL` color-token policy:** Core `compute_enhanced_safety_contour(grid, safety_contour_m)` treats each valid regular-grid cell `(row, col)` as a nearest-neighbor rectangle `[x - dx/2, x + dx/2] × [y - dy/2, y + dy/2]` (shallow/unsafe `depth <= safety_contour_m`, deep/safe `depth > safety_contour_m`), emitting: (a) interior shared edges straddling `safety_contour_m`; (b) dataset-boundary or undefined-neighbor edges where valid cell `depth <= safety_contour_m`; (c) `coverage_bounds` and safe/unsafe cell classification geometry for future alarm reuse. **Do NOT edit official XML files in `catalogues/`.** Draw Enhanced Safety Contour in **`DEPSC` solid `0.64 mm`**. For the S-102 coverage boundary (`DEPWL` is absent from both S-101 PC 2.0.0 and S-102 PC 3.0.0 `colorProfile.xml`): look up `"DEPWL"` in the active palette first, and when absent **explicitly fall back to existing palette token `"DEPSC"`** (present in Day / Dusk / Night profiles) with solid width **`0.32 mm`**. |
| 6 | **Screenshot gate & required scenes:** Export env var = **`S100_VIEWER_ESC_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH`: (1) `esc_on_default.png` (ESC ON: S-101 depth features suppressed inside S-102, intact outside, `0.64 mm` ESC contour + `0.32 mm` coverage boundary); (2) `esc_off.png` (`--no-esc`: S-101 depth features restored, ESC absent); (3) `esc_contour_changed.png` (different `--safety-contour` shifts contour); (4) `esc_night_palette.png` (Night palette compatibility). Zero regression on all 10 existing `viewer_*` tests. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Core edge selection & boundary/undefined-neighbor rules (`s100_enhanced_safety_contour`):** Interior shared edge selected iff straddling `safety_contour_m`; dataset boundary edge & undefined-neighbor edge selected iff valid cell `depth <= safety_contour_m`; deep-only boundary edges not selected; safe/unsafe classification matches | MUST |
| 2 | **Core suppression predicate, datum check & §12.2 scale gate (`s100_enhanced_safety_contour`):** `is_esc_suppressed_s101_feature` returns `true` for `DepthArea`/`DredgedArea`/`DepthContour`/`QualityOfBathymetricData` and `false` for non-depth features (e.g. `LandArea`, `BuoyLateral`); mismatched vertical datums disable ESC; MSVS outside S-102 §12.2 `min/maxDisplayScale` disables ESC | MUST |
| 3 | **Viewer offscreen rendering (`viewer_enhanced_safety_contour`, Ubuntu + Win MUST NOT SKIP):** Verifies pixel differences for: (a) ESC ON (default) vs `--no-esc` (S-101 depth suppressed inside S-102, intact outside); (b) changing `--safety-contour` changes rendered contour; (c) Night palette renders cleanly; (d) invalid `--safety-contour` exits `2` | MUST |
| 4 | **Zero regression & screenshot gate:** All 10 existing `viewer_*` tests (Ubuntu) + 5 existing narrow-opened Windows `viewer_*` tests + all native `s100_core` tests pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_enhanced_safety_contour$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Out of this tip

- Water Level Adjustment (S-104 WLA, time options, WLA permanent indication — next candidate slice).
- Interactive S-102 `"OVERLAP"` producer-priority UI, safety-contour navigation alarms (MSC.530(106) 11.4.3).
- WMO S-411 / S-412, online download / SECOM, Part 16 IC XML.
- Editing official `catalogues/` XML, single-cell path, or `mm_to_px`.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_enhanced_safety_contour` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_enhanced_safety_contour` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_sysdb_overlays` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent `ESC-*` failure codes or extra CTest names.
