# PC FontSize / TextScale unit investigation (rev 1) (Closed — IHO-S101-FONT-SIZE)

Owner: SoftwareArchitecture (2026-12-05). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S101-FONT-SIZE`** (**Closed / Done** 2026-12-05). CTest: **`s101_font_size`** — **do not** invent a second CTest name / `FONTSIZE-*` / `FONT-*` / `S101FONT-*` failure-face prefixes. Supersedes Open on tip `f93b7b2` (Open CI [`47486362056`](https://github.com/MasterLivens/S100/actions/runs/47486362056)).

**Status: Closed / Done (2026-12-05)** — Eng tip-truth **`a2fc864`**; Eng CI [`47491695585`](https://github.com/MasterLivens/S100/actions/runs/47491695585) dual-green (Ubuntu 15:02:01 / Windows 15:02:58 Asia/Shanghai; `s101_font_size` on native `s100_tests` — **no Win O1 a/b**); Open `f93b7b2` / Open CI [`47486362056`](https://github.com/MasterLivens/S100/actions/runs/47486362056); base before Open `3d2a569` (CI [`47350961810`](https://github.com/MasterLivens/S100/actions/runs/47350961810)). Tip-truth: in-tree citations completed; `FontSize` / `LocalOffset` units remain **unresolved** from in-repo sources; `TextScale` / `bodySize` N/A or unresolved as recorded; helper `include/s100/text_size.hpp` + CTest **`s101_font_size`** record status quo (`FontSize:10` @96 DPI applied size **38**); **no** change to `mm_to_px` policy or text/symbol/line drawing. Contract display stays **rev 1**. Next: **TBD** (do **not** invent; a unit correction is **not** this Closed tip).

**Planner freeze (kept — rev 1):** case id **`IHO-S101-FONT-SIZE`**; this tip **first** checks PC `FontSize` / `bodySize` and DPI / TextScale normative units and writes a unit-contract draft; may record status quo under fixed conditions. **Do not** replace millimetres with pixels, and **do not** apply an empirical global scale. **Eng must not change `mm_to_px` or text drawing before an approved unit contract** (the approval for *this* tip is the investigation draft, not a drawing change). CTest was unnamed in-tree — Architecture pins **`s101_font_size`** here; others must not invent a name. Third-party compare cannot replace standard clauses. Do not edit official Lua / catalogues; do not casually change millimetre conversion for symbols or linework; do not reopen Closed tips.

---

## Slice close — IHO-S101-FONT-SIZE 2026-12-05

**Status: Closed / Done** (formal docs close after Eng tip-truth — **not** a unit-policy change / drawing fix / SHIM reopen).

- Evidence: Eng tip-truth `a2fc864`; Eng CI [47491695585](https://github.com/MasterLivens/S100/actions/runs/47491695585) — Ubuntu+Win dual-green; native `s101_font_size` (MUST NOT SKIP); **no Win O1 a/b**. Open tip `f93b7b2` / Open CI [47486362056](https://github.com/MasterLivens/S100/actions/runs/47486362056) dual-green. Base before Open: `3d2a569`.
- Tip-truth landed: unit-contract draft citation rows filled from in-tree S-101 PC 2.0.0 and code comments; `FontSize` / `LocalOffset` units **unresolved** (not assumed mm or px); `TextScale` confirmed absent on the C++ viewer path and not a PC 2.0.0 context parameter (standard requirement not citable in-repo); `bodySize` N/A in-tree. Extracted current conversion into `include/s100/text_size.hpp`; viewer uses it with intended identical numeric results. CTest **`s101_font_size`** records parse of `FontSize:10` (and default 10) and 96 DPI applied pixel size **38**.
- Drawing policy unchanged: no change to `mm_to_px` formula, text pixel floor, 2.5 fallback, symbol or line millimetre conversion, or official Lua / catalogues.
- Failure face stays bare CHECK / cmake `FATAL_ERROR` — do **not** invent `FONTSIZE-*` / `FONT-*` / `S101FONT-*`.
- **Notes:** next **TBD** (do **not** invent). A later tip would implement any approved unit correction; this Closed tip is not that work. Contract display stays **rev 1**. SHIM / LOAD / DISP-REF / DISPLAY / EDITION / CANCEL / UPD / SIG / FASC / BRIDGE already Closed (do **not** reopen).
- Boundaries: ≠ unit correction; ≠ EncDotNet/NIWC as normative unit; ≠ SHIM reopen.
- **Non-goals this close:** inventing the follow-on tip id / `FONTSIZE-*` prefixes; changing `mm_to_px` or text drawing; treating 38-vs-10 as proof the standard unit is wrong; reopen Closed tips; Win O1 a/b / `ci.yml` / new `viewer_*`.


---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Scope = investigation + unit-contract draft + status-quo record.** This tip does **not** change text, symbol, or line drawing policy. A later tip (id **TBD**, do not invent) would implement any approved unit correction. |
| 2 | **CTest nailed:** **`s101_font_size`**. Register as native `s100_tests s101_font_size` (same family as `s102_*` / `test_load`). Ubuntu+Win, MUST NOT SKIP, **no Win O1 a/b**, **no** new `viewer_*` CTest, **no** `ci.yml` change. |
| 3 | **Current implementation (as of base `3d2a569`, to record, not to treat as proven normative):** `FontSize` is parsed as a bare number (default 10) in `src/core/drawing_instructions.cpp`. Viewer `mm_to_px` is `mm * logicalDpiX / 25.4` (device default 96). Text uses `setPixelSize(max(8, lround(px)))`; if `font_size <= 0` the viewer substitutes 2.5 before conversion. `LocalOffset` also goes through `mm_to_px`. At 96 DPI, `FontSize:10` raw ≈ `10*96/25.4` and applied pixel size is **38**. No `TextScale` application was found on the C++ viewer path at Open time — Eng must confirm and cite. |
| 4 | **Two existing pixel conventions (document only, do not “fix” in this tip):** `mm_to_px` uses device DPI (≈0.2646 mm/px at 96); `compute_view_scale_denom` assumes 0.28 mm/px. Do not conflate them with the FontSize unit question. |
| 5 | **Visual clue ≠ verdict:** PC `FontSize:10` looking ≈38 px here vs a historical EncDotNet note of ≈10 px is a starting observation only. EncDotNet / NIWC may be used as optional auxiliary notes; they **cannot** replace S-100 / S-101 / PC 2.0.0 clauses. |
| 6 | **Allowed plumbing:** Eng may extract the current conversion and applied text pixel-size rule into a testable helper used by the viewer, **provided numeric results stay identical**. That is not a unit-policy change. |
| 7 | **Forbidden in this tip:** changing `mm_to_px`, the text pixel floor, default 2.5 substitution, symbol `scale_factor * mm_to_px(1.0)`, or line width/dash millimetre conversion; editing official Lua / catalogues; empirical 3.8 (or similar) global scale; treating “mm vs px” as already decided. |
| 8 | **Failure face:** bare CHECK / cmake `FATAL_ERROR` only — do **not** invent `FONTSIZE-*` / `FONT-*` / `S101FONT-*`. |
| 9 | **Closed next:** **TBD** — do **not** invent. |
| 10 | **case-ids / docs:** register **Active / Open** this tip → **Closed / Done** on docs-close; soft-sync architecture, plan, status, handoff pointers. |

---

## MUST (hard fail, exit ≠ 0) vs draft / WARN

| Check | Severity | Mechanism |
|-------|----------|-----------|
| Tip CTest **`s101_font_size`** registered and runs Ubuntu+Win (MUST NOT SKIP) | **MUST** | CTest / cmake |
| Parse `FontSize:10` (and the documented default) from a drawing-instruction string into `text_style.font_size` | **MUST** | `s101_font_size` |
| Status-quo 96 DPI record: raw conversion of 10 equals `10 * 96 / 25.4`; applied text pixel size equals `max(8, lround(raw))` == 38 | **MUST** | `s101_font_size` |
| `mm_to_px` formula, text pixel floor, 2.5 fallback, symbol/line millimetre conversion, official Lua/catalogues, and Closed tip-truths unchanged | **MUST** | review / CTest |
| Unit-contract draft cites the in-tree S-101 PC 2.0.0 plus applicable S-100 / S-101 portrayal clauses for `FontSize`, `LocalOffset`, and TextScale; unresolved items are marked unresolved; third-party notes are labelled auxiliary only | **MUST** | this contract (Eng completes the citation rows) |
| No second CTest name / `FONTSIZE-*` / `FONT-*` / `S101FONT-*` prefixes | **MUST** | review |
| Ubuntu + Win native dual-green; **no** Win O1 a/b; **no** `ci.yml` change | **MUST** | CI |
| EncDotNet / NIWC pixel compare | **WARN / optional / manual** | must not hard-gate this tip; cannot replace citations |

CTest target `s101_font_size` fails only on MUST rows. Failure face = bare CHECK / cmake `FATAL_ERROR`.

---

## Unit-contract draft (to complete this tip; not a drawing change)

Fill citations against the catalogues and standards actually used in this repo. Do not treat a blank as “pixels” or “millimetres already proven.”

| Topic | Current implementation (base `3d2a569` / Open `f93b7b2`) | Normative unit / clause (cite) | Status |
|-------|----------------------------------------|--------------------------------|--------|
| PC `FontSize` (S-101 PC 2.0.0 Lua typically `FontSize:10`) | Bare number; default 10 (`src/core/drawing_instructions.cpp`, `TextStyle::font_size`); drawn as millimetres via `mm_to_px` (`src/viewer/main.cpp`, helper `include/s100/text_size.hpp`). At 96 DPI, `FontSize:10` raw = `10*96/25.4`, applied pixel size **38**. | In-tree S-101 PC 2.0.0 `Rules/PortrayalModel.lua` uses the `FontSize:` token and comments a default of 10, but does not state a unit. `portrayal_catalogue.xml` `<context>` has no `FontSize` parameter. Parser comments cite S-100 Part 9a clause 9a-11.2 / Table 9a-4 for the instruction vocabulary; those in-tree comments also do not state a unit. **Unit (mm vs px) unresolved from in-repo sources.** | Unresolved (unit) |
| `LocalOffset` (often 3.51 in the same instruction strings) | Two bare numbers; drawn as millimetres via `mm_to_px`. Header comments assume mm. | In-tree PC 2.0.0 `PortrayalModel.lua` example `'LocalOffset:0,0;FontColor:CHBLK'`; same Part 9a 9a-11.2 / Table 9a-4 vocabulary cite in the parser. No in-tree unit clause. **Unit unresolved from in-repo sources.** | Unresolved (unit) |
| TextScale / display scale participation | Confirmed absent on the C++ viewer path (no `TextScale` in `src/` or `include/`). Not applied in `prepare_text_job`. | Not a context parameter in in-tree S-101 PC 2.0.0 `portrayal_catalogue.xml` `<context>` (parameters present: SafetyDepth, SafetyContour, FourShades, ShallowContour, DeepContour, ShallowWaterDangers, PlainBoundaries, SimplifiedSymbols, FullLightLines, RadarOverlay, IgnoreScaleMinimum, NationalLanguage). Whether S-100 / S-101 requires TextScale cannot be cited from in-repo sources. **Unresolved.** | Unresolved (absent in-tree; standard requirement not citable here) |
| `bodySize` (if present in PC / standard, not only in notes) | No occurrences in `src/`, `include/`, `tests/`, or `catalogues/S-101/PC_2.0.0` (other than this contract). | Not present in the in-tree PC 2.0.0 catalogue or C++ code. No in-repo standard excerpt to cite. **N/A in-tree; standard meaning unresolved.** | N/A in-tree |
| Device DPI vs 0.28 mm/px view-scale assumption | `mm_to_px` uses device `logicalDpiX` (≈0.2646 mm/px at 96). `compute_view_scale_denom` in `src/viewer/main.cpp` assumes 0.28 mm/px. Unchanged this tip. | Related but distinct from the FontSize unit question; both are implementation conventions recorded here, not a new normative decision. | Document only |
| Auxiliary EncDotNet / NIWC look (historical ≈10 px vs ≈38 px) | Clue only | Not a substitute for the rows above | Auxiliary |

A drawing-policy decision (keep millimetres, switch units, apply TextScale, etc.) remains **out of this Closed tip**. In-repo citation rows are complete; units stay unresolved until a later approved contract says otherwise.

**Eng investigation (2026-12-05, Asia/Shanghai), status-quo record only:** extracted the current `mm_to_px` formula and applied text pixel-size rule into `include/s100/text_size.hpp` for CTest `s101_font_size`; viewer results are intended to stay numerically identical. No change to `mm_to_px` policy, the pixel floor, the 2.5 fallback, symbol or line millimetre conversion, or official Lua / catalogues. Citation rows above are filled from in-tree PC 2.0.0 and code comments only; blank units are marked **unresolved**, not assumed to be millimetres or pixels. A later tip (id **TBD**) would implement any approved unit correction.


---

## Out of this tip

| Item | Notes |
|------|-------|
| Change `mm_to_px` or text/symbol/line drawing to match a third-party look, swap mm for px, or apply an empirical scale | **Forbidden** |
| Edit official Lua / portrayal catalogues | **Forbidden** |
| Reopen Closed tips or change their oracles (incl. SHIM, LOAD, DISP-REF, DISPLAY, collision, SCAMIN, …) | **Forbidden** |
| New `viewer_*` CTest / Win O1 a/b / `ci.yml` change | **OUT** |
| Harden EncDotNet/NIWC soft compare to a hard gate | **OUT** |
| Invent the follow-on implementation tip id | **OUT** |

---

## Predecessor / Reuse vs tip-truth

| Item | Role |
|------|------|
| `origin/main` `3d2a569` / CI `47350961810` | Open base (docs resume; dual-green) |
| `S102-GRID-SHIM-RETIRE` Closed `33509ef` / Eng `14e27bc` | Last implementation Closed — **do not reopen** |
| Soft Backlog notes in architecture / plan / handoff | Promoted then **Closed** this tip — not a prior tip-truth |
| Open `f93b7b2` / Open CI `47486362056` | Open docs + Active register |
| Eng tip-truth `a2fc864` / Eng CI `47491695585` | Landed investigation + `s101_font_size` — **Closed** this tip |
| `src/core/drawing_instructions.cpp` FontSize parse | Reuse (recorded; not changed) |
| `src/viewer/main.cpp` `mm_to_px` / `prepare_text_job` | Reuse (helper extract only; results unchanged) |

---

## Win / CI policy

| Path | Win @ Closed Eng tip `a2fc864` | Notes |
|------|-----------------|-------|
| **`s101_font_size`** (this tip) | **no O1 a/b** | native `s100_tests`; Ubuntu+Win same |
| `s100_tests` / existing native tests | unchanged | do not drop or rewrite |
| `viewer_*` / golden / disp-ref / display_compare | untouched | do **not** pull into this tip |
| `.github/workflows/ci.yml` | **no change** | Win `viewer_*` exclude stays |

---

## Docs sync

- Case id in `docs/testing/iho-ctest-case-ids.md` — **Closed / Done** this tip.
- `docs/architecture.md` **next** → **TBD**.
- Soft sync: `docs/PROJECT_PLAN.md`, `docs/PROJECT_STATUS.md`, `docs/PROJECT_HANDOFF.md`, README pointer.

## Non-goals

Change `mm_to_px` or text/symbol/line drawing; replace millimetres with pixels or apply an empirical global scale; edit official Lua / catalogues; reopen SHIM / LOAD / DISP-REF / DISPLAY-COMPARE / EDITION / CANCEL / UPD-* / SIG* / FASC / BRIDGE / POWERUP* / SCAMIN / SESSION-PICK / CATALOGUE / TIMELINE / PC-WIRE / S-124 / S-111 / S-104 / QBC / UNCERT / DEEPEN / collision; invent a second CTest / `FONTSIZE-*` / `FONT-*` / `S101FONT-*` / Closed-next tip name; new `viewer_*` CTest / Win O1 a/b / `ci.yml` change; treat EncDotNet or NIWC as the normative unit; claim the 38-vs-10 look already proves the standard unit is wrong.
