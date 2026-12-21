# S-98 Annex E: Qt viewer SystemDatabase multi-dataset selection & mask clipping (rev 1) (Open — IHO-S100-VIEWER-ANNEX-E)

Owner: SoftwareArchitecture (2026-12-21). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-VIEWER-ANNEX-E`**. CTest: **`viewer_annex_e`** — do **not** invent a second CTest name or `VIEWERANNEXE-*` failure-face prefixes.

**Status: Open (2026-12-21, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`a314729ea9d7fb2feb6809bb63f0a5a11e91bba0`** (`IHO-S100-ANNEX-E-RENDER` formally Closed; CI [50706966938](https://github.com/MasterLivens/S100/actions/runs/50706966938) dual-green: Ubuntu 2026-12-21 09:24:48 Asia/Shanghai 52/52 / Windows 09:27:11 Asia/Shanghai 45/45 + 2 viewer tests). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **before/after comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-viewer-annex-e/BRIEF.md`. Wire the completed 4-step `s100_core` pipeline (`SystemDatabase` → `select_datasets_for_viewport` → `assign_masks` → `build_chart_render_plan`) into `s100_viewer` with per-dataset caching, `QPainter` mask clipping (preserving interior holes and overlapping masks), and `MultiPoint` `visible_points` rendering, while keeping existing single-cell mode and all 7 existing `viewer_*` tests at zero regression.

---

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 Annex E — Dataset Loading + Rendering Algorithms | Select datasets for the current viewport and MSVS (`SelectDataCoverages`), compute per-dataset obscuring masks (`AssignMasks`), sort active instructions globally across datasets (`RenderChartImage`), clip/mask non-point instructions against `dataset.mask`, and suppress masked points (`RenderInstruction`). |
| Existing viewer golden & collision contracts | Single-cell rendering, `mm_to_px`, font unit (`points`, `IHO-S101-FONT-UNIT`), text collision (`viewer_text_collision`), point-label collision (`viewer_point_label_collision`), and `viewer_golden` / `viewer_palettes` / `viewer_snapshot` / `viewer_s164_display_compare` / `viewer_disp_ref_compare` MUST remain at zero regression. |

Relation to Closed tips: consumes `SystemDatabase`, `select_datasets_for_viewport`, `assign_masks`, and `build_chart_render_plan` read-only without changing their public APIs or on-disk formats. Do **not** reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, CTest, module layout & CI policy:** Case id = **`IHO-S100-VIEWER-ANNEX-E`**; CTest = **`viewer_annex_e`** (offscreen Qt6 viewer test, **Ubuntu + Windows, MUST NOT SKIP**). Narrow-open `-R "^viewer_annex_e$"` in `.github/workflows/ci.yml` right next to `viewer_text_collision` and `viewer_point_label_collision` (keep `-E "viewer_"` for the other 5 `viewer_*` tests unchanged). Code lives in `src/viewer/main.cpp` (plus optional viewer-local helper header under `src/viewer/`); **no** Qt dependency in `s100_core`, **no** changes to `s100_core` public APIs or on-disk `SystemDatabase` formats, **no** new third-party dependencies. **Drawing screenshot gate:** SoftwareTester MUST produce comparison screenshots (multi-scale switching + mask clipping / hole visibility) before `APPROVE_PUSH`. Failure face = bare CHECK / `cmake FATAL_ERROR`. |
| 2 | **CLI & interactive entry points:** Add `--sysdb <dir>` and `--bbox <west>,<south>,<east>,<north>` to `s100_viewer` (all optional, 100% backward-compatible with single-cell mode): (a) `--sysdb <dir>` opens a `SystemDatabase` directory in multi-dataset Annex E mode; passing both `--sysdb` and a positional single-cell file is an error (exit `2`); (b) `--bbox <west>,<south>,<east>,<north>` sets deterministic initial WGS84 viewport bounds (`west < east`, `south < north`, finite; invalid prints error to `stderr` and exits `2`); when `--sysdb` is given without `--bbox`, initialize viewport to the union bounds of all S-101 primary coverages in the `SystemDatabase`; (c) composes cleanly with existing `--fc`, `--pc`, `--palette`, `--view-scale <denom>`, `--ignore-scamin`, `--snapshot <png>`, `--no-text-collision`, `--dump-text-boxes`, `--layers-on`, `--layers-off`. Also add a lightweight `Open SysDB...` directory-picker action in the viewer toolbar/menu. Cache loaded `Dataset`, portrayed `DrawingInstructions`, and `feature_id -> Feature*` per `dataset_key` so pan/zoom does not re-run Lua portrayal on already-cached datasets. |
| 3 | **`QPainter` mask clip-path construction (holes + overlapping masks):** Do **not** merge multiple overlapping `MaskPolygon`s via `Qt::OddEvenFill` (which XOR-flips overlaps back to visible). Construct the clip path in widget pixel coordinates per `CoverageMask` (cached per `mask_index` within each `paintEvent`): start with `QPainterPath clip; clip.addRect(viewport_rect);` (`Qt::WindingFill`); for each `MaskPolygon` `mp` in `mask.polygons`, build `poly_path` (`WindingFill`) from closed `mp.rings[0]`, subtract each interior hole `mp.rings[h]` (`h >= 1`) via `poly_path = poly_path.subtracted(hole_path)`, then subtract from clip via `clip = clip.subtracted(poly_path)`. For every non-point `PlannedRenderInstruction` with `item.apply_mask == true` and non-empty `plan.mask_for(item)`, wrap painting in `p.save(); p.setClipPath(clip, Qt::IntersectClip); ... p.restore();`. Pixels inside an interior hole remain visible unless another `MaskPolygon` covers that hole. |
| 4 | **Multi-dataset text collision, point anchors & `MultiPoint`:** Extend `TextJob` and `PointAnchor` with `std::string dataset_key` (empty `""` in single-cell mode, zero regression on existing tests). Pair point labels (`classify_point_labels`) by **`(dataset_key, feature_id)`** so two datasets sharing a numeric `feature_id` never cross-pair. Culled point instructions never enter `texts` or `point_anchors`. Surviving point-feature text instructions (`is_point && !apply_mask`) paint unclipped; non-point text instructions (`!is_point && apply_mask`) paint under their dataset's cached `QPainter` clip path. For `item.has_visible_points == true` (`MultiPoint`), paint **only** `item.visible_points` (preserving Z for soundings) with no clip path. |
| 5 | **ENC §12.5.1 `NODATA03` background fill:** Keep the existing `NODTA` solid background fill in both single-cell and `--sysdb` modes for this tip. Defer `NODATA03` hatch pattern, "No ENC Available" indication, overscale (`OVERSC01` / `X1.x`), and scale boundary lines (`SCLBDY51`) to the dedicated overscale / no-data indication slice. |
| 6 | **Out of this tip:** Overscale indication (`OVERSC01`, `X1.x`), scale boundary lines (`SCLBDY51`), `NODATA03` hatch pattern, multi-product overlay layers (S-102/S-104/S-111/S-124/S-412/S-411), online download / SECOM, S-57 / S-63, `mm_to_px` or font-unit changes, and reopening any Closed tip. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **Multi-scale selection switch changes rendered image:** Offscreen `s100_viewer --sysdb <tmp_db> --bbox ... --view-scale <small_scale> --snapshot <small.png>` vs `--view-scale <large_scale> --snapshot <large.png>` produces valid non-empty PNGs with distinct rendered content reflecting Annex E dataset selection at each scale | MUST |
| 2 | **Non-point mask clipping & interior-hole visibility:** When a larger-scale dataset (with or without an interior hole) overlaps a smaller-scale dataset in `--sysdb` mode, pixels inside the solid obscuring mask show the larger-scale dataset (the smaller-scale dataset's non-point fill/line is clipped away), pixels outside the mask show the smaller-scale dataset, and pixels inside an obscuring interior hole remain visible from the smaller-scale dataset | MUST |
| 3 | **Point culling & `MultiPoint` partial survival in viewer:** Points (and point-attached text) of the obscured smaller-scale dataset inside the mask do not paint; unmasked points outside the mask (or inside a hole) paint unclipped; partially masked `MultiPoint` renders only `visible_points` | MUST |
| 4 | **CLI validation & error handling:** Invalid `--bbox` (malformed or `west >= east` / `south >= north`), invalid `--sysdb` directory, or passing both `--sysdb` and a positional cell path exits with non-zero status (`2`) without crashing | MUST |
| 5 | **Dual-platform CI (`viewer_annex_e`):** `viewer_annex_e` passes on both Ubuntu and Windows (MUST NOT SKIP) with `.github/workflows/ci.yml` narrow-opening `^viewer_annex_e$` | MUST |
| 6 | **Zero regression on existing viewer & core tests:** All 7 existing `viewer_*` tests (Ubuntu) + `viewer_text_collision` & `viewer_point_label_collision` (Windows) + all 45+ native `s100_core` tests pass unchanged; Tester comparison screenshots attached before `APPROVE_PUSH` | MUST |

---

## Out of this tip

- Overscale indication (`OVERSC01`, `X1.x`), scale boundary lines (`SCLBDY51`), `NODATA03` hatch pattern.
- Overlay layers (S-102 / S-104 / S-111 / S-124; weather S-412; ice S-411).
- Network download, SECOM (IEC 63173-2), S-57 / S-63, encryption, permits.
- Changes to `mm_to_px`, font unit (`points`), or existing single-cell drawing.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `viewer_annex_e` | offscreen Qt6 viewer test; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_text_collision` and `viewer_point_label_collision` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert` / `cmake FATAL_ERROR`. Do **not** invent `VIEWERANNEXE-*` failure codes or a second CTest name.
