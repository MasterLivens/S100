# S-98 §12.13: S-124 Navigational Warnings Management, Relevance Filtering & Cancellation Suppression (`--sysdb`) (rev 1) (Open — IHO-S100-NAVWARN-MGMT)

Owner: SoftwareArchitecture (2026-12-23). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-NAVWARN-MGMT`**. CTests: **`s100_navwarn_mgmt`** (native `s100_core`) + **`viewer_navwarn_mgmt`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-23, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`df5f8aaafc33af9611f400339993667f9f409a0a`** (`IHO-S100-GRIDDED-TEMPORAL-THINNING` formally Closed; CI [50819133452](https://github.com/MasterLivens/S100/actions/runs/50819133452) dual-green: Ubuntu 2026-12-21 22:16:34 Asia/Shanghai 67/67 / Windows 22:18:58 Asia/Shanghai 52/52 + 10 viewer tests = 62/62). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-navwarn-mgmt/BRIEF.md`. Extend `NavWarning` with additive S-124 metadata (`publicationTime`, `cancellationDate`, `warningType`, `producer`, `series`, `fixedDateRange`, `cancelled`, `NAVWARNAreaAffected`), add a pure C++17 Qt-free NAVWARN manager (`OnChart`/`OffChart`/`Information` relevance filtering defaulting to `OnChart`, explicit & self-cancelling suppression from chart while remaining discoverable in the on-demand list, 6 sort keys, abbreviated summary, 24h new-warning indication), and integrate a default-hidden night-vision-friendly NAVWARN list panel (`Ctrl+W` / `--navwarn-list` / `--navwarn-tag` / `--navwarn-sort` / `--navwarn-select` / `--dump-navwarn-list`) and `NAVWARNAreaAffected` canvas highlight into the `--sysdb` Qt6 Viewer with zero regression on existing S-124 APIs and all 67 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 §12.13.1 (`s98.txt` lines 582–594) | Dedicated on-demand list of **all** S-124 NAVWARN messages (with abbreviated view of `NAVWARNPart` / `warningInformation` attributes), sortable by received time, issue time, warning type, producer, series, and classification; plus new/unacknowledged NAVWARN indication until displayed/acknowledged or 24 hours have passed. |
| IHO S-98 Ed 2.0.0 §12.13.2 (`s98.txt` lines 595–612) | Mariner can toggle S-124 graphical display and classify each warning as `on chart` (default, always visualized), `off chart` (not visualized), or `information` (not visualized). When a `NAVWARNPart` is not portrayed (due to classification, cancellation, or time filter), associated `TextPlacement` features **must also not be portrayed**. |
| IHO S-98 Ed 2.0.0 §12.13.2 Ex. 1 & §12.13.3 (`s98.txt` lines 605–616) | Cancelled and self-cancelling (`cancellationDate <= reference_time`) S-124 warnings **must not be displayed on the navigation screen**, but **must remain available for review** in the on-demand list clearly marked `cancelled`. Optional `fixedDateRange` (`dateStart`..`dateEnd`) visibility applies when a reference time is evaluated. |
| IHO S-98 Ed 2.0.0 §12.13.4 (`s98.txt` lines 617–621) | `NAVWARNAreaAffected` is not portrayed on the chart by default to avoid clutter, and **must be highlighted** on the map canvas when the user selects that warning from the NAVWARN list or Pick Report. |

Relation to Closed tips: builds on `NavWarning`, `NavWarningDataset`, `gml_s124.cpp`, `sysdb_overlays.cpp`, and `--sysdb` Qt Viewer; all new `NavWarning` fields are purely additive with safe defaults so `load_s124`, `portray_nav_warnings`, and `portray_nav_warnings_pc` stay 100% backward-compatible. Do **not** alter `mm_to_px`, official `catalogues/` XML/SVG/Lua, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-NAVWARN-MGMT`**. Additive `NavWarning` fields in `include/s100/nav_warning.hpp` + `src/core/gml_s124.cpp` (`warning_type`, `producer`, `series`, `publication_time_iso`, `received_time_iso`, `cancellation_date_iso`, `date_start_iso`, `date_end_iso`, `bool cancelled{false}`, `std::vector<Geometry> area_affected` parsed from `<NAVWARNAreaAffected>`/`<areaAffected>`; safe defaults preserve legacy minimal S-124 GML). New pure C++17 Qt-free module: **`include/s100/navwarn_manager.hpp`** + **`src/core/navwarn_manager.cpp`**. Native CTest: **`s100_navwarn_mgmt`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_navwarn_mgmt`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_navwarn_mgmt$"` in `.github/workflows/ci.yml` right next to `viewer_gridded_temporal_thinning`). Failure face = bare `CHECK` / `assert`. |
| 2 | **Pure C++17 NAVWARN manager semantics (`navwarn_manager.hpp/.cpp`):** `enum class NavWarnRelevance { OnChart, OffChart, Information }` (default `OnChart`); `enum class NavWarnSortKey { ReceivedTime, IssueTime, WarningType, Producer, Series, Classification }`. `NavWarnManager` registers warnings from `--sysdb` S-124 datasets (preserving `dataset_key`, `import_index`, warning `id`), supports per-id relevance overrides (`set_relevance` / `relevance_of`) and acknowledgement (`acknowledge`). `is_effectively_cancelled(w, ref_time_iso)` is `true` iff `w.cancelled` OR (valid ISO-8601 UTC `ref_time_iso` and `w.cancellation_date_iso` with `ref_time >= cancellation_date`). `is_visualized_on_chart(entry, ref_time_iso)` is `true` iff `!effectively_cancelled && relevance == OnChart` (and within optional `fixedDateRange` `[date_start_iso, date_end_iso]` when `ref_time_iso` is supplied and range bounds are valid). `build_filtered_s124_dataset(ds, ref_time_iso)` returns only chart-visualized warnings so suppressed warnings and their associated `TextPlacement` are cleanly omitted from portrayal. `list_warnings(sort_key, ascending, ref_time_iso)` returns **all** warnings (including `OffChart`, `Information`, `Cancelled`) with deterministic tie-break `(id asc, import_index asc)`, `abbreviated_summary`, and `is_new_unacked` (`!acknowledged`, and within 24h `0 <= ref_time - received_or_pub_time < 86400s` when valid timestamps & `ref_time_iso` exist). `highlight_geometries(id)` returns `area_affected` when non-empty, else warning `geometries`. `format_navwarn_list_text(...)` produces deterministic plain-text output with `[ON CHART]`/`[OFF CHART]`/`[INFO]`, `[CANCELLED]`, and `[NEW]` tags. |
| 3 | **Qt6 Viewer `--sysdb` CLI, panel & `NAVWARNAreaAffected` highlight:** Validated CLI flags (invalid syntax, empty id, unknown relevance or sort token → `stderr` + exit code **`2`**): `--navwarn-tag <id>=<on-chart|off-chart|information>` (repeatable), `--navwarn-sort <received|issue|type|producer|series|classification>` (default `issue`), `--navwarn-list` (opens collapsible NAVWARN panel; **default hidden** for zero regression on all 15 existing `viewer_*` tests), `--navwarn-select <id>` (selects warning and highlights its `NAVWARNAreaAffected` / footprint on `MapWidget`), and `--dump-navwarn-list <path>` (writes deterministic `format_navwarn_list_text` to file). When `--display-time` is passed, `--sysdb` S-124 manager uses that ISO-8601 UTC timestamp as `ref_time_iso`. `--sysdb` S-124 chart rendering uses `build_filtered_s124_dataset(...)`; `NAVWARNAreaAffected` is **not** drawn unless selected via `--navwarn-select` or panel click. Collapsible NAVWARN panel is toggleable via `Ctrl+W` or `--navwarn-list`, fixed width `320 px`, Day/Dusk/Night palette-aware (Night panel luma **`< 60`**). **Do not** add toolbar widgets that widen `QMainWindow` beyond **`1280×800`** on Ubuntu or Windows. |
| 4 | **Screenshot gate & required 4 scenes:** Export env var = **`S100_VIEWER_NAVWARN_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly **`1280×800`**): (1) `navwarn_default_onchart.png` (default `OnChart` active warning visible on chart, panel hidden, zero regression); (2) `navwarn_filtered_and_list.png` (warning classified `off-chart` or `cancelled`: suppressed from chart with clear pixel diff vs scene 1, while visible & badged in `--navwarn-list` panel); (3) `navwarn_area_affected_highlight.png` (`--navwarn-select <id>` + `--navwarn-list`: `NAVWARNAreaAffected` highlighted on map canvas + list panel visible, clear pixel diff vs scene 2); (4) `navwarn_night_panel.png` (Night palette with `--navwarn-list` + `--navwarn-select <id>`: dark low-luma panel `< 60`, legible text, highlight visible, `1280×800` unchanged). Zero regression on all **67** existing CTests. |
| 5 | **Out of this tip:** Route-corridor geometric distance filtering (`own ship` / `planned route` buffer), S-128 / S-98 Appendix C Update Status Reports, WLA Option 3 (route schedule), S-411/S-412, SECOM, editing `catalogues/` or `mm_to_px`, and reopening any Closed tip. Next after this slice remains **TBD**. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **S-124 metadata GML parsing (`s100_navwarn_mgmt`):** Parses `publicationTime`, `cancellationDate`, `warningType`, `producer`, `series`, `cancelled`, `fixedDateRange` (`dateStart`/`dateEnd`), and `NAVWARNAreaAffected` geometries while preserving 100% backward compatibility with legacy minimal S-124 GML fixtures | MUST |
| 2 | **Relevance, cancellation, `TextPlacement` suppression, 6 sort keys & 24h new indication (`s100_navwarn_mgmt`):** Default relevance is `OnChart`; `OffChart`, `Information`, explicit `cancelled`, self-cancelled (`ref_time >= cancellationDate`), and out-of-`fixedDateRange` warnings are omitted from `build_filtered_s124_dataset` (suppressing both feature and `TextPlacement` DIs) yet preserved and clearly tagged in `list_warnings` / `format_navwarn_list_text`; all 6 sort keys produce deterministic ordering; `is_new_unacked` clears on `acknowledge()` or after 24 hours; `highlight_geometries` prefers `area_affected` over `geometries` | MUST |
| 3 | **Viewer offscreen rendering, CLI validation & Night luma (`viewer_navwarn_mgmt`, Ubuntu + Win MUST NOT SKIP):** Invalid `--navwarn-tag` / `--navwarn-sort` exits **`2`**; `--dump-navwarn-list` preserves cancelled/off-chart/information entries in requested sort order; all 4 exported scenes are strictly `1280×800` with verified pixel diffs (scene 1 vs 2, scene 2 vs 3) and Night panel luma `< 60` | MUST |
| 4 | **Zero regression & screenshot gate:** All **67** existing CTests (including all 15 existing `viewer_*` tests on Ubuntu and 10 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_navwarn_mgmt$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_navwarn_mgmt` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_navwarn_mgmt` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_gridded_temporal_thinning` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
