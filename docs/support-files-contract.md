# S-98 §21 & §15.2 / S-100 Part 17: Dataset Support Files Management & Night-Safe Panel Display (rev 1) (Open — IHO-S100-SUPPORT-FILES)

Owner: SoftwareArchitecture (2026-12-23). Implement: SoftwareEngineer. Test: SoftwareTester.
Case id: **`IHO-S100-SUPPORT-FILES`**. CTests: **`s100_support_files`** (native `s100_core`) + **`viewer_support_files`** (offscreen Qt6 viewer) — do **not** invent additional CTest names or custom failure-face prefixes.

**Status: Open (2026-12-23, single-push workflow + viewer screenshot gate)** — Base `origin/main` is **`09b91e7c507d861e0d2033b2cc75363a7b246408`** (`IHO-S100-DISPLAY-CALIBRATION` formally Closed; CI [51292987102](https://github.com/MasterLivens/S100/actions/runs/51292987102) dual-green: Ubuntu 2026-12-23 17:07:40 Asia/Shanghai 81/81 / Windows 17:11:09 Asia/Shanghai 59/59 + 17 viewer tests = 76/76). Next after this tip: **TBD** (do **not** invent). Under the streamlined single-push workflow, this contract is committed locally on `arch-docs` and handed directly to SoftwareEngineer to merge with code + tests in one commit for Tester review, clean Release CTest, **comparison screenshots**, `APPROVE_PUSH`, and single push to `main`.

**Planner BRIEF:** `/workspace/research/iho-s100-support-files/BRIEF.md`. Add pure C++17 Qt-free S-100 Part 17 `S100_SupportFileDiscoveryMetadata` parsing (`CATALOG.XML`), S-98 §21.2 `new`/`replacement`/`deletion` update state machine with cross-dataset/feature shared reference-count deletion protection (`RetainedInUse`), feature-attribute lookup (`fileReference`/`pictorialRepresentation`/`textContent`/`supportFile`), safe UTF-8 text reading & magic-byte format sniffing (`TIFF`/`JPEG2000`/`PNG`/`JPEG` + `PDF/AorUA` night-vision warning) with deterministic text dump; wire opt-in into Qt6 Viewer (`--support-catalog`, `--support-file`, `--dump-support-files`, `Ctrl+Shift+S`) with S-98 §15.2 night-safe luminance attenuation for both text and graphic support files, Fusion-styled dark panel + `QSplitter` relayout, and zero regression on all 81 existing CTests.

---

## Official basis

| Source | Point |
|--------|-------|
| IHO S-100 Ed. 5.2.0 Part 17 | `S100_SupportFileDiscoveryMetadata`: `fileName`, `revisionStatus` (`new`/`replacement`/`deletion`), `editionNumber`, `issueDate`, `dataType` (`TXT_UTF-8`, `JPEG2000`, `HTML`, `XML`, `XSLT`, `VIDEO`, `TIFF`, `PDF/AorUA` with night-vision risk note, `LUA`, `other`), `otherDataTypeDescription`, `comment`, `compressionFlag`, `defaultLocale`, `supportedResource` (`0..*`), `resourcePurpose`. |
| IHO S-98 Ed. 2.0.0 §21.1–§21.3 | Base & update exchange set support file delivery; automatic update state machine (`new`, `replacement`, `deletion`); **must verify no other dataset or feature references the same support file prior to deletion** (retain with `RetainedInUse` if still referenced); display `TXT_UTF-8`, `TIFF`, `JPEG2000` and degrade safely for `PDF/AorUA`, `VIDEO`, `LUA`, `other`. |
| IHO S-98 Ed. 2.0.0 §15.2 | Display of dataset support files (text and graphical information) must not impair night vision: displayed luminance must remain within the same band as the active palette (Day / Dusk / Night). |

Relation to Closed tips: strictly additive module; zero touch on `catalogues/`, global `mm_to_px`, `pick.*`, `sysdb.*`, or existing `exchange_set.hpp` public API. Do **not** reopen any Closed tip.

---

## Arch Open decisions (frozen this tip)

| # | Decision |
|---|----------|
| 1 | **Case id, module layout, CTests & CI policy:** Case id = **`IHO-S100-SUPPORT-FILES`**. Pure C++17 Qt-free core module: **`include/s100/support_files.hpp`** + **`src/core/support_files.cpp`**. Native CTest: **`s100_support_files`** (Ubuntu + Win, MUST NOT SKIP). Offscreen Qt6 Viewer CTest: **`viewer_support_files`** (Ubuntu + Win, **MUST NOT SKIP**; narrow-open `-R "^viewer_support_files$"` in `.github/workflows/ci.yml` right next to `viewer_display_calibration`). Failure face = bare `CHECK` / `assert`. Zero changes to `catalogues/`, global `mm_to_px`, `pick.*`, `sysdb.*`, or `exchange_set.hpp`. |
| 2 | **Pure C++17 `CATALOG.XML` parser & reference-counted update state machine (`support_files.hpp/.cpp`):** Namespace-tolerant `parse_support_file_catalog(const std::filesystem::path& catalog_or_dir, std::vector<SupportFileDiscovery>& out, LoadError* err)` extracts all `S100_SupportFileDiscoveryMetadata` / `supportFileDiscoveryMetadata` entries and resolves local file paths relative to the exchange-set root. Enums: `SupportFileRevisionStatus { New, Replacement, Deletion }`, `SupportFileFormat { TxtUtf8, Jpeg2000, Html, Xml, Xslt, Video, Tiff, PdfAorUa, Lua, Other }`, `SupportFileEntryStatus { Active, Replaced, RetainedInUse, Deleted }`. `SupportFileStore` applies sequential exchange sets (`apply_catalog(...)` / `apply_discoveries(...)`) and tracks active dataset/feature referrers (`add_feature_reference(...)` / `remove_dataset_references(...)`): `new` registers with `supportedResource` referrers; `replacement` upgrades edition/metadata/path (diagnosing edition downgrade or missing file); `deletion` removes the requesting dataset reference and checks remaining referrers — deletes (`Deleted`, removed from active list while kept in audit log) **only** when reference count reaches `0`, otherwise preserves as active with status **`RetainedInUse`** and remaining referrers listed. `find_support_files_for_attributes(...)` matches feature attributes (`fileReference`, `pictorialRepresentation`, `textContent`, `supportFile`, case-insensitive) to store entries. |
| 3 | **Pure C++17 safe content reader, magic-byte sniffer & text report (`support_files.hpp/.cpp`):** `inspect_support_file_content(const SupportFileRecord&, std::size_t max_text_bytes = 65536)` reads `TXT_UTF-8`/`XML`/`HTML` with UTF-8 validation, byte-cap truncation notice, and control-character sanitization (keeping `\n` and `\t`); sniffs magic bytes without external image libraries (`TIFF` `II*\0`/`MM\0*`, `JPEG2000` JP2 signature box `00 00 00 0C 6A 50 20 20` or J2K `FF 4F FF 51`, `PNG`, `JPEG`) and checks consistency with declared `dataType`; emits explicit S-100 Part 17 night-vision risk warning for `PDF/AorUA` and safe metadata-only summary for `VIDEO`/`LUA`/`other` (never executes scripts). `format_support_files_text(const SupportFileStore&)` outputs deterministic sorted summary (counts of active/replaced/retained-in-use/deleted, per-file edition/format/referrers/validation status/preview). |
| 4 | **Qt6 Viewer opt-in CLI, S-98 §15.2 night-safe preview & cross-platform layout lock (`src/viewer/main.cpp`):** Validated opt-in CLI flags (missing/invalid path or bad args → `stderr` + exit code **`2`**): `--support-catalog <path>` (repeatable to apply multiple exchange sets in order; accepts `CATALOG.XML` or directory), `--support-file <filename>` (optional initial selection), `--dump-support-files` (prints deterministic `format_support_files_text(...)` to `stdout` and exits `0`). Collapsible right-side `Support Files` panel is **default hidden** (zero regression on all 22 existing `viewer_*` tests), toggleable via **`Ctrl+Shift+S`**, fixed width `<= 320 px` (`320 px`), Day/Dusk/Night palette-aware. Implements **S-98 §15.2 luminance adaptation** for embedded graphic support file previews (`TIFF`/`PNG`/`JPEG` via `QImage`, graceful metadata card if `JPEG2000` codec absent): Day = normal luminance, Dusk = attenuated luminance (`~0.45–0.55` factor), Night = strong night-vision luminance attenuation clamping bright white-background diagrams into the dark night band so the entire right panel stays **`mean_luma < 60`** and graphic preview luma is strictly attenuated vs Dusk/Day. **Mandatory cross-platform layout rule (from `24dcc5f`/`2d2a6b2`/`09b91e7`):** apply `QStyleFactory::create("Fusion")` to the panel & all children with explicit dark stylesheet/`QPalette`, and invoke `split->setSizes(...)` immediately + via `QTimer::singleShot(0, ...)` on `setVisible(true)`. **Do not** widen `QMainWindow` beyond **`1280×800`** on Ubuntu or Windows. |
| 5 | **Screenshot gate, required 4 scenes & scope boundary:** Export env var = **`S100_VIEWER_SUPPORT_FILES_OUT_DIR=<dir>`**. Required scenes verified by SoftwareTester before `APPROVE_PUSH` (all strictly **`1280×800`**, using an offline synthetic minimal exchange set with `CATALOG.XML`, `TXT_UTF-8`, and a high-brightness white-background `TIFF`/`PNG` diagram): (1) `sf_default_off.png` (default hidden panel, zero overlay, zero-regression baseline); (2) `sf_day_text.png` (Day palette + `TXT_UTF-8` support file open in right panel with status/referrers/text, clear pixel diff vs scene 1); (3) `sf_dusk_graphic.png` (Dusk palette + bright graphic support file preview showing Dusk attenuation, clear pixel diff vs scene 2); (4) `sf_night_graphic.png` (Night palette + same bright graphic support file preview: dark Fusion panel flush right, **Night panel mean luma `< 60`**, graphic preview luma strictly lower than Dusk/Day, `1280×800` unchanged). Zero regression on all **81** existing CTests. Out of scope: S-100 Part 18 Language Packs, `VIDEO` playback / embedded PDF rendering / `XSLT` execution, S-57 dual-fuel `.TXT`/`.TIF` support files, remote/online exchange-set download. Next after this slice remains **TBD**. |

---

## MUST (hard fail, exit ≠ 0)

| # | Check | Level |
|---|-------|-------|
| 1 | **`CATALOG.XML` parser, §21.2 shared reference-count deletion protection, attribute lookup & sniffing (`s100_support_files`):** Verifies namespace-tolerant parsing (`new`/`replacement`/`deletion`, multi `supportedResource`, `TXT_UTF-8`/`TIFF`/`JPEG2000`/`PDF/AorUA`), shared-file deletion blocked as `RetainedInUse` while another dataset/feature still references it and transitions to `Deleted` once last referrer is removed, `replacement` edition upgrade, feature-attribute reverse lookup (`fileReference`/`pictorialRepresentation`/`textContent`/`supportFile`), UTF-8 control-char sanitization, TIFF/JPEG2000 magic-byte sniffing, PDF night-vision warning, and deterministic `format_support_files_text(...)` | MUST |
| 2 | **Viewer offscreen rendering, CLI validation & §15.2 Night-safe attenuation (`viewer_support_files`, Ubuntu + Win MUST NOT SKIP):** Missing/invalid `--support-catalog` or bad args exit **`2`** with `stderr`; `--dump-support-files` prints deterministic summary to `stdout` and exits `0`; all 4 exported scenes are strictly `1280×800` with verified pixel diffs (`diff12 > 0`, `diff23 > 0`, `diff34 > 0`), Night panel mean luma `< 60`, and Night graphic preview luma strictly lower than Dusk | MUST |
| 3 | **Zero regression & screenshot gate:** All **81** existing CTests (including all 22 existing `viewer_*` tests on Ubuntu and 17 existing narrow-opened Windows `viewer_*` tests) pass unchanged; `.github/workflows/ci.yml` narrow-opens `^viewer_support_files$`; SoftwareTester 4-scene screenshots verified before `APPROVE_PUSH` | MUST |

---

## Win / CI policy

| Path | Policy |
|------|--------|
| `s100_support_files` | native `s100_core` CTest; Ubuntu + Win; MUST NOT SKIP |
| `viewer_support_files` | offscreen Qt6 viewer CTest; Ubuntu + Win; MUST NOT SKIP; narrow-opened in `.github/workflows/ci.yml` next to `viewer_display_calibration` |
| existing `viewer_*` & native tests | unchanged, zero regression |
| screenshot gate | required from SoftwareTester before `APPROVE_PUSH` |

---

## Failure face

Bare `CHECK` / `assert`. Do **not** invent custom failure codes or extra CTest names.
