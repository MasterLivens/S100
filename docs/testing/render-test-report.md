# 渲染测试报告

记录日期：2026-12-09（Asia/Shanghai）

本报告汇总已入库的 viewer 渲染测试图。文字避让按默认打开：渲染命令没有传 `--no-text-collision`。每幅单独一张，没有合图。

这些图不是 CTest golden，也不替换 `testdata/golden/`。CTest `viewer_snapshot` 自己带 `--no-text-collision`，和这里的默认路径不是同一组参数。

渲染代码：`origin/main` `eb4e137`。从 `7ea5ff9` 到 `eb4e137`，`src/viewer` 没有改动。窗口 1280×800，Day palette，`QT_QPA_PLATFORM=offscreen`，`QT_OPENGL=software`。

## S-101 文字避让

目录：[s101-render-collision-on/](s101-render-collision-on/)。说明：[s101-render-collision-on/README.md](s101-render-collision-on/README.md)。

S-101 `101AA00DS0003` 到 `101AA00DS0010` 共 8 幅。默认避让打开后，画出的文字框重叠对数都是 0。`0006` 丢掉 6 条放不下的标注。已关闭的文字避让合同允许放不下就丢标注，丢弃本身不算测试失败。

之前看到的第四张（`0006`）和第七张（`0010`）文字重叠，来自 `--no-text-collision`，不是默认显示路径的缺陷。

## 其他图形

目录：[coverage-render-collision-on/](coverage-render-collision-on/)。说明：[coverage-render-collision-on/README.md](coverage-render-collision-on/README.md)。

这是之前发出的覆盖类产品补渲合图拆开后的单张图。合图本身没有入库。合图左列是单独打开，右列是叠到 S-101 `0008` 上；CHS 那一行的右列是另一幅 CHS `101CA00T460N0720W`，不是叠加。NOAA S-102 那一行的右列是空白，没有叠加图。

| 图 | 文件 |
|----|------|
| S-102 synthetic multigrid，单独 | [s102_synthetic_multigrid_4326_only_collision_on.png](coverage-render-collision-on/s102_synthetic_multigrid_4326_only_collision_on.png) |
| S-102 synthetic multigrid，叠 0008 | [s102_synthetic_multigrid_4326_overlay_on_0008_collision_on.png](coverage-render-collision-on/s102_synthetic_multigrid_4326_overlay_on_0008_collision_on.png) |
| S-102 synthetic uncertainty，单独 | [s102_synthetic_uncertainty_4326_only_collision_on.png](coverage-render-collision-on/s102_synthetic_uncertainty_4326_only_collision_on.png) |
| S-102 synthetic uncertainty，叠 0008 | [s102_synthetic_uncertainty_4326_overlay_on_0008_collision_on.png](coverage-render-collision-on/s102_synthetic_uncertainty_4326_overlay_on_0008_collision_on.png) |
| S-102 synthetic uncertainty depth only，单独 | [s102_synthetic_uncertainty_depth_only_4326_only_collision_on.png](coverage-render-collision-on/s102_synthetic_uncertainty_depth_only_4326_only_collision_on.png) |
| S-102 synthetic uncertainty depth only，叠 0008 | [s102_synthetic_uncertainty_depth_only_4326_overlay_on_0008_collision_on.png](coverage-render-collision-on/s102_synthetic_uncertainty_depth_only_4326_overlay_on_0008_collision_on.png) |
| S-102 synthetic qbc meta，单独 | [s102_synthetic_qbc_meta_4326_only_collision_on.png](coverage-render-collision-on/s102_synthetic_qbc_meta_4326_only_collision_on.png) |
| S-102 synthetic qbc meta，叠 0008 | [s102_synthetic_qbc_meta_4326_overlay_on_0008_collision_on.png](coverage-render-collision-on/s102_synthetic_qbc_meta_4326_overlay_on_0008_collision_on.png) |
| S-102 synthetic qbc multigrid vd，单独 | [s102_synthetic_qbc_multigrid_vd_4326_only_collision_on.png](coverage-render-collision-on/s102_synthetic_qbc_multigrid_vd_4326_only_collision_on.png) |
| S-102 synthetic qbc multigrid vd，叠 0008 | [s102_synthetic_qbc_multigrid_vd_4326_overlay_on_0008_collision_on.png](coverage-render-collision-on/s102_synthetic_qbc_multigrid_vd_4326_overlay_on_0008_collision_on.png) |
| S-102 synthetic uncertainty depth only fillunc，单独 | [s102_synthetic_uncertainty_depth_only_fillunc_4326_only_collision_on.png](coverage-render-collision-on/s102_synthetic_uncertainty_depth_only_fillunc_4326_only_collision_on.png) |
| S-102 synthetic uncertainty depth only fillunc，叠 0008 | [s102_synthetic_uncertainty_depth_only_fillunc_4326_overlay_on_0008_collision_on.png](coverage-render-collision-on/s102_synthetic_uncertainty_depth_only_fillunc_4326_overlay_on_0008_collision_on.png) |
| S-104 synthetic water level，单独 | [s104_synthetic_waterlevel_only_collision_on.png](coverage-render-collision-on/s104_synthetic_waterlevel_only_collision_on.png) |
| S-104 synthetic water level，叠 0008 | [s104_synthetic_waterlevel_overlay_on_0008_collision_on.png](coverage-render-collision-on/s104_synthetic_waterlevel_overlay_on_0008_collision_on.png) |
| S-111 synthetic current，单独 | [s111_synthetic_current_only_collision_on.png](coverage-render-collision-on/s111_synthetic_current_only_collision_on.png) |
| S-111 synthetic current，叠 0008 | [s111_synthetic_current_overlay_on_0008_collision_on.png](coverage-render-collision-on/s111_synthetic_current_overlay_on_0008_collision_on.png) |
| S-124 synthetic nav warning，单独 | [s124_synthetic_navwarning_only_collision_on.png](coverage-render-collision-on/s124_synthetic_navwarning_only_collision_on.png) |
| S-124 synthetic nav warning，叠 0008 | [s124_synthetic_navwarning_overlay_on_0008_collision_on.png](coverage-render-collision-on/s124_synthetic_navwarning_overlay_on_0008_collision_on.png) |
| CHS `101CA00P468N0712W` | [chs_101CA00P468N0712W_collision_on.png](coverage-render-collision-on/chs_101CA00P468N0712W_collision_on.png) |
| CHS `101CA00T460N0720W` | [chs_101CA00T460N0720W_collision_on.png](coverage-render-collision-on/chs_101CA00T460N0720W_collision_on.png) |
| NOAA S-102 `102US004AK5HQ262267`，单独 | [noaa_s102_102US004AK5HQ262267_only_collision_on.png](coverage-render-collision-on/noaa_s102_102US004AK5HQ262267_only_collision_on.png) |
