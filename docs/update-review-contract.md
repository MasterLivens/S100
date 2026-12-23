# S-98 §12.12 + Appendix A: Automatic & Manual Update Highlighting, Update Review & Mariner Notes (rev 1) (Open — IHO-S100-UPDATE-REVIEW)

Owner: SoftwareArchitecture (2026-12-23). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-UPDATE-REVIEW`**. CTests: **`s100_update_review`** (native `s100_core`) + **`viewer_update_review`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-23, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`9ef8aba1b1dee0935155ed417115050dbad7d263`** (`IHO-S100-UPDATE-STATUS-REPORT` formally Closed; CI [51248277974](https://github.com/MasterLivens/S100/actions/runs/51248277974) dual-green: Ubuntu 2026-12-23 12:40:13 Asia/Shanghai 73/73 / Windows 12:41:37 Asia/Shanghai 55/55 + 13 viewer tests = 68/68). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-update-review/BRIEF.md`. Add pure C++17 Qt-free automatic ENC update diffing & on-demand §12.12.3.1 highlighting (`Added` → `CHRVID01`/`CHRVID02`, `Deleted` → `CHRVDEL1`/`CHRVDEL2` preserving deleted geometry for review, `Modified` → both, plus `UpdateInformation` extraction), an immutable-ENC manual updates store & archiving (§12.12.1 & Appendix A: `Add`/`Delete`/`Modify` with `CHCRID01`/`CHCRDEL1`, additive cursor-pick provenance & §12.12.4 non-official distinction/bulk removal), and §12.12.2 Mariner (orange) vs Manufacturer (yellow) notes; wire opt-in into Qt6 Viewer (`--update-review`, `--update-base`, `--manual-updates`, `--show-archived-updates`, `--dump-update-review`, `Ctrl+R`) with zero regression on all 73 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-98 Ed 2.0.0 §12.12.3.1 & §12.12.3.2 | On-demand automatic update review highlights `Added` (`CHRVID01` Point / `CHRVID02` Curve / `CHRVID02`+`CHRVID01` Surface), `Deleted` (`CHRVDEL1` / `CHRVDEL2`, retaining deleted geometry for review), and `Modified` (both `CHRVID*` and `CHRVDEL*`), and lists `UpdateInformation` features. |
| IHO S-98 Ed 2.0.0 §12.12.1, §12.12.4 & Appendix A | Manual updates (`Add`/`Delete`/`Modify`, `CHCRID01`/`CHCRDEL1`) **never** alter or remove original official ENC features, expose full provenance via cursor pick (`id`, `source`, `entered_by`, `entered_utc`), can be archived (hidden from active chart while kept for review), and distinguish non-official chart info (`CHCRID01`, removable on demand). |
| IHO S-98 Ed 2.0.0 §12.12.2 | Additional Mariner's Information (`CautionNote` / `InformationNote`) distinguishes colour by origin: **orange** for Mariner, **yellow** for Manufacturer (Day/Dusk/Night adjusted). |

Relation to Closed tips: reads official `Dataset` strictly read-only and uses existing `catalogues/S-101/PC_2.0.0/{Symbols,LineStyles}/{CHRVID01,CHRVDEL1,CHCRID01,CHCRDEL1,CHRVID02,CHRVDEL2}.*` read-only. Do **not** alter `catalogues/`, `mm_to_px`, `pick.hpp`/`pick.cpp`, single-cell baseline, or reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-UPDATE-REVIEW`**. Pure C++17 Qt-free core module: **`include/s100/update_review.hpp`** + **`src/core/update_review.cpp`**. Native CTest: **`s100_update_review`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_update_review`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_update_review$"` in `.github/workflows/ci.yml` right next to `viewer_update_status_report`). Failure face = bare `CHECK` / `assert`. Official ENC `Dataset` is strictly immutable. |
| 2 | **Pure C++17 automatic update diff & §12.12.3.1 highlight mapping (`update_review.hpp/.cpp`):** `diff_enc_datasets(const Dataset& base, const Dataset& updated) -> AutoUpdateDiffResult` compares features by stable identity (`Feature::id`, deterministic fallback key), classifies `AutoUpdateChangeKind { Added, Deleted, Modified }` (geometry or attribute delta), preserves `Deleted` geometry from `base` and `Added`/`Modified` geometry from `updated` (with anchor/centroid), and extracts `UpdateInformation` features from `updated`. Exact highlight mapping helper: `Added` (`CHRVID01` / `CHRVID02`), `Deleted` (`CHRVDEL1` / `CHRVDEL2`), `Modified` (both `CHRVID01`+`CHRVDEL1` and/or `CHRVID02`+`CHRVDEL2`). |
| 3 | **Pure C++17 manual updates store, archiving, additive pick & §12.12.2 notes (`update_review.hpp/.cpp`):** `ManualUpdateStore` holds `ManualUpdateRecord` (`id`, `action { Add, Delete, Modify }`, `geometry_type`, `coordinates`, `feature_code`, `target_feature_id`, `source`, `entered_by`, `entered_utc`, `description`, `bool archived{false}`, `bool is_non_official{false}`) and `MarinerNoteRecord` (`id`, `kind { CautionNote, InformationNote }`, `origin { Mariner, Manufacturer }`, `lon`, `lat`, `text`, `entered_utc`, `bool archived{false}`) completely separate from `Dataset`. Manual highlight mapping: `Add` → `CHCRID01`, `Delete` → `CHCRDEL1`, `Modify` → `CHCRID01`+`CHCRDEL1`, `is_non_official` → `CHCRID01`. Archiving hides from active chart & default pick while retaining in archive review; `remove_all_non_official()` clears all `is_non_official` entries. Additive `pick_manual_updates(store, lon, lat, radius_deg, include_archived = false)` returns distance-sorted provenance records (zero touch on `pick.hpp`/`pick.cpp`). Note colour rule: `Mariner` → orange, `Manufacturer` → yellow. Includes zero-dependency file loader (`load_manual_updates_file`) and deterministic `format_update_review_text(...)`. |
| 4 | **Qt6 Viewer opt-in CLI, Night panel & anti-widening lock (`src/viewer/main.cpp`):** Validated opt-in CLI flags (missing/invalid file or bad args → `stderr` + exit code **`2`**): `--update-review` (enables automatic update highlight overlay + opens panel), `--update-base <path>` (optional base `.000` cell to diff against loaded updated cell), `--manual-updates <path>` (loads manual updates & notes file, renders active entries on chart + panel), `--show-archived-updates` (shows `[Archived]` items in panel; still **excluded** from active chart display), `--dump-update-review` (prints deterministic `format_update_review_text(...)` to `stdout` and exits `0`). Collapsible right-side `Update Review` panel is **default hidden** (zero regression on all 18 existing `viewer_*` tests), toggleable via **`Ctrl+R`**, fixed width `<= 320 px` (`320 px`), Day/Dusk/Night palette-aware (Night panel mean luma **`< 60`**). **Do not** add toolbar widgets that widen `QMainWindow` beyond **`1280×800`** on Ubuntu or Windows. |
| 5 | **Screenshot gate, required 4 scenes & scope boundary:** Export env var = **`S100_VIEWER_UPDATE_REVIEW_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly **`1280×800`**): (1) `ur_default_off.png` (default hidden panel, zero overlay, zero-regression baseline); (2) `ur_auto_highlight.png` (Automatic Update Review ON: `Added`/`Deleted`/`Modified` highlights + right panel, clear pixel diff vs scene 1); (3) `ur_manual_and_notes.png` (Manual Updates `Add`/`Delete`/`Modify` + orange Mariner & yellow Manufacturer notes + `[Archived]` item in panel absent on chart, clear pixel diff vs scene 2); (4) `ur_night_review.png` (Night palette with dark panel mean luma `< 60`, readable highlights, `1280×800` unchanged). Zero regression on all **73** existing CTests. Out of scope: interactive mouse vertex digitizer, Appendix A safety-contour alert re-evaluation on manual updates, Chart 1 / `BLKADJ01` (§19.3), route-corridor filtering, WLA Option 3, S-411/S-412, SECOM. Next after this slice remains **TBD**. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Automatic update diff & §12.12.3.1 mapping (`s100_update_review`):** Verifies `Added`, `Deleted`, `Modified` across Point/Curve/Surface, exact `CHRVID01`/`CHRVID02`/`CHRVDEL1`/`CHRVDEL2` mapping (both for `Modified`), preserved `Deleted` geometry, and `UpdateInformation` extraction | MUST |
| 2 | **Manual updates, immutability, archiving, additive pick & notes (`s100_update_review`):** Verifies `Add`/`Delete`/`Modify` without mutating official `Dataset`, `CHCRID01`/`CHCRDEL1` mapping, archiving hides from active chart & default pick while retaining in archive review, `pick_manual_updates` returns full provenance & manual vs non-official distinction, bulk non-official removal, Mariner (orange) vs Manufacturer (yellow) notes, file loading, and deterministic `format_update_review_text(...)` | MUST |
| 3 | **Viewer offscreen rendering, CLI validation & Night luma (`viewer_update_review`, Ubuntu + Win MUST NOT SKIP):** Invalid `--update-base` / `--manual-updates` / bad args exit **`2`**; `--dump-update-review` prints deterministic summary to `stdout` and exits `0`; all 4 exported scenes are strictly `1280×800` with verified pixel diffs (`diff12 > 0`, `diff23 > 0`) and Night panel mean luma `< 60` | MUST |
| 4 | **Zero regression & screenshot gate:** All **73** existing CTests (including all 18 existing `viewer_*` tests on Ubuntu and 13 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_update_review$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_update_review` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_update_review` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_update_status_report` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
