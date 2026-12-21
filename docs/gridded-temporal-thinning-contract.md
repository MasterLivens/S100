# S-98 §13.1 / Appendix G & §13.2: Gridded Thinning (S-111) & Temporal Variation (S-104 / S-111) (rev 1) (Open — IHO-S100-GRIDDED-TEMPORAL-THINNING)

Owner: SoftwareArchitecture (2026-12-21). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-GRIDDED-TEMPORAL-THINNING`**. CTests: **`s100_gridded_temporal_thinning`** (native `s100_core`) + **`viewer_gridded_temporal_thinning`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-21, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`26e19312eaa111abbf2669917059014fa0ec2bc7`** (`IHO-S100-DATE-DEPENDENT` formally Closed; CI [50813100618](https://github.com/MasterLivens/S100/actions/runs/50813100618) dual-green: Ubuntu 2026-12-21 21:43:43 Asia/Shanghai 65/65 / Windows 21:44:41 Asia/Shanghai 51/51 + 9 viewer tests = 60/60). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-gridded-temporal-thinning/BRIEF.md`. Upgrade `--sysdb` S-111 surface-current portrayal from fixed `kS111ArrowStride = 2` to scale-adaptive S-98 §13.1 / Appendix G gridded thinning (`n = fix(Lsmax / (Rmax * D)) + 1` with row-major max-symbol seed `(x0, y0)`), add HDF5 `timeRecordInterval` reading and S-98 §13.2 gridded time-series selection (immediately preceding frame in range, suppression before `t_first` and at/after `t_last + discrimination_interval`), and wire `--display-time` and `--s111-rmax` into `--sysdb` Qt Viewer with zero regression on legacy `portray_current` / `set_active_time` and all 65 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 §13.1 & Appendix G (`s98.txt` lines 630–634, 1349–1382) | Regularly gridded discrete symbols (S-111 arrows) thin adaptively with display scale: `D` = grid cell diagonal (mm) at `1:MSVS`, `Lsmax` = largest symbol length (mm), `Rmax` = max ratio (default `0.5`). If `Lsmax / D <= Rmax`, `n = 1`; else `n = fix(Lsmax / (Rmax * D)) + 1`. Row-major first cell with `Lsmax` is seed `(x0, y0)`; draw cells with `(x - x0) % n == 0 && (y - y0) % n == 0`. |
| IHO S-98 Ed 2.0.0 §13.2 (`s98.txt` lines 635–640) | Gridded time series use `timePoint` and discrimination interval (`timeRecordInterval`, fallback `300 s`): single record displays iff `t >= t0 && (t - t0) < interval`; multi-record suppresses `t < t_first`, picks closest immediately preceding `t_i <= t` inside `[t_first, t_last]`, and after `t_last` displays last frame iff `(t - t_last) < interval`. |

Relation to Closed tips: builds on `WaterLevelDataset`, `CurrentDataset`, `hdf5_s104.cpp`, `hdf5_s111.cpp`, `sysdb_overlays.cpp`, and `--sysdb` Qt Viewer; adds optional `time_record_interval_sec` (backward-compatible) and leaves legacy `portray_current` / `set_active_time` intact. Do **not** alter `mm_to_px`, official `catalogues/` XML/SVG/Lua, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-GRIDDED-TEMPORAL-THINNING`**. Pure C++17 Qt-free core module: **`include/s100/gridded_temporal_thinning.hpp`** + **`src/core/gridded_temporal_thinning.cpp`**, plus incremental optional `std::optional<std::uint64_t> time_record_interval_sec` on `WaterLevelDataset` (`include/s100/water_level.hpp`, `src/core/hdf5_s104.cpp`) and `CurrentDataset` (`include/s100/current.hpp`, `src/core/hdf5_s111.cpp`) reading HDF5 attribute `timeRecordInterval` from the feature instance group (`WaterLevel.01` / `SurfaceCurrent.01`) when present. Legacy `portray_current(cur, out, err)` and `set_active_time(iso_utc)` stay backward-compatible. Native CTest: **`s100_gridded_temporal_thinning`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_gridded_temporal_thinning`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_gridded_temporal_thinning$"` in `.github/workflows/ci.yml` next to `viewer_date_dependent`). Failure face = bare `CHECK` / `assert`. |
| 2 | **S-98 Appendix G S-111 thinning math:** `GridThinningResult { stride_n, seed_row, seed_col, cell_diagonal_mm, lsmax_mm, rows, cols }`. `compute_s111_thinning_s98(const CurrentFrame& frame, double display_scale_denom, double r_max = 0.5)`: converts grid spacing `(dx, dy)` to ground metres at grid mid-latitude (`cos(mid_lat_rad)`) → `D_mm = hypot(dx_m, dy_m) * 1000.0 / display_scale_denom` (invalid/non-positive scale or spacing falls back safely to `stride_n = 1`); computes `Lsmax` (mm) from deterministic nominal physical lengths of `SCAROW01..09` present in the active frame; `n = (Lsmax / D_mm <= r_max) ? 1 : floor(Lsmax / (r_max * D_mm)) + 1`; scans row-major `(row, col)` for first valid cell with `Lsmax` as `(seed_col, seed_row)` and selects `(col - seed_col) % n == 0 && (row - seed_row) % n == 0`. `portray_current_thinned(cur, display_scale_denom, out, r_max = 0.5, stats_out = nullptr, err = nullptr)` emits thinned Arrow instructions (seed always included). |
| 3 | **S-98 §13.2 temporal selection:** `GriddedTimeSelectionStatus { InRangePreceding, SingleRecordValid, PostLastWithinDiscrimination, BeforeFirst, AfterLastExpired, InvalidTime, Empty }` and `GriddedTimeSelection { visible, frame_index, status }`. `select_gridded_frame_s98(timestamps_iso, display_time_iso, discrimination_interval_sec = 300)` parses strict ISO-8601 UTC; single record visible iff `0 <= (t - t0) < interval`; multi-record suppresses `t < t_first`, picks closest immediately preceding `max t_i <= t` in `[t_first, t_last]` (deterministic tie-break on duplicates), and after `t_last` picks last iff `(t - t_last) < interval` (strict `<`). Caller passes `dataset.time_record_interval_sec.value_or(300)`. |
| 4 | **Qt Viewer `--sysdb` CLI, pick consistency & anti-widening lock:** CLI flags: `--display-time <ISO-8601-UTC>` (applies S-98 §13.2 selection to `--sysdb` S-104 & S-111 overlays, suppressing `visible == false` overlays in both rendering and `--sysdb` Pick Report direct samples) and `--s111-rmax <float>` (valid `(0.0, 1.0]`, default `0.5`). Invalid `--display-time` or out-of-range/non-numeric `--s111-rmax` prints error to `stderr` and exits **`2`**. `--sysdb` S-111 overlay portrayal uses `portray_current_thinned(cur, current_msvs_denom, out, s111_rmax)`. When `--display-time` is omitted, existing S-104/S-111 frame selection stays unchanged for zero regression on all 14 existing `viewer_*` tests. **Do not** add toolbar widgets that widen `QMainWindow` beyond `1280×800` on Ubuntu or Windows. |
| 5 | **Screenshot gate & required 4 scenes:** Export env var = **`S100_VIEWER_GRIDDED_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly `1280×800`): (1) `gridded_s111_dense.png` (zoomed-in / loose `Rmax`, dense arrows visible); (2) `gridded_s111_thinned.png` (zoomed-out or tighter `--s111-rmax`, Appendix G thinned arrows, clear pixel diff vs scene 1); (3) `gridded_time_valid.png` (`--display-time` inside valid S-104/S-111 window, immediately preceding frame rendered); (4) `gridded_time_suppressed.png` (`--display-time` outside window `BeforeFirst`/`AfterLastExpired`: S-104/S-111 suppressed, base S-101 ENC intact, pixel diff vs scene 3, `1280×800` unchanged). Zero regression on all 65 existing CTests. |
| 6 | **Out of this tip:** S-124 NAVWARN management UI / route-relevance classification, S-98 Appendix C Update Status Reports (S-128), WLA Option 3 (route schedule), S-411/S-412, SECOM, editing `catalogues/` or `mm_to_px`, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Core Appendix G thinning (`s100_gridded_temporal_thinning`):** Verifies `D = 36 mm, Lsmax = 30.4 mm, Rmax = 0.5 -> n = 2` and `Rmax = 0.33 -> n = 3`; `Lsmax / D <= Rmax -> n = 1`; row-major seed `(x0, y0)` always included; `portray_current_thinned` emits arrows strictly on `(col - x0) % n == 0 && (row - y0) % n == 0` | MUST |
| 2 | **Core §13.2 temporal selection & HDF5 `timeRecordInterval` (`s100_gridded_temporal_thinning`):** Single-record `t < t0` suppressed, `t == t0` & `t0 < t < t0 + interval` visible, `t == t0 + interval` suppressed; multi-record `t < t_first` suppressed, interior `t` picks immediately preceding `t_i <= t` (even when closer to `t_{i+1}`), `t_last < t < t_last + interval` picks last, `t >= t_last + interval` suppressed; invalid ISO rejected; HDF5 `timeRecordInterval` read works while missing attribute yields `std::nullopt` | MUST |
| 3 | **Viewer offscreen rendering & CLI validation (`viewer_gridded_temporal_thinning`, Ubuntu + Win MUST NOT SKIP):** Verifies `1280×800` consistent snapshot sizing across all 4 scenes, pixel diff between `gridded_s111_dense` and `gridded_s111_thinned`, pixel diff between `gridded_time_valid` and `gridded_time_suppressed`, and invalid `--display-time` / `--s111-rmax` exiting `2` | MUST |
| 4 | **Zero regression & screenshot gate:** All 65 existing CTests (including all 14 existing `viewer_*` tests on Ubuntu and 9 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_gridded_temporal_thinning$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_gridded_temporal_thinning` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_gridded_temporal_thinning` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_date_dependent` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
