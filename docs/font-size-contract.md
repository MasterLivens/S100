# PC FontSize / TextScale unit investigation (rev 1) (Active / Open — IHO-S101-FONT-SIZE)

Owner: SoftwareArchitecture (2026-12-05). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S101-FONT-SIZE`** (**Active / Open** 2026-12-05). CTest: **`s101_font_size`** — **do not** invent a second CTest name / `FONTSIZE-*` / `FONT-*` / `S101FONT-*` failure-face prefixes.

**Status: Active / Open (2026-12-05)** — base **`3d2a569eb1a2fa842de1b7772ebf77febb9b5c42`** (`docs/PROJECT_STATUS.md` resume; push CI [`47350961810`](https://github.com/MasterLivens/S100/actions/runs/47350961810) Ubuntu+Win dual-green). MIN YE named this candidate as next at 2026-12-05 13:30 (Asia/Shanghai); Planner Open freeze same day. Oral “字体修改” follows the already-written investigation scope — **not** an instruction to change drawing immediately. **needs Eng** (not docs-close-only): investigate units, record status quo, complete the unit-contract draft. Contract display stays **rev 1**. After Closed next: **TBD** (do **not** invent; do **not** implement a unit correction in this tip).

**Planner freeze (kept — rev 1):** case id **`IHO-S101-FONT-SIZE`**; this tip **first** checks PC `FontSize` / `bodySize` and DPI / TextScale normative units and writes a unit-contract draft; may record status quo under fixed conditions. **Do not** replace millimetres with pixels, and **do not** apply an empirical global scale. **Eng must not change `mm_to_px` or text drawing before an approved unit contract** (the approval for *this* tip is the investigation draft, not a drawing change). CTest was unnamed in-tree — Architecture pins **`s101_font_size`** here; others must not invent a name. Third-party compare cannot replace standard clauses. Do not edit official Lua / catalogues; do not casually change millimetre conversion for symbols or linework; do not reopen Closed tips.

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
| 10 | **case-ids / docs:** register **Active / Open** this tip; soft-sync architecture, plan, status, handoff pointers. |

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

| Topic | Current implementation (base `3d2a569`) | Normative unit / clause (cite) | Status |
|-------|----------------------------------------|--------------------------------|--------|
| PC `FontSize` (S-101 PC 2.0.0 Lua typically `FontSize:10`) | Bare number; default 10; drawn as millimetres via `mm_to_px` | *TBD — cite PC / S-100 Part 9 / S-101* | Open |
| `LocalOffset` (often 3.51 in the same instruction strings) | Millimetres via `mm_to_px` | *TBD — cite* | Open |
| TextScale / display scale participation | No C++ viewer application found at Open | *TBD — does the standard require it? Is it absent here?* | Open |
| `bodySize` (if present in PC / standard, not only in notes) | *Confirm whether in-tree* | *TBD — cite or N/A with evidence* | Open |
| Device DPI vs 0.28 mm/px view-scale assumption | Two conventions coexist; not changed here | *TBD — related but distinct* | Document only |
| Auxiliary EncDotNet / NIWC look (historical ≈10 px vs ≈38 px) | Clue only | Not a substitute for the rows above | Auxiliary |

A drawing-policy decision (keep millimetres, switch units, apply TextScale, etc.) is **out of this tip** until this draft is completed and a later approved contract says so.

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
| Soft Backlog notes in architecture / plan / handoff | Promoted to **Active / Open** this tip — not prior tip-truth |
| `src/core/drawing_instructions.cpp` FontSize parse | Reuse (record; do not change) |
| `src/viewer/main.cpp` `mm_to_px` / `prepare_text_job` | Reuse (record; extract-only if needed; do not change results) |

---

## Win / CI policy

| Path | Win @ this Open | Notes |
|------|-----------------|-------|
| **`s101_font_size`** (this tip) | **no O1 a/b** | native `s100_tests`; Ubuntu+Win same |
| `s100_tests` / existing native tests | unchanged | do not drop or rewrite |
| `viewer_*` / golden / disp-ref / display_compare | untouched | do **not** pull into this tip |
| `.github/workflows/ci.yml` | **no change** | Win `viewer_*` exclude stays |

---

## Docs sync

- Case id in `docs/testing/iho-ctest-case-ids.md` — **Active / Open** this tip.
- `docs/architecture.md` **next** → **`IHO-S101-FONT-SIZE`** (this contract).
- Soft sync: `docs/PROJECT_PLAN.md`, `docs/PROJECT_STATUS.md`, `docs/PROJECT_HANDOFF.md`, README pointer.

## Non-goals

Change `mm_to_px` or text/symbol/line drawing; replace millimetres with pixels or apply an empirical global scale; edit official Lua / catalogues; reopen SHIM / LOAD / DISP-REF / DISPLAY-COMPARE / EDITION / CANCEL / UPD-* / SIG* / FASC / BRIDGE / POWERUP* / SCAMIN / SESSION-PICK / CATALOGUE / TIMELINE / PC-WIRE / S-124 / S-111 / S-104 / QBC / UNCERT / DEEPEN / collision; invent a second CTest / `FONTSIZE-*` / `FONT-*` / `S101FONT-*` / Closed-next tip name; new `viewer_*` CTest / Win O1 a/b / `ci.yml` change; treat EncDotNet or NIWC as the normative unit; claim the 38-vs-10 look already proves the standard unit is wrong.
