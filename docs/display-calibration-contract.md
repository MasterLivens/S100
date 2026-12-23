# S-98 §19.3–§19.6: ECDIS Display Calibration, Colour Differentiation Test Diagram & BLKADJ01/CHKSYM01 Verification (rev 1) (Open — IHO-S100-DISPLAY-CALIBRATION)

Owner: SoftwareArchitecture (2026-12-23). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-DISPLAY-CALIBRATION`**. CTests: **`s100_display_calibration`** (native `s100_core`) + **`viewer_display_calibration`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-23, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`2d2a6b231f7d88835e950eb735860e235335368a`** (`IHO-S100-ALERTS-ROUTE-CHECK` formally Closed; CI [51287775321](https://github.com/MasterLivens/S100/actions/runs/51287775321) dual-green: Ubuntu 2026-12-23 16:38:57 Asia/Shanghai 79/79 / Windows 16:39:50 Asia/Shanghai 58/58 + 16 viewer tests = 74/74). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-display-calibration/BRIEF.md`. Add pure C++17 Qt-free read-only `ColorProfiles/colorProfile.xml` parsing (Day/Dusk/Night `srgb` + `cie xyL`), S-98 §19.6.2 20-square Colour Differentiation Test Diagram matrix & verification (4 backgrounds `DEPVS`/`DEPDW`/`LANDA`/`NODTA` × 6 foreground diagonals `DEPSC`/`NINFO`/`ADINF`/`TRFCD`/`RADLO`/`RESBL`), `BLKADJ01` (`20 mm`/`12 mm`, `BKAJ1`/`BKAJ2`) black-level contrast & `CHKSYM01` (`5.0 mm × 5.0 mm`, `CHBLK`/`OUTLW`) physical size verification with PC revision metadata and deterministic text output; wire opt-in into Qt6 Viewer (`--calibration-mode <off|color-test|blkadj|full>`, `--dump-calibration`, `Ctrl+Shift+K`) with Fusion-styled dark panel + `QSplitter` relayout and zero regression on all 79 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 §19.6.2 | Colour Differentiation Test Diagram: 20 numbered squares (`1..20`) filled with 4 official PC background tokens (`DEPVS`: `3,5,11,15,18,20`; `DEPDW`: `1,7,8,10,13,19`; `LANDA`: `6,14,17`; `NODTA`: `2,4,9,12,16`) crossed by `0.64 mm` (min `2 px`) diagonals in 6 foreground tokens (`DEPSC`: `3,10,17`; `NINFO`: `5,8,14,16`; `ADINF`: `12,15,19`; `TRFCD`: `1,9,11`; `RADLO`: `4,6,13,18`; `RESBL`: `2,7,20`), coloured strictly from official `colorProfile.xml` Day/Dusk/Night palettes. |
| IHO S-98 Ed 2.0.0 §19.3 / §19.6.5 | Black-Level Adjustment symbol `BLKADJ01.svg` (`20 mm × 20 mm` `BKAJ1` outer frame, `12 mm × 12 mm` `BKAJ2` inner square) for bridge brightness/contrast verification (especially Night). |
| IHO S-98 Ed 2.0.0 §19.6.1 | Symbol Size Check `CHKSYM01.svg` (`5.0 mm × 5.0 mm`, `CHBLK`/`OUTLW`) physical size check + Portrayal Catalogue version/revision & asset availability reporting. |

Relation to Closed tips: reads `catalogues/S-101/PC_2.0.0/ColorProfiles/colorProfile.xml` and `Symbols/{BLKADJ01,CHKSYM01}.svg` strictly read-only. Do **not** alter `catalogues/`, `mm_to_px`, `pick.*`, `sysdb.*`, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-DISPLAY-CALIBRATION`**. Pure C++17 Qt-free core module: **`include/s100/display_calibration.hpp`** + **`src/core/display_calibration.cpp`**. Native CTest: **`s100_display_calibration`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_display_calibration`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_display_calibration$"` in `.github/workflows/ci.yml` right next to `viewer_alerts_route_check`). Failure face = bare `CHECK` / `assert`. `catalogues/`, `mm_to_px`, `pick.*`, and `sysdb.*` are strictly read-only/untouched. |
| 2 | **Pure C++17 official `colorProfile.xml` loader (`display_calibration.hpp/.cpp`):** Namespace-tolerant `load_color_profile(const std::filesystem::path& xml_path, ColorProfile& out, LoadError* err)` and `load_color_profile_for_pc(const std::filesystem::path& pc_root, ColorProfile& out, LoadError* err)` resolving `ColorProfiles/colorProfile.xml`. Stores `CalibrationRgb { uint8_t r, g, b }`, optional `CalibrationCie { double x, y, L }`, and per-palette maps for `Day`, `Dusk`, and `Night` with token lookup helper (`find_color(palette, token)`). Never hardcodes fake fallback colours for official S-101 tokens. |
| 3 | **Pure C++17 20-square matrix, `BLKADJ01`/`CHKSYM01` verifier & text report (`display_calibration.hpp/.cpp`):** `colour_differentiation_squares()` returns the exact static 20-square S-98 §19.6.2 table (`1..20`, `5×4` layout, exact background counts `6+6+3+5=20` and foreground counts `3+4+3+3+4+3=20`). `build_display_calibration_report(const std::filesystem::path& pc_root, const std::string& palette_name, double dpi = 96.0, DisplayCalibrationReport& out, LoadError* err)` evaluates all 20 squares (resolved `bg_rgb`/`fg_rgb`, CIE `L` if present, relative luminance delta & sRGB Euclidean distance, `distinguishable` flag), verifies `BLKADJ01.svg` & `CHKSYM01.svg` presence and `BKAJ1`/`BKAJ2`/`CHBLK`/`OUTLW` RGB + `BKAJ2 vs BKAJ1` luminance contrast, computes read-only expected pixel dimensions at `dpi` (`BLKADJ01` `20.0 mm`/`12.0 mm`, `CHKSYM01` `5.0 mm × 5.0 mm`, diagonal `0.64 mm` with `min 2 px` floor — without touching global `mm_to_px`), records PC product/version & `colorProfile.xml` path, and formats deterministic text via `format_display_calibration_text(...)`. |
| 4 | **Qt6 Viewer opt-in CLI, Night panel & cross-platform layout lock (`src/viewer/main.cpp`):** Validated opt-in CLI flags (invalid mode or bad args → `stderr` + exit code **`2`**): `--calibration-mode <off|color-test|blkadj|full>` (default `off`), `--dump-calibration` (prints deterministic `format_display_calibration_text(...)` to `stdout` and exits `0`). Opt-in viewport rendering draws the `5×4` 20-square S-98 §19.6.2 diagram (`color-test`/`full`) and `BLKADJ01` (`20 mm`/`12 mm` `BKAJ1`/`BKAJ2`) + `CHKSYM01` (`5.0 mm` `CHBLK`/`OUTLW`) ruler card (`blkadj`/`full`) live-coloured from `colorProfile.xml` for Day/Dusk/Night. Collapsible right-side `Display Calibration` panel is **default hidden** (zero regression on all 21 existing `viewer_*` tests), toggleable via **`Ctrl+Shift+K`**, fixed width `<= 320 px` (`320 px`), Day/Dusk/Night palette-aware. **Mandatory cross-platform layout rule (from `24dcc5f`/`2d2a6b2`):** apply `QStyleFactory::create("Fusion")` to the panel & all children with explicit dark stylesheet/`QPalette`, and invoke `split->setSizes(...)` immediately + via `QTimer::singleShot(0, ...)` on `setVisible(true)` so Windows Night panel stays right-aligned with mean luma **`< 60`** on the first push. **Do not** widen `QMainWindow` beyond **`1280×800`** on Ubuntu or Windows. |
| 5 | **Screenshot gate, required 4 scenes & scope boundary:** Export env var = **`S100_VIEWER_CALIBRATION_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly **`1280×800`**): (1) `cal_default_off.png` (default `--calibration-mode off`, hidden panel, zero overlay, zero-regression baseline); (2) `cal_color_test_day.png` (`--calibration-mode color-test` + Day palette: 20-square diagram + right panel, clear pixel diff vs scene 1); (3) `cal_full_dusk.png` (`--calibration-mode full` + Dusk palette: 20-square diagram + `BLKADJ01` + `CHKSYM01` + Dusk colours, clear pixel diff vs scene 2); (4) `cal_full_night.png` (`--calibration-mode full` + Night palette: Night colours + `BLKADJ01` black-level card + dark panel mean luma `< 60`, `1280×800` unchanged). Zero regression on all **79** existing CTests. Out of scope: S-164 external Chart 1 Exchange Set (`10100AACH1WOO`), S-57 Dual-Fuel Chart 1, hardware ICC/DDC-CI calibration drivers. Next after this slice remains **TBD**. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Official `colorProfile.xml`, 20-square matrix & `BLKADJ01`/`CHKSYM01` (`s100_display_calibration`):** Verifies Day/Dusk/Night parsing of `catalogues/S-101/PC_2.0.0/ColorProfiles/colorProfile.xml` (`srgb` + `cie xyL`), 20-square exact mapping (`1..20`, bg `6+6+3+5=20`, fg `3+4+3+3+4+3=20`), distinct RGBs across Day/Dusk/Night and non-zero fg/bg separation for all 20 squares + `BKAJ1`/`BKAJ2`, `BLKADJ01.svg` & `CHKSYM01.svg` existence, `5.0 mm`/`20.0 mm`/`12.0 mm`/`0.64 mm (min 2 px)` DPI dimension calculations, and deterministic `format_display_calibration_text(...)` | MUST |
| 2 | **Viewer offscreen rendering, CLI validation & Night luma (`viewer_display_calibration`, Ubuntu + Win MUST NOT SKIP):** Invalid `--calibration-mode` exits **`2`** with `stderr`; `--dump-calibration` prints deterministic report to `stdout` and exits `0`; all 4 exported scenes are strictly `1280×800` with verified pixel diffs (`diff12 > 0`, `diff23 > 0`, `diff34 > 0`) and Night panel mean luma `< 60` | MUST |
| 3 | **Zero regression & screenshot gate:** All **79** existing CTests (including all 21 existing `viewer_*` tests on Ubuntu and 16 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_display_calibration$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_display_calibration` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_display_calibration` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_alerts_route_check` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
