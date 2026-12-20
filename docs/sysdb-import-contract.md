# System Database: persistent store + exchange-set batch import (rev 1) (Closed — IHO-S100-SYSDB-IMPORT)

Owner: SoftwareArchitecture (2026-12-09). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-SYSDB-IMPORT`**. CTest: **`s100_sysdb_import`** — do **not** invent a second CTest name or `SYSDB-*` / `SENC-*` failure-face prefixes.

**Status: Closed / Done (2026-12-09)** — Eng tip-truth on `main` is **`eb4e1372cdf9f82931dfa141a6c7653abfb06e32`** (includes feature `d511cff` and the `powerup_self_check` dispatch fix `7ea5ff9`; Windows rename of `is_subset` parameter `small` → `subset`). Eng CI [48221773891](https://github.com/MasterLivens/S100/actions/runs/48221773891) dual-green (Ubuntu 11:37:12 / Windows 11:38:41 Asia/Shanghai; `s100_sysdb_import` Passed Ubuntu 48/48 and Windows 41/41). Open `140cd76` / Open CI [48208999610](https://github.com/MasterLivens/S100/actions/runs/48208999610) dual-green. Base before Open `180d6f2`. Format **A** landed: verbatim exchange-set bytes + internal index; restore byte-identical including `CATALOG.SIGN`. Next: **TBD** (do **not** invent). This Closed docs commit is local until Tester gates that SHA; do not treat Eng CI `48221773891` as a test of the later Closed docs SHA. Formal Closed is after this Closed docs commit is on `main` and its Close CI is dual-green.

**Planner BRIEF:** `/workspace/research/iho-s100-sysdb-import/BRIEF.md`. MIN YE asked for a complete usable S-100 system and named, as the first step, batch import into the machine's internal store. Arch named this case-id. Scale-based dataset selection (S-98 Annex E), overlay layers (including weather S-412 / ice S-411) and network download / SECOM are **not** this tip and get **no** case-id here.

---


## Slice close — IHO-S100-SYSDB-IMPORT 2026-12-09

**Status: Closed / Done** (docs close after Eng tip-truth).

- Evidence: `origin/main` `eb4e137`; Eng CI [48221773891](https://github.com/MasterLivens/S100/actions/runs/48221773891) Ubuntu+Win dual-green; native `s100_sysdb_import` Passed on both. Open tip `140cd76` / Open CI [48208999610](https://github.com/MasterLivens/S100/actions/runs/48208999610). Intermediate `647fede` only added S-101 default text-collision-on render snapshots; its own CI failed on Windows because it still had the `small` parameter, and `eb4e137` superseded it.
- Landed (format **A**): `SystemDatabase` stores each accepted import as a verbatim copy under `imports/<id>/` plus an internal index. `restore_import` writes that import back byte-identical, including `CATALOG.XML` and `CATALOG.SIGN`. Whole-set `VerifyPolicy::Enforce` failure writes nothing.
- Duplicate policy as frozen: same edition + identical series bytes → idempotent; same edition + different bytes → reject that series; older edition → reject; newer edition or re-issue → replace current. Update-chain rejects keep the Closed `UpdateRejectCode` and do not advance the applied update past the good prefix.
- Not in this close: S-98 Annex E scale selection, overlay layers, network download / SECOM, S-57 / S-63. No further case-id. `IHO-S101-FONT-UNIT` and `IHO-S101-FONT-SIZE` stay Closed.

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 §4.1, quoting IMO MSC.530(106)/Rev.1 §3.4 | System Database = a database **in the manufacturer's internal ECDIS format**, resulting from the **lossless transformation** of the ENDS contents and its updates; ECDIS accesses it for display and other navigational functions. MSC.530(106) replaced the older SENC concept of MSC.232(82). |
| S-98 Ed 2.0.0 §21 | The ECDIS must support import of exchange set contents into the System Database. |
| S-98 Ed 2.0.0 §20.5 | New dataset: install. New Edition: replace the old Edition and its updates. Re-issue: replace the original dataset and its updates up to the issue. Update: apply the numbered update. Cancellation: delete as per S-100 17-4.4.1. These are already implemented by the Closed update-chain / cancel-reissue / edition contracts; this tip **calls** them, it does not restate or change them. |
| S-100 Ed 5.2.0 Part 17 §17-4.2; Part 8 §8-5.3.3 | The exchange set (`CATALOG.XML`, `CATALOG.SIGN`, `S100_ROOT` …) is the nominal transfer form. |

No standard defines an external file format called SENC. The internal layout below is ours. The external form stays the Part 17 exchange set.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Internal format = option A (verbatim exchange-set bytes + internal index).** Each accepted import stores a byte-for-byte copy of the exchange-set root as delivered: `CATALOG.XML`, `CATALOG.SIGN`, datasets, updates, support files, catalogues, per-file signatures, under the original relative paths. An internal index records, per dataset series, product, dataset identity (existing `exchange_member_key`), edition, latest **applied** update, which stored import holds the files, and whether the series is current. The index format is internal; it is never exported as part of a restored exchange set. |
| 2 | **Rejected: option B** (serialize the parsed in-memory model into a new format and write ISO 8211 / HDF5 / GML back). The repo has no writer, and byte-identical re-encoding of ISO 8211 / HDF5 is not guaranteed. A already lets the system read its store through the existing loaders (`parse_exchange_catalogue`, `group_cell_series`, `open_cell_series`), so B is not needed for the system to access the store. |
| 3 | **Persistence.** After the process ends, reopening the store root from disk recovers the index and the stored imports. A CTest proves this by closing the store object and opening the same root again; no in-memory cache may stand in for the disk. |
| 4 | **Batch import.** One call imports one exchange set; several exchange sets are imported by repeated calls, each its own stored import. Import runs the existing signature verification with the library default `VerifyPolicy::Enforce`. No skip switch, no `--allow-unsigned`. |
| 5 | **Signature failure = whole exchange set rejected, nothing written** (Closed signature contract: `CATALOG.SIGN` missing/invalid → whole exchange set rejected; nothing installs). |
| 6 | **Update chain per series = existing Closed rules, unchanged.** Ordering, duplicate/gap/reversed, edition mismatch, cancel/reissue, re-issue skip all keep their Closed `UpdateRejectCode` outcomes. A rejected update is **not applied** and does **not** advance that series' applied update number; the good applied prefix stays, exactly as the Closed contract already keeps base + applied prefix. Do not add new reject codes. |
| 7 | **Restore is in this tip (library API).** Given a stored import, write out an exchange-set directory that is **byte-identical** to the source exchange set, including `CATALOG.XML`, `CATALOG.SIGN` and every signature file. This is the proof of "lossless". It is not a new external format. No new CLI flag is required; a CLI is optional and not a MUST. |
| 8 | **Duplicate import — same dataset, same edition** (identity = existing `exchange_member_key`): see the table below. |
| 9 | **Atomic write.** Copy an import into a temporary directory inside the store root, then rename into place and update the index last. A crash mid-import must not leave a half-written import marked current. |
| 10 | **Binary copy.** Stored and restored files are copied as raw bytes. Do not apply text/CRLF conversion on Windows. Signed fixtures stay `-text` as in the Closed signature contract. |
| 11 | **CTest nailed: `s100_sysdb_import`**, native `s100_tests s100_sysdb_import`. Ubuntu + Windows, MUST NOT SKIP, **no** Win O1 a/b, **no** new `viewer_*`, **no** `ci.yml` change. Failure face = bare CHECK / cmake `FATAL_ERROR`. |
| 12 | **Out of this tip:** scale / viewport dataset selection (S-98 Annex E), overlay layers, network download / SECOM, S-57 / S-63, encryption and permits, display changes, new external format. Do **not** reopen Closed `IHO-S101-FONT-UNIT`, `IHO-S101-FONT-SIZE`, update-chain, cancel-reissue, edition or signature tips. |

### Duplicate import of the same dataset and same edition

| Incoming vs stored current | Result |
|---|---|
| Same edition, and the series files (base + its updates) are **byte-identical** | **Idempotent success.** Current unchanged. Do not store a second copy of identical bytes. |
| Same edition, series files **differ** | **Reject this series.** Keep the stored current. Do not keep both as current. Other series in the same verified exchange set are still imported. |
| Incoming **newer** edition, or a re-issue | Follow Closed cancel-reissue / edition rules: the new edition or re-issue becomes current and replaces the old edition and its updates. Earlier stored import snapshots are kept so each original import can still be restored. |
| Incoming **older** edition | **Reject this series.** Do not downgrade the stored current. |
| Incoming update continuing the stored series | Apply through the existing update chain (decision 6). |

The standard does not spell out a separate "same edition delivered twice" case; §20.5 covers new dataset, new edition, update, re-issue and cancellation. The idempotent / reject split above is **our** internal rule, chosen so restore stays unambiguous and a differing file cannot silently replace an installed one.

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | Import a signed exchange set (e.g. `testdata/s101/signatures/positive`), close the store, reopen the root: index lists the same dataset series with the same edition / applied update | MUST |
| 2 | Restore that stored import: every file byte-identical to the source, including `CATALOG.XML` and `CATALOG.SIGN` | MUST |
| 3 | Import an exchange set whose signature verification fails under `Enforce` (e.g. `missing_sign` or `bad_catalog_sign`): import fails and the store gains no import and no index entry | MUST |
| 4 | Import twice the same exchange set: second import is idempotent; one stored copy; current unchanged | MUST |
| 5 | Same dataset, same edition, differing bytes: series rejected, stored current unchanged | MUST |
| 6 | Newer edition replaces current; older edition is rejected (existing edition / re-issue fixtures under `testdata/s101/updates/`) | MUST |
| 7 | Out-of-sequence / corrupt update: existing Closed `UpdateRejectCode`; applied update number not advanced past the good prefix | MUST |
| 8 | Existing tests unchanged, including `s101_font_unit`, `s101_font_size`, `exchange_signature`, `exchange_update_robustness`, `exchange_cancel_reissue`, `exchange_edition_hardening` | MUST |

Fixtures: reuse existing `testdata/` exchange sets. If a case needs a differing same-edition copy, build it in the test's temporary directory from an existing fixture; do not modify tracked fixtures.

---

## Out of this tip

- S-98 Annex E selection of which datasets to load / unload by viewport and mariner-selected scale.
- Overlay layers (S-102 / S-104 / S-111 / S-124 as switchable overlays; weather S-412; ice S-411).
- Network download, SECOM (IEC 63173-2).
- S-57 / S-63, encryption, permits.
- Any drawing change. No screenshot gate for this tip.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_sysdb_import` | native `s100_tests`; Ubuntu + Win; MUST NOT SKIP; no O1 a/b |
| existing native tests | unchanged |
| `viewer_*` | untouched |
| `.github/workflows/ci.yml` | no change |

---

## Docs sync

- Case id `IHO-S100-SYSDB-IMPORT` in `docs/testing/iho-ctest-case-ids.md` — **Closed / Done** this docs close.
- `docs/architecture.md`, `docs/PROJECT_PLAN.md`, `docs/PROJECT_STATUS.md`, `docs/PROJECT_HANDOFF.md`, `docs/engineering-handoff.md`, `README.md`: next item is this tip. `IHO-S101-FONT-UNIT` stays Closed.

---

## Eng tip-truth (2026-12-09, Asia/Shanghai)

Open docs tip `140cd76` is on `main`. This Eng tip-truth implements format **A**. The later Closed docs tip is the slice close above: **Closed / Done**.

- `SystemDatabase` (`include/s100/sysdb.hpp`, `src/core/sysdb.cpp`): persistent store root with an internal index and verbatim exchange-set copies under `imports/<id>/`. Import verifies the whole set under `VerifyPolicy::Enforce` with the configured trust (default builtin IHO). A whole-set signature failure writes nothing. Per-series decision uses the existing update chain (`open_cell_series` with `VerifyPolicy::Off` after the whole-set check).
- Same edition and byte-identical series files: idempotent, no second stored copy. Same edition and differing series files: `RejectedDuplicate`, stored current unchanged. Newer edition or catalogue purpose `reissue`: replace current; earlier stored snapshots stay for restore. Older edition: `RejectedOlderEdition`. Continuing update that advances the applied update: `UpdateApplied`. Out-of-sequence or corrupt update: existing `UpdateRejectCode`, applied update stays at the good prefix.
- `restore_import` copies a stored import to a destination directory, byte-identical, including `CATALOG.XML` and `CATALOG.SIGN`.
- Native CTest **`s100_sysdb_import`**. Edition and update cases use signed copies built in a temp directory with the test DS key; tracked fixtures are unchanged. No `ci.yml` change, no new `viewer_*`, no drawing change.
