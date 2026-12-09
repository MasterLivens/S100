# PC FontSize unit decision (rev 1) (Closed — IHO-S101-FONT-UNIT)

Owner: SoftwareArchitecture (2026-12-08). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S101-FONT-UNIT`** (**Closed / Done** 2026-12-09). CTest: **`s101_font_unit`** — **do not** invent a second CTest name / `FONTSIZE-*` / `FONT-*` / `FONTUNIT-*` / `S101FONT-*` failure-face prefixes. **≠** Closed `IHO-S101-FONT-SIZE` / CTest `s101_font_size` (do **not** reopen or rewrite that oracle).

**Status: Closed / Done (2026-12-09)** — Eng tip-truth **`629ed9d2ad7a61ab98a7eece56c74d53f00944f3`**; Eng CI [`48204264379`](https://github.com/MasterLivens/S100/actions/runs/48204264379) dual-green (Ubuntu 09:25:39 / Windows 09:27:15 Asia/Shanghai; native `s101_font_unit` Passed Ubuntu+Win — **no Win O1 a/b**); Open `d29346d` / Open CI [`48200001019`](https://github.com/MasterLivens/S100/actions/runs/48200001019) dual-green; base before Open `b0bd695` (Close CI [`47493718407`](https://github.com/MasterLivens/S100/actions/runs/47493718407)). Tip-truth: unit decision **A** landed on the viewer text path (`pt_to_px = pt * dpi / 72`; `font_size <= 0` → 10; floor 8; `FontSize:10` @96 DPI applied **13**). `mm_to_px` unchanged for LocalOffset / symbols / linework. Closed `s101_font_size` oracle remains applied **38**. Contract display stays **rev 1**. Next: **TBD** (do **not** invent). This Closed docs commit is local until Tester gates that SHA; do not treat Eng CI `48204264379` as a test of the later Closed docs SHA.

**Planner freeze (kept — rev 1):** new tip, **do not reopen** Closed `IHO-S101-FONT-SIZE`. Baseline `b0bd695`. Settle the unit contract first; **do not** default to pixels-as-unit or millimetres-as-unit without citing. Drawing change only after this Open tip (approved unit decision) lands. Official notes from BRIEF: Part 9a FontSize is **points** (initial 10); Part 9 `bodySize` has no unit; collected S-100/S-101/S-98/S-164 text does **not** define 1 point length; CSS 2.1 `pt` = 1/72 in is an adjacent reference via Part 9 SVG Profile, **not** an S-100 explicit FontSize binding. CTest name left for Architecture — pinned here as **`s101_font_unit`**. Before any Eng tip-truth push that changes drawing: Tester before/after screenshots (MIN YE). Do not edit official Lua / catalogues; do not casually change millimetre conversion for symbols or linework; do not reopen Closed tips.

---

## Slice close — IHO-S101-FONT-UNIT 2026-12-09

**Status: Closed / Done** (docs close after Eng tip-truth — **not** a reopen of `IHO-S101-FONT-SIZE`).

- Evidence: Eng tip-truth `629ed9d`; Eng CI [48204264379](https://github.com/MasterLivens/S100/actions/runs/48204264379) — Ubuntu+Win dual-green; native `s101_font_unit` Passed Ubuntu+Win (MUST NOT SKIP); **no Win O1 a/b**. Open tip `d29346d` / Open CI [48200001019](https://github.com/MasterLivens/S100/actions/runs/48200001019) dual-green. Base before Open: `b0bd695`.
- Tip-truth landed: viewer text FontSize uses `applied_text_pixel_size_points` / `pt_to_px(pt, dpi) = pt * dpi / 72.0`. `font_size <= 0` substitutes **10** (Part 9a initial); applied `max(8, lround(...))`. At 96 DPI, `FontSize:10` and documented default 10 → applied **13**. Working binding **1 pt = 1/72 in** remains CSS 2.1 adjacent, **not** an S-100 literal.
- Unchanged: `mm_to_px` for LocalOffset, symbols, and linework. Closed CTest `s101_font_size` still expects applied **38** via `applied_text_pixel_size`.
- Failure face stays bare CHECK / cmake `FATAL_ERROR` — do **not** invent `FONTSIZE-*` / `FONT-*` / `FONTUNIT-*` / `S101FONT-*`.
- **Notes:** next **TBD** (do **not** invent). Contract display stays **rev 1**. `IHO-S101-FONT-SIZE` / SHIM / LOAD / DISP-REF / DISPLAY / EDITION / CANCEL / UPD / SIG / FASC / BRIDGE already Closed (do **not** reopen).
- Boundaries: ≠ reopen FONT-SIZE; ≠ LocalOffset/symbol/line mm-policy change; ≠ claim that S-100 literally defines 1 point = 1/72 inch.
- **Non-goals this close:** inventing the follow-on tip id; rewriting `s101_font_size`; changing `mm_to_px`; new `viewer_*` / Win O1 a/b / `ci.yml`.


---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Unit decision = option A (FontSize in points; working length 1 pt = 1/72 in).** S-100 Part 9a states FontSize / `bodySize` size **in points** (initial 10). This tip adopts **points** as the normative unit name for PC `FontSize` / text body size. For converting points to device pixels in this viewer, use **1 pt = 1/72 inch** (CSS 2.1), cited as the **working implementation binding** adjacent to Part 9’s SVG/CSS profile references — **not** claimed as an S-100 clause that literally says “1 point = 1/72 inch”. Mark that distinction in code comments and the CTest. |
| 2 | **Rejected for this tip:** option B (keep millimetre interpretation of FontSize) — conflicts with Part 9a “points” without a written deviation rationale we are willing to freeze. Option C — no additional citable S-100 length-of-point clause was found in the BRIEF corpus. |
| 3 | **Drawing change is in this tip (Eng tip-truth), not a later TBD tip.** After this Open docs tip is on `main`, Eng changes **only** the text FontSize → pixel path to the points formula. **Do not** change `mm_to_px` used for `LocalOffset`, symbols, or line millimetre conversion. **Do not** apply an empirical global scale (e.g. ÷3.8). |
| 4 | **Formula (MUST):** `pt_to_px(pt, dpi) = pt * dpi / 72.0`. Applied text pixel size: if `font_size <= 0`, substitute **10** (Part 9a initial); then `max(8, lround(pt_to_px(...)))`. At 96 DPI, `FontSize:10` → raw `10*96/72` ≈ 13.333… → applied **13**. |
| 5 | **Keep Closed `s101_font_size` oracle:** that CTest records the pre-correction status quo (applied **38** under mm interpretation). **Do not** edit its expected values. New CTest **`s101_font_unit`** asserts the points contract (applied **13** @96 DPI for FontSize 10 / default 10). |
| 6 | **CTest nailed:** **`s101_font_unit`**. Register as native `s100_tests s101_font_unit`. Ubuntu+Win, MUST NOT SKIP, **no Win O1 a/b**, **no** new `viewer_*` CTest, **no** `ci.yml` change. Failure face = bare CHECK / cmake `FATAL_ERROR` — do **not** invent `FONTSIZE-*` / `FONT-*` / `FONTUNIT-*` / `S101FONT-*`. |
| 7 | **LocalOffset:** remains **mm** (Part 9). Out of FontSize unit change; keep going through existing `mm_to_px`. Do not “fix” LocalOffset to points. |
| 8 | **TextScale:** still absent on the in-tree C++ viewer / PC 2.0.0 path (per Closed FONT-SIZE). This tip does **not** invent a TextScale apply path. |
| 9 | **Screenshots (MIN YE):** for the Eng tip-truth commit that changes drawing, Tester MUST attach before/after screenshots **before** APPROVE_PUSH. Open docs-only commit does not need drawing screenshots. |
| 10 | **≠ Closed tips:** do **not** reopen `IHO-S101-FONT-SIZE`, `S102-GRID-SHIM-RETIRE`, LOAD / DISP-REF / DISPLAY / EDITION / CANCEL / UPD / SIG / FASC / BRIDGE / … |
| 11 | **case-ids / docs:** register **Active / Open** this tip → **Closed / Done** on docs-close; soft-sync architecture, plan, status, handoff pointers. Contract path: **`docs/font-unit-contract.md`** (this file). Leave `docs/font-size-contract.md` as Closed FONT-SIZE history. |

---

## MUST (hard fail, exit ≠ 0)

| Check | Severity | Mechanism |
|-------|----------|-----------|
| Unit decision A written and frozen (points + working 1 pt = 1/72 in binding, with citation hierarchy) | **MUST** | this Open tip |
| Text FontSize → pixel path uses `pt * dpi / 72` (+ ≤0 → 10; floor 8) — not `mm_to_px` | **MUST** | Eng tip-truth + review |
| At 96 DPI, FontSize 10 / default 10 → applied pixel size **13** | **MUST** | CTest `s101_font_unit` |
| `mm_to_px` unchanged for LocalOffset / symbol / line millimetre paths | **MUST** | review / existing tests |
| Closed `s101_font_size` still expects applied **38** (status-quo oracle) | **MUST** | CTest `s101_font_size` |
| Native `s101_font_unit` on Ubuntu+Win; MUST NOT SKIP; **no Win O1 a/b** | **MUST** | CI |
| No `FONTSIZE-*` / `FONT-*` / `FONTUNIT-*` / `S101FONT-*` failure-face prefixes | **MUST** | review |
| No official Lua / catalogue edits; no Closed-tip oracle reopen | **MUST** | review |
| Before Eng tip-truth APPROVE_PUSH: Tester before/after screenshots | **MUST** | Tester gate |

## Out of this tip

| Item | Notes |
|------|-------|
| Reopen / rewrite Closed `IHO-S101-FONT-SIZE` / `s101_font_size` oracle | **Forbidden** |
| Change `mm_to_px` formula or symbol / line mm conversion | **Forbidden** |
| Treat EncDotNet ~10 px or CSS alone as the sole normative FontSize unit without Part 9a “points” | **Forbidden** |
| Empirical global scale (÷3.8 etc.) | **Forbidden** |
| Invent TextScale apply path / edit official Lua / catalogues | **OUT** |
| New `viewer_*` CTest / Win O1 a/b / `ci.yml` change | **OUT** |
| Invent next tip id after Closed | **OUT** |

---

## Predecessor / Reuse vs tip-truth

| Item | Role |
|------|------|
| `origin/main` `b0bd695` / Close CI `47493718407` | Open base (FONT-SIZE Closed; dual-green) |
| Open `d29346d` / Open CI `48200001019` | Open docs + Active register |
| Eng tip-truth `629ed9d` / Eng CI `48204264379` | Landed points text path + `s101_font_unit` — **Closed** this tip |
| Closed `IHO-S101-FONT-SIZE` / Eng `a2fc864` / `s101_font_size` | Prior investigation + status-quo — **do not reopen** |
| BRIEF `/workspace/research/iho-s101-font-unit/BRIEF.md` | Official evidence table (Part 9a points; CSS adjacent) |
| `include/s100/text_size.hpp` | Reuse file; Eng updates text applied-size helper to points formula; keep `mm_to_px` for mm paths |
| `src/viewer/main.cpp` text path | Tip-truth: call points-based applied size for fonts only |
| `src/core/drawing_instructions.cpp` FontSize parse | Reuse (bare number; unit is contract, not parse) |

---

## Win / CI policy

| Path | Win @ Closed Eng tip `629ed9d` | Notes |
|------|-----------------|-------|
| **`s101_font_unit`** (this tip) | **no O1 a/b** | native `s100_tests`; Ubuntu+Win same |
| **`s101_font_size`** (Closed FONT-SIZE) | unchanged | keep status-quo **38** oracle |
| `s100_tests` / existing native tests | unchanged | do not drop or rewrite unrelated oracles |
| `viewer_*` / golden / disp-ref / display_compare | untouched | do **not** pull into this tip |
| `.github/workflows/ci.yml` | **no change** | Win `viewer_*` exclude stays |

---

## Docs sync

- Case id in `docs/testing/iho-ctest-case-ids.md` — **Closed / Done** this tip.
- `docs/architecture.md` **next** → **TBD**.
- Soft sync: `docs/PROJECT_PLAN.md`, `docs/PROJECT_STATUS.md`, `docs/PROJECT_HANDOFF.md`, `docs/engineering-handoff.md`, README pointer.
- Closed history remains in `docs/font-size-contract.md`.

## Non-goals

Reopen FONT-SIZE / SHIM / LOAD / DISP-REF / DISPLAY / EDITION / CANCEL / UPD / SIG / FASC / BRIDGE; change LocalOffset or symbol/line mm policy; claim S-100 literally binds “1 point = 1/72 inch” without the working-binding caveat; invent second CTest / `FONTUNIT-*` prefixes / Closed-next tip name; new `viewer_*` / Win O1 a/b / `ci.yml`.

## Eng tip-truth (2026-12-09, Asia/Shanghai)

Open docs tip `d29346d` is on `main`; Open CI [`48200001019`](https://github.com/MasterLivens/S100/actions/runs/48200001019) Ubuntu+Win dual-green. This Eng tip-truth changes **only** the viewer text FontSize → pixel path to unit decision A:

- `pt_to_px(pt, dpi) = pt * dpi / 72.0` in `include/s100/text_size.hpp`.
- `applied_text_pixel_size_points`: `font_size <= 0` substitutes **10** (Part 9a initial); then `max(8, lround(pt_to_px(...)))`. Viewer `prepare_text_job` calls this helper.
- Working binding **1 pt = 1/72 in** is CSS 2.1 adjacent, **not** an S-100 clause that literally states that length.
- `mm_to_px` is unchanged (LocalOffset, symbols, linework).
- Closed `s101_font_size` still calls `applied_text_pixel_size` and still expects applied **38**.
- New native CTest **`s101_font_unit`**: `FontSize:10` and documented default 10 @96 DPI → applied **13**.

Eng tip-truth recorded here. The later Closed docs tip is this slice close above: **Closed / Done**. Screenshot gate was for the Eng tip-truth push, not for this docs-only close.
