# 覆盖类与其他图形渲染测试图（默认文字避让打开）

记录日期：2026-12-09（Asia/Shanghai）

本目录是之前发出的覆盖类产品补渲合图里的单张图。合图没有入库。文字避让是默认打开的：渲染命令没有传 `--no-text-collision`。

代码：`eb4e137`。窗口 1280×800，Day palette，`QT_QPA_PLATFORM=offscreen`，`QT_OPENGL=software`。

单独打开时，覆盖文件作为位置参数传入。叠到 S-101 `0008` 上时，`0008` 是位置参数，覆盖文件用 `--s102`、`--s104`、`--s111` 或 `--s124`。

```bash
s100_viewer testdata/s102/synthetic_multigrid_4326.h5 \
  --snapshot s102_synthetic_multigrid_4326_only_collision_on.png

s100_viewer testdata/s101/101AA00DS0008.000 \
  --s102 testdata/s102/synthetic_multigrid_4326.h5 \
  --snapshot s102_synthetic_multigrid_4326_overlay_on_0008_collision_on.png
```

CHS 两幅是 S-101，各自单独打开，不是叠加。NOAA S-102 只有单独打开。源文件 `testdata/s102/102US004AK5HQ262267.h5` 被 `.gitignore` 排除，仓库里没有这份数据；这里只入库渲染图。CHS 数据同样不在仓库里。

## 和先前合图的差别

先前合图用的是和 CTest `viewer_snapshot` 相同的 `--no-text-collision`。本目录是同一 viewer、默认打开避让后的重渲。

- 单独打开的 S-102、S-104、S-111：图面与先前合图逐像素相同，差别只在底部状态栏的本机路径。
- S-124 单独打开：先前两行 `Synthetic Area Bravo` 和 `Synthetic Hazard Alpha` 叠在一起。默认避让打开后这两行分开，画出的文字框重叠对数是 0，没有丢标注。
- 叠到 `0008` 上的 9 幅：右下角 `0008` 的净空标注在默认避让下分开。视图为了包住覆盖范围和 `0008` 的并集而缩小，`0008` 落在右下角。文字框记录 14，画出 5，丢弃 9，画出的重叠对数是 0。丢弃的是 `H.clr 20.0`、`H.clr op 25.0`、`yd1000`、`SM20`、`M10`、`V.clr op 15.0`、`V.clr op ∞`、`V.clr op 10.0`、`V.clr op ∞`。合同允许放不下就丢标注。
- 这些 synthetic 覆盖的地理位置和 `0008` 不重合，所以叠加图的大面积是空白底，覆盖内容不在 `0008` 图面上。
- CHS `P468` 状态栏 `lua_errors=2`，`T460` 状态栏 `lua_errors=1`。两幅都有紫红色方块。默认避让打开后，画出的文字框重叠对数是 0。`P468` 丢弃 14 条标注，`T460` 丢弃 16 条。

## 文件

| 图 | 文件 | MD5 |
|----|------|-----|
| S-102 synthetic multigrid，单独 | [s102_synthetic_multigrid_4326_only_collision_on.png](s102_synthetic_multigrid_4326_only_collision_on.png) | 5a8f7760b1464861104a2613983206f4 |
| S-102 synthetic multigrid，叠 0008 | [s102_synthetic_multigrid_4326_overlay_on_0008_collision_on.png](s102_synthetic_multigrid_4326_overlay_on_0008_collision_on.png) | 171bb19bceacd5484e316246d07cc4bc |
| S-102 synthetic uncertainty，单独 | [s102_synthetic_uncertainty_4326_only_collision_on.png](s102_synthetic_uncertainty_4326_only_collision_on.png) | 90e424b7cff6a0db0debddc53b578725 |
| S-102 synthetic uncertainty，叠 0008 | [s102_synthetic_uncertainty_4326_overlay_on_0008_collision_on.png](s102_synthetic_uncertainty_4326_overlay_on_0008_collision_on.png) | e3a7b5412fdb4987f775fc47db377fc3 |
| S-102 synthetic uncertainty depth only，单独 | [s102_synthetic_uncertainty_depth_only_4326_only_collision_on.png](s102_synthetic_uncertainty_depth_only_4326_only_collision_on.png) | 9d90903732b76119fe9c68e188933262 |
| S-102 synthetic uncertainty depth only，叠 0008 | [s102_synthetic_uncertainty_depth_only_4326_overlay_on_0008_collision_on.png](s102_synthetic_uncertainty_depth_only_4326_overlay_on_0008_collision_on.png) | dec661e3d42105cdcf391f3e731f9515 |
| S-102 synthetic qbc meta，单独 | [s102_synthetic_qbc_meta_4326_only_collision_on.png](s102_synthetic_qbc_meta_4326_only_collision_on.png) | 1da88b8cab7ed843301f45a5a122e409 |
| S-102 synthetic qbc meta，叠 0008 | [s102_synthetic_qbc_meta_4326_overlay_on_0008_collision_on.png](s102_synthetic_qbc_meta_4326_overlay_on_0008_collision_on.png) | 2f7988db4eadd38b219c712a7c8d854d |
| S-102 synthetic qbc multigrid vd，单独 | [s102_synthetic_qbc_multigrid_vd_4326_only_collision_on.png](s102_synthetic_qbc_multigrid_vd_4326_only_collision_on.png) | 948f78de9054e773ede63009c27bae9b |
| S-102 synthetic qbc multigrid vd，叠 0008 | [s102_synthetic_qbc_multigrid_vd_4326_overlay_on_0008_collision_on.png](s102_synthetic_qbc_multigrid_vd_4326_overlay_on_0008_collision_on.png) | b2b3ad226d615ab3c3940fceb32d0d5b |
| S-102 synthetic uncertainty depth only fillunc，单独 | [s102_synthetic_uncertainty_depth_only_fillunc_4326_only_collision_on.png](s102_synthetic_uncertainty_depth_only_fillunc_4326_only_collision_on.png) | a85e856b855b7e60d5e627c1fe3c38e7 |
| S-102 synthetic uncertainty depth only fillunc，叠 0008 | [s102_synthetic_uncertainty_depth_only_fillunc_4326_overlay_on_0008_collision_on.png](s102_synthetic_uncertainty_depth_only_fillunc_4326_overlay_on_0008_collision_on.png) | 5390ab871405f8df4e52258fe15a9d0f |
| S-104 synthetic water level，单独 | [s104_synthetic_waterlevel_only_collision_on.png](s104_synthetic_waterlevel_only_collision_on.png) | 666f9635bbf24c289b81f4828578a550 |
| S-104 synthetic water level，叠 0008 | [s104_synthetic_waterlevel_overlay_on_0008_collision_on.png](s104_synthetic_waterlevel_overlay_on_0008_collision_on.png) | 56fb555a66ef975503fd720bcf50b985 |
| S-111 synthetic current，单独 | [s111_synthetic_current_only_collision_on.png](s111_synthetic_current_only_collision_on.png) | 5cc1265a5fd687de4882232da29278e4 |
| S-111 synthetic current，叠 0008 | [s111_synthetic_current_overlay_on_0008_collision_on.png](s111_synthetic_current_overlay_on_0008_collision_on.png) | 42420d549fe7d761cd8ca1760c4c9295 |
| S-124 synthetic nav warning，单独 | [s124_synthetic_navwarning_only_collision_on.png](s124_synthetic_navwarning_only_collision_on.png) | d5a3ab7964ab65892995e52f777839a0 |
| S-124 synthetic nav warning，叠 0008 | [s124_synthetic_navwarning_overlay_on_0008_collision_on.png](s124_synthetic_navwarning_overlay_on_0008_collision_on.png) | 471e707d2b94c33b3c1c3186db5d2ac9 |
| CHS `101CA00P468N0712W` | [chs_101CA00P468N0712W_collision_on.png](chs_101CA00P468N0712W_collision_on.png) | 91d17a3c242ce2bcfd3a872603f5b706 |
| CHS `101CA00T460N0720W` | [chs_101CA00T460N0720W_collision_on.png](chs_101CA00T460N0720W_collision_on.png) | 16c259c4cf33255fd261c156f607b5aa |
| NOAA S-102 `102US004AK5HQ262267`，单独 | [noaa_s102_102US004AK5HQ262267_only_collision_on.png](noaa_s102_102US004AK5HQ262267_only_collision_on.png) | 6cae4e3628b5e1b8001bc6c35d344315 |

总报告：[../render-test-report.md](../render-test-report.md)。
