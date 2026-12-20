# S-98 Annex E: multi-dataset render plan `RenderChartImage` / `RenderInstruction` (rev 1) (Open — IHO-S100-ANNEX-E-RENDER)

Owner: SoftwareArchitecture (2026-12-20). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-ANNEX-E-RENDER`**. CTest: **`s100_annex_e_render`** — do **not** invent a second CTest name or `RENDER-*` / `ANNEXERENDER-*` failure-face prefixes.

**Status: Open (2026-12-20, single-push workflow)** — Base `origin/main` is **`135319429684f1379d2fbec7bdd8bdbb16e995a8`** (`IHO-S100-ANNEX-E-MASKS` formally Closed; Close CI [50640732822](https://github.com/MasterLivens/S100/actions/runs/50640732822) dual-green: Ubuntu 2026-12-20 23:02:36 Asia/Shanghai 51/51 / Windows 23:04:21 Asia/Shanghai 44/44 + 2 viewer tests). Next after this tip: **TBD** (do **not** invent). Under the 2026-12-20 streamlined workflow, this Open contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one combined commit for Tester review, CTest, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-annex-e-render/BRIEF.md`. Implement the pure C++17 Qt-free `s100_core` multi-dataset rendering pipeline per S-98 Ed 2.0.0 Annex E `RenderChartImage` and `RenderInstruction`: cross-dataset active-instruction filtering (ViewingGroup + SCAMIN), global sorting (including same-priority `Null → Area → Line → Point → Text` tie-breaking), point / `AugmentedPoint` culling against `dataset.mask`, and binding `dataset.mask` to non-point instructions. **This tip does not touch `src/viewer/` drawing or no-data shading; Qt viewer wiring is a later tip with before/after screenshots.**

---

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 Annex E — `RenderChartImage(dataSets, viewport)` | Collect all active drawing instructions across selected datasets (respecting `viewingGroup(s)`, `scaleMinimum`, `scaleMaximum`, etc.), sort ascending by `drawing priority`, break equal-priority ties by `Null → Area → Line → Point → Text`, and dispatch `RenderInstruction` in order. (§12.5.1 ENC No-data background fill is a drawing-layer responsibility outside this core slice.) |
| S-98 Ed 2.0.0 Annex E — `RenderInstruction(drawingInstruction, dataset, viewport)` | Determine `isPoint`: `true` if the instruction carries an `augmented point` (`point = augmented geometry`), else `true` if the referenced feature geometry is a point (`point = feature reference geometry`), else `false`. |
| S-98 Ed 2.0.0 Annex E — Mask application | If `not isPoint`: render using `dataset.mask` to clip or mask output. If `isPoint` and `dataset.mask ∩ point ≠ ∅`: suppress (cull) the instruction. If `isPoint` and `dataset.mask ∩ point = ∅`: render normally **without** clipping or masking. |

Relation to Closed tips: builds read-only on `dataset_selection.hpp`, `dataset_masks.hpp`, `viewing_group_filter.hpp`, `scale_filter.hpp`, and `draw_order.hpp`. Do **not** modify their existing public APIs or behavior, and do **not** reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, CTest & module layout:** Case id = **`IHO-S100-ANNEX-E-RENDER`**; CTest = **`s100_annex_e_render`** (native `s100_tests s100_annex_e_render`, Ubuntu + Windows, MUST NOT SKIP, no Win O1 a/b, no new `viewer_*`, no `ci.yml` change). New pure C++17 Qt-free `s100_core` files: **`include/s100/dataset_render_plan.hpp`** and **`src/core/dataset_render_plan.cpp`** (plus **`tests/test_annex_e_render.cpp`**). **No** Qt dependency, **no** new third-party libraries, **no** edits to `src/viewer/`, **no** on-disk `SystemDatabase` format changes, and **no** behavior changes to `draw_order.hpp`, `scale_filter.hpp`, `viewing_group_filter.hpp`, `dataset_selection.hpp`, or `dataset_masks.hpp`. Failure face = bare CHECK / cmake `FATAL_ERROR`. |
| 2 | **Global sort order (`display_plane_rank` + Annex E kind tie-breaker):** Sort active instructions across all input datasets by ascending tuple: `(display_plane_rank(di.display_plane, options.pc_planes), di.drawing_priority, annex_e_instruction_kind_rank(di.kind), dataset_order_index, instruction_order_index)`. Freeze `annex_e_instruction_kind_rank(DrawingInstruction::Kind)` as: `Null = 0`, `Area = 1`, `Coverage = 2`, `Line = 3`, `Point = 4`, `Arrow = 5`, `Text = 6`. This strictly satisfies Annex E `Null < Area < Line < Point < Text` while giving `Coverage` (area-like fill) and `Arrow` (point-like symbol) deterministic slots and preserving Closed `IHO-DISPLAY-PRIORITY` plane ordering. |
| 3 | **Active filtering, `isPoint` classification, `MultiPoint`, and `AugmentedPoint`:** Filter each dataset's input instructions using existing `visible_by_viewing_group(di, options.hidden_viewing_groups)` and `visible_at_scale(di, options.view_scale_denom, options.ignore_scale_minimum)` (note: when `options.view_scale_denom <= 0`, `visible_at_scale` passes all instructions). For each active instruction, look up `dataset_mask = masks.find_dataset_mask(input.dataset_key)` (empty mask if absent), then classify `isPoint`: (a) **Augmented point first:** scan `di.augmented` for `"AugmentedPoint:<crs>,<lon>,<lat>"` or `"AugmentedPoint:<crs>,Point:<lon>,<lat>"` (trimming ASCII whitespace). If `<crs> == "GeographicCRS"` and `<lon>`, `<lat>` are finite doubles, `isPoint = true` with that WGS84 point (projected via `options.projection`, identity by default). If `AugmentedPoint:` uses a non-geographic CRS (`PortrayalCRS`/`LocalCRS`/`LineCRS`) or is unparseable, fall back conservatively to `isPoint = false` (do not cull; bind `dataset.mask`). (b) **Resolved / feature geometry next:** if `di.geometries` is non-empty use `di.geometries`; else resolve `di.feature_id` via `input.geometry_lookup` callback (if provided) or `input.dataset` (`const Dataset*`, indexed once per dataset by `feature.id`); if unresolved, `isPoint = false`. (c) **Point & `MultiPoint` semantics:** for a single `GeometryKind::Point`, cull the instruction iff `mask_contains_point(mask, proj(pt))`; otherwise keep with `apply_mask = false` and `visible_points = {Point3{pt.lon, pt.lat, 0}}`. For `GeometryKind::MultiPoint` (or multiple `GeometryKind::Point` entries in `di.geometries`), test every point individually: if **all** points (with count ≥ 1) lie inside `mask`, cull the instruction (`culled_point_count++`); if **some** lie inside and **some** outside, keep with `is_point = true`, `apply_mask = false`, populate `visible_points` with only the unmasked points (preserving Z), and increment `partially_culled_multipoint_count`; if none lie inside, keep with `is_point = true`, `apply_mask = false` and all points in `visible_points`. For `LineString`, `Polygon`, mixed non-point, or `Empty`/missing geometry: `isPoint = false`, never culled, kept with `apply_mask = !mask.empty()`. |
| 4 | **Non-point output form (no destructive geometry clipping in `s100_core`):** Preserve the original `DrawingInstruction` payload without rewriting line/area/text/symbol geometry in `s100_core`. Bind each `PlannedRenderInstruction` to its dataset's mask via `dataset_key` and a movable index (`std::optional<std::size_t> mask_index`) into `ChartRenderPlan::dataset_masks`, with convenience helper `const CoverageMask* mask_for(const PlannedRenderInstruction& item) const` (returns `nullptr` when `!item.apply_mask` or mask is empty). |
| 5 | **Self-contained output & diagnostics:** Culled point instructions are **removed** from `ChartRenderPlan::instructions` so renderers iterate `plan.instructions` directly. Expose `ChartRenderPlan`: `instructions`, `dataset_masks`, `mask_for(item)`, plus counters `input_instruction_count`, `filtered_inactive_count`, `culled_point_count`, `partially_culled_multipoint_count`. Expose `build_chart_render_plan(const std::vector<RenderDatasetInput>& datasets, const MaskAssignmentResult& masks, const RenderPlanOptions& options = {})`. Must produce identical deterministic results on Ubuntu and Windows. |
| 6 | **Out of this tip:** Qt viewer drawing / `QPainter` clipping / ENC §12.5.1 no-data shading (next tip, requires Tester before/after screenshots), overscale (`OVERSC01` / `SCLBR`), overlay layers (S-102/S-104/S-111/S-124/S-412/S-411), Part 9 date dependency & line suppression engine, network download / SECOM, S-57 / S-63, `mm_to_px` changes, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Cross-dataset global sorting & Annex E kind tie-breaker:** Across multiple datasets, active instructions sort by `display_plane_rank` → `drawing_priority` → `Null < Area < Coverage < Line < Point < Arrow < Text` → deterministic input order (`dataset_order_index`, `instruction_order_index`) | MUST |
| 2 | **Active instruction filtering (ViewingGroup + SCAMIN):** Instructions hidden by `hidden_viewing_groups` (including multi-group `viewing_groups`) or excluded by `scale_minimum` / `scale_maximum` (respecting `ignore_scale_minimum`) are omitted and counted in `filtered_inactive_count` | MUST |
| 3 | **Point feature mask culling & hole preservation:** Point-feature instructions (both `Kind::Point` and `Kind::Text` attached to a point feature) falling inside the solid region of their dataset's mask are culled (`culled_point_count++`); points outside the mask or strictly inside a mask interior ring (hole) are kept with `is_point == true` and `apply_mask == false` (`mask_for == nullptr`) | MUST |
| 4 | **`AugmentedPoint` & `MultiPoint` semantics:** `AugmentedPoint:GeographicCRS,<lon>,<lat>` (and `Point:<lon>,<lat>`) is culled when inside the dataset mask and kept unmasked when outside; non-geographic `AugmentedPoint` (e.g. `PortrayalCRS`) falls back conservatively (`is_point == false`, `apply_mask == !mask.empty()`); a `MultiPoint` feature has all-masked culled, none-masked kept intact, and partially-masked kept with `apply_mask == false`, only unmasked points in `visible_points` (preserving Z), and `partially_culled_multipoint_count++` | MUST |
| 5 | **Non-point mask binding:** Non-point instructions (`Area`, `Line`, `Text` on `Polygon`/`LineString`, `Coverage`) are never culled by `dataset.mask`; instructions from an obscured lower-scale dataset have `apply_mask == true` and `mask_for(item)` returning that dataset's non-empty `CoverageMask`, while instructions from an unobscured higher-scale dataset have `apply_mask == false` and `mask_for(item) == nullptr` | MUST |
| 6 | **Custom 2D projection callback & degenerate inputs:** A non-identity `ProjectionFn` transforms point / `AugmentedPoint` coordinates consistently with `assign_masks(..., projection)` before `mask_contains_point`; empty dataset lists, datasets with no mask entry, or instructions with unresolved `feature_id` never crash | MUST |
| 7 | **End-to-end `select_datasets_for_viewport` → `assign_masks` → `build_chart_render_plan` integration:** Using real S-101 sample `101AA00DS0003.000` imported into `SystemDatabase` together with an overlapping dataset at a different `minimum_display_scale`, run selection → mask assignment → render plan and verify deterministic ordering, point culling in the obscured dataset, unmasked points in the unobscured dataset (and inside the interior ring hole), and non-point mask binding | MUST |
| 8 | **Existing tests unchanged:** All existing native tests pass unchanged, including `s100_annex_e_masks`, `s100_annex_e_select`, `s100_coverage_scale`, `s100_sysdb_import`, `s101_font_unit`, `s101_font_size`, `scamin_filter`, `display_priority` | MUST |

---

## Out of this tip

- Qt viewer integration (`QPainter` mask clipping, ENC §12.5.1 no-data shading, dynamic viewport re-selection).
- Overscale indication (`OVERSC01`), scale boundary lines.
- Overlay layers (S-102 / S-104 / S-111 / S-124; weather S-412; ice S-411).
- Part 9 date dependency and line suppression engine.
- Network download, SECOM (IEC 63173-2), S-57 / S-63, encryption, permits.
- Any drawing change or `mm_to_px` change. No screenshot gate for this tip.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_annex_e_render` | native `s100_tests`; Ubuntu + Win; MUST NOT SKIP; no O1 a/b |
| existing native tests | unchanged |
| `viewer_*` | untouched |
| `.github/workflows/ci.yml` | no change |

---

## Failure face

Bare `CHECK` / `assert` / `cmake FATAL_ERROR`. Do **not** invent `RENDER-*` / `ANNEXERENDER-*` failure codes or a second CTest name.
