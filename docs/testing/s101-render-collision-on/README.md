# S-101 渲染测试图（默认文字避让打开）

记录日期：2026-12-09（Asia/Shanghai）

本目录是 S-101 `101AA00DS0003` 到 `101AA00DS0010` 的 viewer 快照，每幅单独一张。文字避让是默认打开的：渲染命令没有传 `--no-text-collision`。

这些图不是 CTest golden，也不替换 `testdata/golden/`。CTest `viewer_snapshot` 自己带 `--no-text-collision`，和本目录的默认路径不是同一组参数。

## 和之前看到的重叠

之前发出的补渲图用了和 CTest `viewer_snapshot` 相同的 `--no-text-collision`。那一组里，第四张是 `0006`，第七张是 `0010`。`0006` 右侧和 `0010` 底部的文字互相压住，原因是避让被关掉了，不是默认显示路径的缺陷。

同一 viewer、默认打开避让后，文字框重叠对数：

| 图幅 | 文件 | 文字框记录 | 画出 | 丢弃 | 画出文字框的重叠对数 |
|------|------|------------|------|------|----------------------|
| 0003 | [s101_101AA00DS0003_collision_on.png](s101_101AA00DS0003_collision_on.png) | 36 | 36 | 0 | 0 |
| 0004 | [s101_101AA00DS0004_collision_on.png](s101_101AA00DS0004_collision_on.png) | 5 | 5 | 0 | 0 |
| 0005 | [s101_101AA00DS0005_collision_on.png](s101_101AA00DS0005_collision_on.png) | 4 | 4 | 0 | 0 |
| 0006 | [s101_101AA00DS0006_collision_on.png](s101_101AA00DS0006_collision_on.png) | 40 | 34 | 6 | 0 |
| 0007 | [s101_101AA00DS0007_collision_on.png](s101_101AA00DS0007_collision_on.png) | 0 | 0 | 0 | 0 |
| 0008 | [s101_101AA00DS0008_collision_on.png](s101_101AA00DS0008_collision_on.png) | 14 | 14 | 0 | 0 |
| 0009 | [s101_101AA00DS0009_collision_on.png](s101_101AA00DS0009_collision_on.png) | 0 | 0 | 0 | 0 |
| 0010 | [s101_101AA00DS0010_collision_on.png](s101_101AA00DS0010_collision_on.png) | 27 | 27 | 0 | 0 |

`0006` 在默认模式下丢掉 6 条放不下的标注：`V.clr 14.0`、`H.clr 20.0`、`V.clr cl 10.0`、`Mackerel Bay Lookout`、`Southern lookout`、`Two Fjords Tunnel`。已关闭的文字避让合同允许放不下就丢标注，丢弃本身不算测试失败。`0010` 没有丢标注，底部潮流说明和右侧非重力流说明是分开的。

## 渲染条件

- 代码：`7ea5ff9102db920d0c8ea18589b688ee491fec26`（当时的 `origin/main`）。从 `180d6f2` 到这个提交，`src/viewer` 没有改动。
- 窗口：1280×800，Day palette，`QT_QPA_PLATFORM=offscreen`，`QT_OPENGL=software`
- 数据：`testdata/s101/101AA00DS0003.000` … `101AA00DS0010.000`
- 命令形态：

```bash
s100_viewer testdata/s101/101AA00DS0006.000 \
  --snapshot s101_101AA00DS0006_collision_on.png \
  --dump-text-boxes s101_101AA00DS0006_collision_on.csv
```

底部状态栏会写出本机数据路径。`0006`、`0009`、`0010` 的图面区域与先前默认避让打开的核对图逐像素相同，差别只在状态栏路径字符串。

## 文件校验

| 文件 | MD5 |
|------|-----|
| s101_101AA00DS0003_collision_on.png | 5ed4e23f8dadbd8a516886545a769ec6 |
| s101_101AA00DS0004_collision_on.png | 7737282f0e4c86c51c987e1fca62f4bf |
| s101_101AA00DS0005_collision_on.png | 5750141403e7c46e0950b4d7790cd724 |
| s101_101AA00DS0006_collision_on.png | 7b6ababe01fdd7239191d2e31de02aa3 |
| s101_101AA00DS0007_collision_on.png | bbb0b7efbc4a5953ba0fdfbe14923eb3 |
| s101_101AA00DS0008_collision_on.png | e3edc034040c8f92e5acb32c08ef35e3 |
| s101_101AA00DS0009_collision_on.png | 62df0588976dd1b35525664f8b6ec08b |
| s101_101AA00DS0010_collision_on.png | 49608b4b93d2b0f6b23748ee10d1d6ad |
