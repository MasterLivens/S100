# s100-chart

Cross-platform S-100 nautical chart system (Linux / Windows) — **C++17 + CMake + Qt6**.

## Docs

- Project handoff (Chinese): [`docs/PROJECT_HANDOFF.md`](docs/PROJECT_HANDOFF.md) — purpose, baseline evidence, capabilities, doc map
- Project plan (Chinese): [`docs/PROJECT_PLAN.md`](docs/PROJECT_PLAN.md) — approved vs proposed work; FontSize investigation `IHO-S101-FONT-SIZE` is Closed; follow-on unit tip `IHO-S101-FONT-UNIT` is Closed (points decision + text drawing landed); next Active / Open: `IHO-S100-SYSDB-IMPORT` (persistent System Database + exchange-set batch import; contract `docs/sysdb-import-contract.md`)
- Project status (Chinese, mutable snapshot): [`docs/PROJECT_STATUS.md`](docs/PROJECT_STATUS.md) — current owner/assignee, progress, arrangements, blockers, transfer log
- Engineering handoff (Chinese): [`docs/engineering-handoff.md`](docs/engineering-handoff.md) — build, code entry points, platform caveats
- Architecture: [`docs/architecture.md`](docs/architecture.md)
- 渲染测试报告：[`docs/testing/render-test-report.md`](docs/testing/render-test-report.md) — S-101 默认文字避让，以及覆盖类、CHS、NOAA S-102 的单张渲染图

## Scope (MVP)

- **P0**: S-101 ENC load (ISO 8211 `.000`), vector preview, LAND/DEPARE toggles, WGS84 pick (≤ 1e-5°)
- **P1**: Feature/Portrayal catalogues + Lua portrayal
- **P2**: update chain, query / validation

## Layout

| Target | Role |
|--------|------|
| `s100_core` | ISO 8211 loader, layers, pick |
| `s100_cli` | headless load smoke |
| `s100_viewer` | Qt6 map window |
| `s100_tests` | CTest (load / layers / pick) |

## Test data

IHO samples under `testdata/s101/*.000` (see `SOURCE.txt`). Fixtures: `testdata/s101/fixtures.toml`.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Run

```bash
./build/s100_cli testdata/s101/101AA00DS0008.000
./build/s100_viewer testdata/s101/101AA00DS0008.000
```
