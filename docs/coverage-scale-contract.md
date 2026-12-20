# System Database: dataset coverage & display scale records (rev 1) (Closed — IHO-S100-COVERAGE-SCALE)

Owner: SoftwareArchitecture (2026-12-20). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-COVERAGE-SCALE`**. CTest: **`s100_coverage_scale`** — do **not** invent a second CTest name or `COV-*` / `SCALE-*` failure-face prefixes.

**Status: Closed / Done (2026-12-20)** — Eng tip-truth on `main` is **`1769996d2e1ee13556a89dc3bd164e3db072c159`**. Eng CI [50615779461](https://github.com/MasterLivens/S100/actions/runs/50615779461) dual-green (Ubuntu 2026-12-20 02:56:46 UTC-8, 49/49 Passed / Windows 2026-12-20 02:58:18 UTC-8, 42/42 Passed + 2 viewer tests; `s100_coverage_scale` Passed on both). Open `a0ce3b4` / Open CI [50608398444](https://github.com/MasterLivens/S100/actions/runs/50608398444) dual-green. Base before Open `d054426` (`IHO-S100-SYSDB-IMPORT` Closed). Next: **TBD** (do **not** invent). This Closed docs commit is local until Tester gates that SHA; do **not** treat Eng CI `50615779461` as a test of the later Closed docs SHA. Formal Closed is after this Closed docs commit is on `main` and its Close CI is dual-green.

**Planner BRIEF:** `/workspace/research/iho-s100-coverage-scale/BRIEF.md`. MIN YE asked for a complete usable S-100 system where viewing scale determines which charts load. This tip records each stored dataset's spatial coverage and display scales in the System Database as the prerequisite for later S-98 Annex E selection. **This tip records and queries only; it does not implement Annex E selection.**

---

## Slice close — IHO-S100-COVERAGE-SCALE 2026-12-20

**Status: Closed / Done** (docs close after Eng tip-truth).

- Evidence: `origin/main` `1769996`; Eng CI [50615779461](https://github.com/MasterLivens/S100/actions/runs/50615779461) Ubuntu+Win dual-green; native `s100_coverage_scale` Passed on both. Open tip `a0ce3b4` / Open CI [50608398444](https://github.com/MasterLivens/S100/actions/runs/50608398444) dual-green.
- Landed: `CATALOG.XML` `dataCoverage` polygon (exterior + interior rings) and strict positive integer display scale denominator parsing; `SystemDatabase` internal `<root>/coverages` sidecar (atomic write, backfill on `open()` for legacy Format A stores, never exported by `restore_import`); provenance & priority `DatasetFeature` > `CatalogueDataCoverage` > `CatalogueBoundingBox` > `DatasetBounds` with `primary` flag; version update / replacement / cancellation / rejection sync; non-ENC bounds via `Dataset::bounds()` and missing/malformed scales recorded as `std::nullopt`.
- Not in this close: S-98 Annex E dataset selection (`SelectDataCoverages` / `scaleBands`), overscale indication, overlay layers, network download / SECOM, S-57 / S-63, drawing or `mm_to_px` changes. No further case-id. Prior `IHO-S100-SYSDB-IMPORT`, `IHO-S101-FONT-UNIT`, `IHO-S101-FONT-SIZE`, and `IHO-SCAMIN-FILTER` stay Closed.

## Official basis

| Source | Point |
|--------|-------|
| S-98 Ed 2.0.0 Annex E ("Dataset Loading and Display (Rendering) Algorithms") | Selection operates on a collection of Data Coverages, each carrying a coverage polygon (`dataCoverage`), scale band attributes (`minimumDisplayScale`, `optimumDisplayScale`), and owning dataset. Scale attributes store the **denominator** (e.g. `22000` for 1:22,000; larger denominator = smaller scale). |
| S-98 Ed 2.0.0 §12.1.1 | S-101 features lie inside `DataCoverage` features, each carrying `optimumDisplayScale`, `minimumDisplayScale`, and `maximumDisplayScale`. |
| S-98 Ed 2.0.0 (non-ENC layers) | Non-ENC layers (e.g. S-102, S-104, S-111) may have no `DataCoverage` feature; if discovery metadata carries `minimumDisplayScale` / `maximumDisplayScale`, those define the suitable display scale range; when absent, no synthetic default is fabricated. |
| S-101 Ed 2.0.0 | Each ENC `DataCoverage` feature carries `optimumDisplayScale`, `minimumDisplayScale`, and `maximumDisplayScale` denominators. |
| S-100 Ed 5.2.0 Part 17 §17-4.5 | `S100_DatasetDiscoveryMetadata` may carry `boundingBox` (rectangle) and `dataCoverage` (`0..*` `S100_DataCoverage`, each with GML `boundingPolygon` in EPSG:4326 and optional `0..1` display scale denominators). |

Relation to Closed `IHO-SCAMIN-FILTER`: SCAMIN filters individual drawing instructions inside an **already loaded** dataset. This tip (and later Annex E) records dataset-level coverage and display scales used **before** loading. Do **not** reopen SCAMIN or `IHO-S100-SYSDB-IMPORT`.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id & CTest nailed:** Case id = **`IHO-S100-COVERAGE-SCALE`**; CTest = **`s100_coverage_scale`** (native `s100_tests s100_coverage_scale`, Ubuntu + Windows, MUST NOT SKIP, no Win O1 a/b, no new `viewer_*`, no `ci.yml` change). Failure face = bare CHECK / cmake `FATAL_ERROR`. |
| 2 | **Persistence layout = internal sidecar `<root>/coverages` (versioned, atomic).** Store coverage and display-scale records in a dedicated internal file `<root>/coverages` alongside `<root>/index` (`S100SYSDB\t1`), written atomically via `coverages.tmp` + `replace_file` whenever the current series set changes, and loaded on `SystemDatabase::open()`. Keeping `index` unchanged preserves backward compatibility with existing Format A stores; if `open()` opens a Format A store that has `index` but no `coverages` file yet, `open()` derives and caches coverage records for current non-cancelled series from the stored imports. `<root>/coverages` is internal and **never** exported by `restore_import` (byte-identical restore stays intact). |
| 3 | **Coverage source provenance & priority.** Define an explicit source enum (`SysdbCoverageSource`: `DatasetFeature`, `CatalogueDataCoverage`, `CatalogueBoundingBox`, `DatasetBounds`). For **S-101**, extract every `DataCoverage` feature from the current assembled dataset (base + applied updates), preserving the full `GeometryKind::Polygon` (exterior ring + all interior rings / holes) and its three scale denominators, tagged `DatasetFeature`. Also parse `CATALOG.XML` `dataCoverage` (`boundingPolygon` + optional scales → `CatalogueDataCoverage`) and `boundingBox` (`CatalogueBoundingBox`) when present and record them with their source tag. **Authoritative (`primary`) priority per series:** `DatasetFeature` > `CatalogueDataCoverage` > `CatalogueBoundingBox` > `DatasetBounds`. Every record carries `bool primary` reflecting this rule so later Annex E selection can filter `primary` directly without re-implementing priority. |
| 4 | **Non-ENC products (S-102 / S-104 / S-111 / S-124).** Parse `CATALOG.XML` `dataCoverage` and `boundingBox` when present (`CatalogueDataCoverage` / `CatalogueBoundingBox`). Also record the dataset's actual WGS84 extent via the existing loader + `Dataset::bounds()` (`DatasetBounds`) — do **not** write a duplicate HDF5 parser; `open_dataset` / `Dataset::bounds()` already handles S-102, S-104, S-111, and S-124. Attach any available discovery-metadata display scales; when absent, leave them unset (`std::nullopt`). |
| 5 | **Display scales: verbatim positive integer denominators; missing / non-numeric = unset.** Store `optimum_display_scale`, `minimum_display_scale`, and `maximum_display_scale` as `std::optional<std::uint64_t>` (positive denominator, e.g. `22000` for 1:22,000). When an attribute is missing, empty, non-numeric, or `<= 0`, record `std::nullopt` ("未提供"). **Never** synthesize a default scale value, and do **not** reject the coverage record or fail the import because a scale attribute is missing or malformed. |
| 6 | **Version lifecycle coupling.** Coverage records belong strictly to the **current** version `(key, edition, applied_update)` of each non-cancelled series in `SystemDatabase`. On `Installed`, `Replaced`, or `UpdateApplied`, replace that series' coverage records atomically with records extracted from the new current version; no stale records from superseded editions or prior update numbers may remain. On **cancellation** (`cancelled == true`), remove all active coverage records for that series (0 records returned). On any rejected import (`RejectedDuplicate`, `RejectedOlderEdition`, `RejectedUpdate`, `RejectedSkipped`, `RejectedBase`, or whole-set `Enforce` rejection), existing coverage records stay unchanged. |
| 7 | **Additive catalogue & query API.** Extend `ExchangeDatasetEntry` additively with parsed `CATALOG.XML` `dataCoverage` entries (`boundingPolygon` rings + optional 3 scale denominators) without breaking existing `coverage` (`Bounds` from `boundingBox`) callers. Expose read-only query APIs on `SystemDatabase`: `coverages()` (all current records) and `coverages_for_series(const std::string& key)` (all records for one series key, empty if absent or cancelled). Each `SysdbCoverageRecord` carries: `key`, `product`, `edition`, `applied_update`, `source`, `primary`, `polygon` (`std::vector<Ring>`, exterior + interior rings for polygon sources; empty for bbox-only sources so callers never confuse a rectangle with an exact DataCoverage polygon), `bounds` (`Bounds`, valid WGS84 envelope), and the three `std::optional<std::uint64_t>` scale denominators. |
| 8 | **Out of this tip:** S-98 Annex E selection (`GetScaleBand`, `scaleBands`, `SelectDataCoverages`, viewport/MSVS dataset loading), overscale indication (`OVERSC01`), scale boundary / no-data display, overlay layers (weather S-412, ice S-411), network download / SECOM, S-57 / S-63, any drawing or `mm_to_px` change, and reopening Closed `IHO-S100-SYSDB-IMPORT` / `IHO-S101-FONT-UNIT` / `IHO-S101-FONT-SIZE` / `IHO-SCAMIN-FILTER`. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **S-101 multi-DataCoverage + interior ring + scales:** Import an exchange set containing `101AA00DS0003.000` (built in a temp dir signed with existing test keys, or reusing existing fixtures without modifying tracked files): `coverages_for_series` returns both `DatasetFeature` records marked `primary == true`, preserving the interior ring (`polygon.size() >= 2` on the holed coverage) and exact denominators (`optimum=45000 / max=22000 / min=180000` and `optimum=22000 / max=12000 / min=180000`) | MUST |
| 2 | **Catalogue metadata provenance:** Import an exchange set whose `CATALOG.XML` includes `boundingBox` and/or `dataCoverage` (`boundingPolygon` + optional scales): both `DatasetFeature` (primary) and catalogue records (`CatalogueDataCoverage` / `CatalogueBoundingBox`, non-primary when `DatasetFeature` exists) are preserved with distinct `source` tags and accurate geometry/bounds | MUST |
| 3 | **Persistence across reopen + lossless restore:** Close `SystemDatabase` and reopen the same root from disk: `coverages()` and `coverages_for_series()` return identical polygons (including interior rings), bounds, sources, `primary` flags, and scale denominators; `restore_import` remains byte-identical to the source exchange set (internal `coverages` file is not exported) | MUST |
| 4 | **Update, replacement, and cancellation sync:** After applying an update (`UpdateApplied`) or replacing with a newer edition (`Replaced`), coverage records carry the new `(edition, applied_update)` with no old-version records left behind; after a cancellation update (`cancelled == true`), `coverages_for_series(key)` returns empty; rejected imports leave existing coverage records unchanged | MUST |
| 5 | **Non-ENC product coverage & missing scales:** Import a non-ENC exchange set (e.g. S-102 or S-104 from `testdata/s102/` or `testdata/s104/`): `coverages_for_series` returns a valid WGS84 `bounds` (`DatasetBounds` and/or catalogue source) and records absent display scales as `std::nullopt` (never invented defaults, never rejected) | MUST |
| 6 | **Malformed / missing scale handling:** A coverage whose scale attribute is missing, empty, non-numeric, or `<= 0` is kept with that scale set to `std::nullopt` (not rejected, not defaulted) | MUST |
| 7 | **Existing tests unchanged:** All existing native tests pass unchanged, including `s100_sysdb_import`, `s101_font_unit`, `s101_font_size`, `exchange_signature`, `exchange_update_robustness`, `exchange_cancel_reissue`, `exchange_edition_hardening`, `scamin_filter` | MUST |

Fixtures: reuse existing `testdata/` datasets and test signing keys in a temporary directory when constructing signed test exchange sets; do **not** modify tracked fixtures.

---

## Out of this tip

- S-98 Annex E dataset selection (`GetScaleBand`, `scaleBands`, `SelectDataCoverages`, viewport + MSVS loading/unloading).
- Overscale indication, `OVERSC01`, scale boundaries, no-data regions.
- Overlay layers (S-102 / S-104 / S-111 / S-124 switchable overlays; weather S-412; ice S-411).
- Network download, SECOM (IEC 63173-2).
- S-57 / S-63, encryption, permits.
- Any drawing change or `mm_to_px` change. No screenshot gate for this tip.

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_coverage_scale` | native `s100_tests`; Ubuntu + Win; MUST NOT SKIP; no O1 a/b |
| existing native tests | unchanged |
| `viewer_*` | untouched |
| `.github/workflows/ci.yml` | no change |

---

## Failure face

Bare `CHECK` / `assert` / `cmake FATAL_ERROR`. Do **not** invent `COV-*` / `SCALE-*` failure codes or a second CTest name.
