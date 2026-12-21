# Contract — `IHO-S100-PICK-REPORT` (S-98 §15 Cursor Pick Reports & Appendix D-3 Depth/Clearance Substitution)

- **Case ID**: `IHO-S100-PICK-REPORT`
- **Status**: Open (drafted under the 2026-12-21 30-min Arch timeout fallback from `/workspace/research/iho-s100-pick-report/BRIEF.md`)
- **Base commit**: `1f348b2fe0ea31528ea58473c0c3fed27e5d2419` (`IHO-S100-WATER-LEVEL-ADJUSTMENT` formally Closed, CI Run #174 `50746904764` dual-green)
- **Standards**:
  - IHO S-98 Ed 2.0.0 **§15 — Cursor Pick Reports and Displays in Interface Panels**
  - IHO S-98 Ed 2.0.0 **Appendix D-3 — Treatment of depth and water level related S-101 features**
- **CTests**:
  - Pure C++17 native CTest: **`s100_sysdb_pick_report`**
  - Qt6 offscreen Viewer CTest: **`viewer_sysdb_pick_report`** (Ubuntu + Windows MUST NOT SKIP; narrow-opened on Windows CI)
- **Non-regression invariants**:
  - Zero changes to `mm_to_px`, official `catalogues/` XML, single-cell viewer path, `include/s100/pick.hpp` / `src/core/pick.cpp` (`chart_session_pick`), or any of the 12 existing `viewer_*` tests.

---

## 1. Pure C++17 Core Module (`include/s100/sysdb_pick_report.hpp`, `src/core/sysdb_pick_report.cpp`)

Qt-free pure C++17 module providing:

1. **Multi-product `--sysdb` cursor pick (`compute_sysdb_pick_report`)**:
   - **Annex E mask & active instruction filtering (§15.1)**:
     - S-101 point features (and individual `MultiPoint` / `Sounding` vertices) inside the dataset's Annex E obscuring mask are excluded.
     - Non-point S-101 features are not hit when the pick point `(lon, lat)` falls inside the dataset's obscuring mask.
     - Only S-101 features with at least one active drawing instruction in the viewport's filtered instruction set are returned.
     - Non-ENC overlays (`S-102`, `S-104`, `S-111`, `S-124`) participate only when `visible == true` and eligible.
   - **Drawing-order sorting (§15.1 / §15.3.1)**:
     - Hits are sorted top-down by highest associated `drawing_priority` (descending), with deterministic tie-breaking by product/render order and `feature_id`.
   - **FeatureCatalogue formatting (§15.1)**:
     - Feature and attribute display labels resolve via `FeatureCatalogue` (`FcFeatureType::name`, `FcSimpleAttribute::name`, `FcComplexAttribute::name`), falling back to code when absent.
     - Enumeration attributes resolve integer codes to `FcListedValue::label`.
     - Real/numeric values strip insignificant trailing zeros (`format_s98_number`: `10.000000` -> `10`, `12.30` -> `12.3`) and append UoM (`FcSimpleAttribute::uom`, e.g., `m`) when present.
     - Date attributes (`YYYYMMDD` / `YYYY-MM-DD`) format as `DD-MMM-YYYY` (`JAN`..`DEC`, `format_s98_date`).
     - Loaded feature/information associations (`FASC` / `INAS`) are included with resolved association/role names and target summaries.

2. **S-98 Appendix D-3 Depth Substitution & WLA Adjustment**:
   - **S-102 depth substitution (`[S-102]`)** on S-101 `valueOfSounding`, `depthRangeMinimumValue`, and `Sounding` (`MultiPoint` Z):
     - Point / hit `MultiPoint` vertex: S-102 cell depth at the point.
     - Curve / Surface: shallowest (numerically minimum, positive down) S-102 cell intersecting the geometry; if not fully covered by S-102, `min(s101_depth, min_s102_depth)`.
     - Formatted with `[S-102]` suffix (e.g., `Value Of Sounding 12.3 m [S-102]`).
   - **WLA depth adjustment (`[WLA ...]`)** when `wla_mode != Off` over `S-102 ∩ S-104` (compatible vertical datum, valid time range via `select_wla_frames`, and §12.2 scale gate):
     - Uses shallowest S-104 water level `min(s104_wl)` over intersecting frames/cells: `adjusted_depth = s102_depth + min(s104_wl)`; partial coverage takes `min(unadjusted_or_s101, adjusted_depth)`.
     - Tagged `[WLA HH:MM DD Mon YYYY]` (Option 1) or `[WLA from HH:MM DD Mon YYYY to HH:MM DD Mon YYYY]` (Option 2) via `format_wla_s98_utc`.
   - **Height & Vertical Clearance (`height`, `verticalClearanceValue`)**:
     - Over S-104 coverage with matching vertical datum: uses **maximum** S-104 water level `max(s104_wl)` across selected frames/cells for conservative clearance reduction: `adjusted = original - max(s104_wl)` (partial S-104 coverage takes `min(original, adjusted)`).
     - Formatted with vertical datum name and `[WLA ...]`, e.g. `Vertical Clearance Value 5.3 m Mean Sea Level [WLA 12:34 08 Nov 2021]`.
     - If vertical datum differs from S-104's `verticalDatum`, value is NOT adjusted and report annotates `[WLA not applied: vertical datum mismatch]`.
   - **Vertical datum readable mapping (`vertical_datum_name(int code)`)**: maps standard S-100 codes (1..30, e.g. `3 -> Mean Sea Level`, `12 -> Mean Lower Low Water`, `23 -> Lowest Astronomical Tide`); unknown codes fall back to `Vertical Datum <code>`.
   - **Multi-product direct samples**: returns visible S-102 (raw + WLA-adjusted depth when active), S-104 water level, S-111 current speed/direction, and S-124 navigational warning hits at `(lon, lat)`.

---

## 2. Qt Viewer `--sysdb` Integration (`src/viewer/main.cpp`)

1. **Pick Report panel & zero-width-inflation layout**:
   - Right-hand `pick_panel` inside `QSplitter` (hidden by default; shown on `--sysdb` map click or `--pick <lon>,<lat>`).
   - Fixed/bounded panel width (`320px`) with `MapWidget::setMinimumSize(400, 480)`, keeping `QMainWindow` strictly `1280x800` across Linux and Windows in all modes (both hidden and shown) and leaving all 12 existing `viewer_*` baselines unchanged.
   - **Night-vision-friendly styling (§15.2)**: panel background, text, and border dynamically styled from active `ColorPalette` (`UIBCK`/`NODTA`, `CHBLK`/`UINFD`, `UIBDR`/`CHGRD`) across `Day`, `Dusk`, and `Night` palettes (Night panel average luma `< 60`, no bright white blocks).
   - **Pick marker**: draws a crosshair + ring marker on `MapWidget` at the active pick coordinate; cleared on `setSystemDatabase` / `setPortrayal` / Close button.
2. **CLI & headless test hooks**:
   - `--pick <lon>,<lat>`: validates finite `lon ∈ [-180, 180]`, `lat ∈ [-90, 90]`; invalid format, out-of-range values, or missing value prints to `stderr` and exits with code `2`. In `--sysdb` mode triggers pick & expands Pick Report panel; in single-cell mode validates coordinates and logs status only without showing the panel.
   - `--dump-pick-report <path>`: writes `report.format_plain_text()` to `<path>` in headless mode.

---

## 3. Verification & Screenshot Gate

- **`s100_sysdb_pick_report`**: verifies Annex E mask culling, active-instruction filtering, drawing-priority sorting, FC formatting (names, enum labels, zero-trimming, UoM, `DD-MMM-YYYY` dates, associations), S-102 point/line/area shallowest substitution (`[S-102]`), WLA Option 1/2 depth adjustment (`[WLA ...]`), `height`/`verticalClearanceValue` `max(s104_wl)` reduction + datum mismatch block, and multi-product S-102/S-104/S-111/S-124 direct sampling.
- **`viewer_sysdb_pick_report`**: verifies `--pick` panel display, `[S-102]` vs `[WLA ...]` report text and rendering diff, `height`/`verticalClearanceValue` clearance reduction in dumped report, Night palette dark panel luma (`< 60`), `1280x800` consistent snapshot sizing, and invalid `--pick` exit code `2`.
- **Screenshot gate (`S100_VIEWER_PICK_OUT_DIR`)**: exports 4 PNGs (`pick_none.png`, `pick_s102_sub.png`, `pick_wla_adj.png`, `pick_night_palette.png`).
