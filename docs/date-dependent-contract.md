# S-98 §12.9 & S-100 Part 9a: Date-Dependent Features (rev 1) (Open — IHO-S100-DATE-DEPENDENT)

Owner: SoftwareArchitecture (2026-12-21). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-DATE-DEPENDENT`**. CTests: **`s100_date_dependent`** (native `s100_core`) + **`viewer_date_dependent`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or `DATE-*` failure-face prefixes.

**Status: Open (2026-12-21, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`cb9481d7d651d9a631f04cf575a192bdcea6905e`** (`IHO-S100-PICK-REPORT` formally Closed; CI [50806748612](https://github.com/MasterLivens/S100/actions/runs/50806748612) dual-green: Ubuntu 2026-12-21 21:07:44 Asia/Shanghai 63/63 / Windows 21:10:42 Asia/Shanghai 50/50 + 8 viewer tests = 58/58). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-date-dependent/BRIEF.md`. Evaluate `DrawingInstruction::time_state` (`Date` / `Time` / `DateTime` / `TimeValid` / `ClearTime`) across `build_chart_render_plan` and `--sysdb` Pick Reports (`fixedDateRange`, `periodicDateRange`, `S100_TruncatedDate`, year-wrapping periodic ranges, and all 8 `S100_IntervalType` closures), plus Qt Viewer viewing date / date range CLI & dialog, `Highlight date dependent` (VG `90022` / `CHDATD01`), and permanent `Display Not Real Time` HUD, with zero regression on all 63 existing CTests and `1280×800` cross-platform window sizing.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 §12.9 (`s98.txt` lines 423–434) | Date-dependent features (`fixedDateRange`, `periodicDateRange`) must not be displayed outside effective dates unless requested; mariner can select a single viewing date or viewing date range; when the selected date/range does not include current date, show a permanent chart indication beginning with `Display Not Real Time` and stating the selected date or range. |
| IHO S-100 Ed 5.2.0 Part 1 Tables 1-2 & 1-3 + Part 9a (`s100_5.2.0.txt` lines 1289–1361, 19040–19085) | `Date` / `Time` / `DateTime` set bounds for `TimeValid[:closure]` (default `closedInterval`); intervals accumulate with OR-semantics until `ClearTime`; supports all 8 `S100_IntervalType` closures (`closedInterval`, `openInterval`, `geLtInterval`, `gtLeInterval`, `geSemiInterval`, `gtSemiInterval`, `leSemiInterval`, `ltSemiInterval`) and `S100_TruncatedDate` (`YYYYMMDD`, `----MMDD`, `----MM--`, `YYYYMM--`, `YYYY----`, `------DD`, plus hyphenated ISO-8601 forms) including year-wrapping periodic ranges (`----1101`..`----0301`). |
| IHO S-164 Ed 1.0.0 (`DateDependentFeatures1/2/3`, `PeriodicDateRange1/2/3`) & S-101 PC `CHDATD01` | `ViewingGroup 90022` controls `Highlight date dependent` (`CHDATD01.svg`); hidden out-of-window features must not display `CHDATD01`. |

Relation to Closed tips: builds on `DrawingInstruction::time_state`, `build_chart_render_plan`, `compute_sysdb_pick_report`, and `--sysdb` Qt Viewer; `RenderPlanOptions::viewing_date` defaults to `Mode::Disabled` so all existing callers stay 100% unchanged. Do **not** alter `mm_to_px`, official `catalogues/` XML/SVG/Lua, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-DATE-DEPENDENT`**. Pure C++17 Qt-free core module: **`include/s100/date_dependent.hpp`** + **`src/core/date_dependent.cpp`**, integrated incrementally into `RenderPlanOptions` (`ViewingDateSpec viewing_date`, default `Mode::Disabled`) in `include/s100/dataset_render_plan.hpp` + `src/core/dataset_render_plan.cpp` (propagating automatically to `compute_sysdb_pick_report` active instructions). Native CTest: **`s100_date_dependent`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_date_dependent`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_date_dependent$"` in `.github/workflows/ci.yml` next to `viewer_sysdb_pick_report`). Failure face = bare `CHECK` / `assert`. |
| 2 | **Temporal evaluation & `CHDATD01` suppression semantics:** `CalendarDate { int year, month, day; }` with strict Gregorian validation (leap years included). `ViewingDateSpec { Mode::Disabled | Mode::SingleDate | Mode::DateRange, start, end }`. Empty/no `TimeValid` intervals = always visible; 1+ intervals = visible iff **at least one** interval intersects `[V, V]` or `[V_start, V_end]` (OR-semantics). Supports all 8 `S100_IntervalType` closures, both 8-char and hyphenated `S100_TruncatedDate` encodings, UTC calendar date extraction from `DateTime`, year-wrapping periodic intervals (`begin > end` within a calendar year), and Feb 29 leap/non-leap handling. When a date-dependent feature is culled by viewing date, its `CHDATD01` (VG `90022`) instruction must also be suppressed (even if emitted after `ClearTime` on the same feature). |
| 3 | **CLI flags, defaults & validation:** `--view-date <YYYY-MM-DD>` (sets `SingleDate`, or range start with `--view-date-end`), `--view-date-end <YYYY-MM-DD>` (`DateRange`), `--ref-date <YYYY-MM-DD>` (deterministic current-date override for HUD testing), `--highlight-date-dependent` / `--no-highlight-date-dependent` (toggles VG `90022`). Defaults: `ViewingDateSpec::Disabled` when `--view-date` is omitted and VG `90022` (`Highlight date dependent`) OFF by default so all 13 existing `viewer_*` tests have zero pixel regression. Validation (print error to `stderr` and exit **`2`**): invalid `<YYYY-MM-DD>` syntax or non-existent calendar date, `--view-date-end` without `--view-date`, `view_date_end < view_date`, or conflicting `--highlight-date-dependent` + `--no-highlight-date-dependent`. |
| 4 | **`Display Not Real Time` HUD formatting, placement, palette & anti-widening UI:** Displayed permanently on `MapWidget` iff `is_date_adjusted(view_date, ref_date)` is `true` (`mode != Disabled` and `ref_date` not in `[start, end]`); hidden when real-time or `Disabled`. **Exact frozen HUD strings** (en-dash `–`, English Title-case 3-letter month `Jan`..`Dec` matching WLA HUD): Single date = `Display Not Real Time – Display is based on date DD Mon YYYY`; Date range = `Display Not Real Time – Display is based on viewing date range from DD Mon YYYY to DD Mon YYYY`. **Placement:** painted last, unclipped, **top-center** of `MapWidget` (`y = 8 px`), clear of top-left `No ENC Available`, top-right `X1.x` `SCLBR`, bottom-left WLA HUD (`hud_bl`), and right-hand 320px `pick_panel`. **Palette:** Day/Dusk/Night palette-aware (`UIBCK`/`NODTA` fill, `CHBLK` text, `SCLBR` border; Night HUD average luma `< 60`, no bright white blocks). **Anti-widening UI:** do **not** add wide text inputs to the top single-row toolbar; expose interactive viewing-date / `Highlight date dependent` controls via a menu action / lightweight modal `QDialog` so `QMainWindow` stays strictly **`1280×800`** on Ubuntu & Windows. |
| 5 | **Screenshot gate & required 4 scenes:** Export env var = **`S100_VIEWER_DATE_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly `1280×800`): (1) `date_realtime.png` (`--view-date == --ref-date` inside effective window: feature visible, NO `Display Not Real Time` HUD); (2) `date_adjusted_hidden.png` (`--view-date != --ref-date` outside effective window: feature hidden + pixel diff vs scene 1, top-center `Display Not Real Time – Display is based on date ...` HUD visible); (3) `date_range_highlight.png` (adjusted `--view-date`/`--view-date-end` overlapping seasonal/fixed feature + `--highlight-date-dependent`: feature + `CHDATD01` visible, `Display Not Real Time – Display is based on viewing date range from ... to ...` HUD visible); (4) `date_night_palette.png` (Night palette with `Display Not Real Time` HUD: dark low-luma HUD `< 60`, legible text, `1280×800` unchanged). Zero regression on all 13 existing `viewer_*` tests. |
| 6 | **Out of this tip:** WLA Option 3 (route schedule), route-checking / look-ahead alerts, S-98 §13.2 gridded time-series auto-selection, S-124 NAVWARN management panel, S-411/S-412, SECOM, editing `catalogues/` or `mm_to_px`, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Core interval parsing & temporal coincidence (`s100_date_dependent`):** Fixed ranges across all 8 `S100_IntervalType` closures; periodic `S100_TruncatedDate` (`----MMDD`, `--MM-DD`, `----MM--`, `YYYYMM--`, `YYYY----`, `------DD`, year-wrapping `----1101`..`----0301`, Feb 29 leap/non-leap); `DateTime` UTC date extraction; multi-interval OR accumulation & `ClearTime` reset; single viewing date vs viewing date range overlap | MUST |
| 2 | **Core HUD formatting & pipeline integration (`s100_date_dependent`):** `is_date_adjusted` & `format_not_real_time_hud` return empty when real-time / range covers `ref_date` and exact S-98 §12.9 strings when adjusted; `build_chart_render_plan` culls out-of-window instructions (incrementing `filtered_inactive_count`) including suppressed feature `CHDATD01`; `compute_sysdb_pick_report` excludes out-of-window date-dependent features while keeping in-window ones pickable | MUST |
| 3 | **Viewer offscreen rendering, HUD & CLI validation (`viewer_date_dependent`, Ubuntu + Win MUST NOT SKIP):** Verifies `1280×800` consistent snapshot sizing across all 4 scenes, pixel diff between `date_realtime` and `date_adjusted_hidden`, top-center `Display Not Real Time` HUD in single-date and date-range modes, `CHDATD01` under `--highlight-date-dependent`, Night HUD luma `< 60`, and invalid/conflicting CLI flags exiting `2` | MUST |
| 4 | **Zero regression & screenshot gate:** All 63 existing CTests (including all 13 existing `viewer_*` tests on Ubuntu and 8 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_date_dependent$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_date_dependent` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_date_dependent` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_sysdb_pick_report` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent `DATE-*` failure codes or extra CTest names.
