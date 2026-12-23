# S-98 §12.10 IMO Presentation Elements & §12.11 ECDIS Legend (rev 1) (Open — IHO-S100-IMO-LEGEND)

Owner: SoftwareArchitecture (2026-12-23). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-IMO-LEGEND`**. CTests: **`s100_imo_legend`** (native `s100_core`) + **`viewer_imo_legend`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-23, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`3024624b7ea4980150c62231eabb4bc8d7f85e65`** (`IHO-S100-NAVWARN-MGMT` formally Closed; CI [51238864769](https://github.com/MasterLivens/S100/actions/runs/51238864769) dual-green: Ubuntu 2026-12-23 11:38:55 Asia/Shanghai 69/69 / Windows 11:39:34 Asia/Shanghai 53/53 + 11 viewer tests = 64/64). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-imo-legend/BRIEF.md`. Add pure C++17 Qt-free geometry/layout for S-98 §12.10 IMO mandatory presentation elements (`SCALEB10` 1 NM at `> 1:80,000`, `SCALEB11` 10 NM at `<= 1:80,000`, `NORTHAR1` top-left inner clear of scale bar, adaptive `CHBLK` graticule, Display Mode indication) and S-98 §12.11 Table 9 ECDIS Legend extraction & formatting (depth/height units, display scale/overscale, temporal & safety-contour CATZOC + non-bathy quality, meta-feature vertical datums merged with S-102/S-104, WGS84, safety depth, selected vs displayed safety contour, WLA method, `VALMAG RYRMGV (VALACM)` magnetic variation, active ENC edition/update dates, projection, and collapsible non-ENC metadata), wired opt-in into Qt6 Viewer (`--imo-elements`, `--graticule`, `--legend`, `--legend-pos`, `--legend-expand`, `--dump-legend`, `Ctrl+L`) with zero regression on all 69 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 §12.10.1 (Table 1 / Table 6) | Mandatory Display Base scale bar along left edge, bottom-justified, 3 mm in from left border: `SCALEB10` (1 NM = 1852 m) when scale `> 1:80,000` (`denom < 80000`), `SCALEB11` (10 NM = 18,520 m) when scale `<= 1:80,000` (`denom >= 80000`). Viewing Group `11030`, Display Plane `OverRadar`, Priority `27`. |
| IHO S-98 Ed 2.0.0 §12.10.2 (Table 2 / Table 7) | Mandatory Display Base north arrow `NORTHAR1` (VG `11040`, `OverRadar`, Priority `27`) in top-left corner on the inner side of (clear of) the scale bar even if the scale bar spans the full height; rotated to true north for non-North-Up orientations. |
| IHO S-98 Ed 2.0.0 §12.10.3 & §12.10.4 | Optional graticule uses colour token `CHBLK` (palette-aware across Day/Dusk/Night); Display Mode indication (`Display Base` / `Standard` / `Other` / `All`) shown as Display Base indication. |
| IHO S-98 Ed 2.0.0 §12.11.1–§12.11.3 (Table 4 / Table 9) | On-demand ECDIS Legend for a mariner-selected position (default viewport centre): depth/height units (`metres`), display scale + overscale, `QualityOfBathymetricData` (CATZOC with temporal worst-case & safety-contour intersection rules) & `QualityOfNonBathymetricData`, `SoundingDatum`/`VerticalDatumOfData` meta-features (never feature-level `verticalDatum`) merged with active S-102/S-104 vertical datums (collapsed when all match), `WGS84`, safety depth, selected & displayed safety contour (both quoted when different), WLA method, `MagneticVariation` as `VALMAG RYRMGV (VALACM)`, active ENC base edition/issue date & latest update number/date, display projection, and optional collapsible non-ENC product metadata. |

Relation to Closed tips: builds on `Dataset`, `SystemDatabase`, `ViewingDateSpec` (`date_dependent.hpp`), `WaterLevelAdjustment` / `EnhancedSafetyContour`, and `--sysdb` Qt Viewer; references existing `catalogues/S-101/PC_2.0.0/Symbols/{SCALEB10,SCALEB11,NORTHAR1}.svg` read-only. Do **not** alter `mm_to_px`, official `catalogues/` XML/SVG/Lua, `pick.hpp`/`pick.cpp`, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-IMO-LEGEND`**. Pure C++17 Qt-free core module: **`include/s100/imo_legend.hpp`** + **`src/core/imo_legend.cpp`**. Native CTest: **`s100_imo_legend`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_imo_legend`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_imo_legend$"` in `.github/workflows/ci.yml` right next to `viewer_navwarn_mgmt`). Failure face = bare `CHECK` / `assert`. |
| 2 | **Pure C++17 §12.10 IMO presentation layout & graticule (`imo_legend.hpp/.cpp`):** `compute_imo_elements_layout(display_scale_denom, viewport_bounds, viewport_w_px, viewport_h_px, px_per_mm, heading_deg = 0.0, display_mode_label = "Standard") -> ImoElementsLayout`: selects `SCALEB10` (`1852 m`) iff `display_scale_denom < 80000`, else `SCALEB11` (`18520 m`); computes vertical pixel length at viewport scale, bottom-justified along left edge with `left_margin_px = 3.0 * px_per_mm`; places `NORTHAR1` in top-left corner strictly on the inner side of (clear of) the scale bar (`north_arrow_x_px > bar_x_px + bar_half_width_px`) even when the scale bar spans full viewport height; `north_arrow_rotation_deg = -heading_deg`. `compute_graticule_grid(viewport_bounds, target_lines = 6) -> GraticuleGrid` picks an adaptive clean DMS/degree step (`1'`, `2'`, `5'`, `10'`, `15'`, `30'`, `1°`, `2°`, `5°`, `10°`, `15°`, `30°`) and emits non-cluttered meridian/parallel coordinates with `DD°MM'N/S/E/W` labels. |
| 3 | **Pure C++17 §12.11 ECDIS Legend builder & formatter (`imo_legend.hpp/.cpp`):** `build_ecdis_legend(const LegendInput& in) -> EcdisLegend` + `format_ecdis_legend_text(const EcdisLegend& legend, bool expand_non_enc) -> std::string`. Extracts all 12 mandatory Table 9 fields at `query_pos`: depth/height units (`metres`), display scale + overscale status, `QualityOfBathymetricData` CATZOC (filtering temporal attributes by `viewing_date`, worst-case if multiple valid, and selecting the feature intersecting `selected_safety_contour_m` when multiple depth-scoped features overlap) + `QualityOfNonBathymetricData`, vertical datum strictly from `SoundingDatum` / `VerticalDatumOfData` meta-features (ignoring feature-level `verticalDatum`) combined with active S-102/S-104 vertical datums (collapsed to a single shared value when all match), `WGS84`, safety depth, selected & displayed safety contour (quoting both whenever displayed differs from selected), WLA method, `MagneticVariation` formatted as `VALMAG RYRMGV (VALACM)` (e.g. `4°15W 1990 (8'E)`), active ENC base edition/issue date & latest update number/date, and display projection. Compact mode (`expand_non_enc == false`) hides non-ENC detail rows; expanded mode (`expand_non_enc == true`) includes non-ENC product metadata (S-102/S-104/S-111/S-124). |
| 4 | **Qt6 Viewer CLI, palette-awareness & anti-widening lock (`src/viewer/main.cpp`):** Opt-in CLI flags (invalid `--legend-pos` syntax or out-of-range lat `[-90, 90]` / lon `[-180, 180]`, or missing flag value → `stderr` + exit code **`2`**): `--imo-elements` (draws `SCALEB10`/`SCALEB11`, `NORTHAR1`, and Display Mode indicator on `MapWidget`), `--graticule` (draws `CHBLK` graticule lines + subtle edge labels on `MapWidget`), `--legend` (opens collapsible right-side `ECDIS Legend` panel on launch; **default hidden** so all 16 existing `viewer_*` tests have zero pixel regression; toggleable via `Ctrl+L`; fixed width `320 px`), `--legend-pos <lat>,<lon>` (defaults to viewport centre), `--legend-expand` (expands non-ENC section; also toggleable in panel), and `--dump-legend <path>` (writes deterministic `format_ecdis_legend_text` to file). All §12.10 symbols and graticule resolve colours from the active Day/Dusk/Night colour table (`CHGRD`/`SCLBR`/`SNDG1`/`SNDG2`/`CHBLK`, never hard-coded bright white on Night); Night `ECDIS Legend` panel mean luma **`< 60`**. **Do not** add toolbar widgets that widen `QMainWindow` beyond **`1280×800`** on Ubuntu or Windows. |
| 5 | **Screenshot gate, required 4 scenes & scope boundary:** Export env var = **`S100_VIEWER_IMO_LEGEND_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly **`1280×800`**): (1) `imo_large_scale_legend.png` (large scale `> 1:80,000` with `--imo-elements --legend`: `SCALEB10` 1 NM + `NORTHAR1` + Display Mode + Legend panel); (2) `imo_small_scale_graticule.png` (small scale `<= 1:80,000` with `--imo-elements --graticule`: `SCALEB11` 10 NM + `NORTHAR1` + `CHBLK` graticule, clear pixel diff vs scene 1); (3) `imo_legend_expanded_wla.png` (`--imo-elements --legend --legend-expand` with ESC/WLA active: WLA method, selected vs displayed safety contour, S-102/S-104 vertical datum); (4) `imo_night_palette.png` (Night palette with `--imo-elements --graticule --legend`: Night panel mean luma `< 60`, Night palette symbols/`CHBLK`, legible text, `1280×800` unchanged). Zero regression on all **69** existing CTests. Out of scope: S-98 Appendix C Update Status Reports (S-128), §12.12 Manual/Auto Update Review (`CHRVID01`/`CHRVDEL1`), Chart 1 & `BLKADJ01` (§19.5), route-corridor filtering, WLA Option 3, S-411/S-412, SECOM. Next after this slice remains **TBD**. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **§12.10 layout & graticule (`s100_imo_legend`):** `1:79,999` → `SCALEB10` (1 NM = 1852 m) and `1:80,000` → `SCALEB11` (10 NM = 18,520 m); 3 mm left margin & `NORTHAR1` non-overlap geometry even at full-height scale bar; adaptive graticule spacing across scales | MUST |
| 2 | **§12.11 Legend extraction & formatting (`s100_imo_legend`):** Depth/height units (`metres`), display scale + overscale, CATZOC temporal worst-case & safety-contour intersection selection, `QualityOfNonBathymetricData`, `SoundingDatum`/`VerticalDatumOfData` (ignoring feature-level `verticalDatum`), S-102/S-104 vertical datum collapse vs separate listing, selected vs displayed safety contour quoting, `MagneticVariation` `VALMAG RYRMGV (VALACM)` formatting, active ENC edition/update/issue dates, and compact vs expanded non-ENC formatting | MUST |
| 3 | **Viewer offscreen rendering, CLI validation & Night luma (`viewer_imo_legend`, Ubuntu + Win MUST NOT SKIP):** Invalid `--legend-pos` exits **`2`**; `--dump-legend` emits all mandatory Table 9 fields and reflects `--legend-expand`; all 4 exported scenes are strictly `1280×800` with verified pixel diff (scene 1 vs 2) and Night panel mean luma `< 60` | MUST |
| 4 | **Zero regression & screenshot gate:** All **69** existing CTests (including all 16 existing `viewer_*` tests on Ubuntu and 11 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_imo_legend$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_imo_legend` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_imo_legend` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_navwarn_mgmt` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
