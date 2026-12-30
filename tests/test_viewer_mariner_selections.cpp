#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextStream>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

int count_diff_pixels(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) return -1;
  const QImage ia = a.convertToFormat(QImage::Format_RGB32);
  const QImage ib = b.convertToFormat(QImage::Format_RGB32);
  int diff = 0;
  for (int y = 0; y < ia.height(); ++y) {
    const QRgb* pa = reinterpret_cast<const QRgb*>(ia.constScanLine(y));
    const QRgb* pb = reinterpret_cast<const QRgb*>(ib.constScanLine(y));
    for (int x = 0; x < ia.width(); ++x) {
      if (pa[x] != pb[x]) ++diff;
    }
  }
  return diff;
}

double mean_panel_luma(const QImage& img) {
  const QImage rgb = img.convertToFormat(QImage::Format_RGB32);
  const int x0 = std::max(0, rgb.width() - 310);
  const int x1 = rgb.width() - 10;
  const int y0 = 60;
  const int y1 = rgb.height() - 40;
  double sum = 0.0;
  long long cnt = 0;
  for (int y = y0; y < y1; ++y) {
    const QRgb* row = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
    for (int x = x0; x < x1; ++x) {
      const QRgb p = row[x];
      sum += 0.299 * qRed(p) + 0.587 * qGreen(p) + 0.114 * qBlue(p);
      ++cnt;
    }
  }
  return cnt > 0 ? (sum / static_cast<double>(cnt)) : 0.0;
}

int run_viewer(const QString& viewer, const QStringList& args,
               QString* out_stdout = nullptr, QString* out_stderr = nullptr) {
  QProcess proc;
  proc.start(viewer, args);
  if (!proc.waitForFinished(60000)) {
    proc.kill();
    return -1;
  }
  if (out_stdout) *out_stdout = QString::fromUtf8(proc.readAllStandardOutput());
  if (out_stderr) *out_stderr = QString::fromUtf8(proc.readAllStandardError());
  return proc.exitCode();
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::cerr << "usage: s100_viewer_mariner_selections_tests <s100_viewer>\n";
    return 2;
  }
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString chart = testdata + "/s101/101AA00DS0008.000";

  QTemporaryDir tmpdir;
  check(tmpdir.isValid(), "QTemporaryDir valid");

  // 1. --dump-mariner-selections default builtin suite exits 0
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--dump-mariner-selections"}, &out, &err);
    check(rc == 0, "--dump-mariner-selections exits 0");
    check(out.contains("S-164 Mariner Selections Report"), "dump contains report title");
    check(out.contains("SimplifiedPointsActive"), "dump contains SimplifiedPointsActive warning");
  }

  // 2. --mariner-selections missing file exits 2
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--mariner-selections", tmpdir.filePath("missing.ini"),
                                       "--dump-mariner-selections"}, &out, &err);
    check(rc == 2, "missing --mariner-selections file exits 2");
  }

  // 3. Valid custom INI + 4 screenshots
  const QString ini_path = tmpdir.filePath("ms_scene.ini");
  {
    QFile f(ini_path);
    check(f.open(QIODevice::WriteOnly | QIODevice::Text), "open temp INI");
    QTextStream ts(&f);
    ts << "[scenario]\n"
       << "scenario_name = S-164 §3.3.1-§3.3.2 Sample\n"
       << "display_category = Other\n"
       << "safety_contour_m = 10.0\n"
       << "safety_depth_m = 10.0\n"
       << "\n[entry]\nentry_id = MS_PT_FALSE\ncase_name = SimplifiedSymbolsFalse\ncell_id = 101AA00X0001.000\n"
       << "feature_kind = PointSymbol\nlat = -32.621333\nlon = 61.350000\ndisplay_scale = 10000\n"
       << "simplified_points = false\nboundary_style = Symbolized\nall_text_groups_selected = false\n"
       << "\n[entry]\nentry_id = MS_PT_TRUE\ncase_name = SimplifiedSymbolsTrue\ncell_id = 101AA00X0001.000\n"
       << "feature_kind = PointSymbol\nlat = -32.621333\nlon = 61.350000\ndisplay_scale = 10000\n"
       << "simplified_points = true\nboundary_style = Symbolized\nall_text_groups_selected = false\n"
       << "\n[entry]\nentry_id = MS_PB_1\ncase_name = PlainBoundaries\ncell_id = 101AA00X0001.000\n"
       << "feature_kind = AreaBoundary\nlat = -32.615000\nlon = 61.347333\ndisplay_scale = 5000\n"
       << "simplified_points = false\nboundary_style = Plain\nall_text_groups_selected = true\n"
       << "\n[entry]\nentry_id = MS_SB_1\ncase_name = Symbolisedboundaries\ncell_id = 101AA00X0001.000\n"
       << "feature_kind = AreaBoundary\nlat = -32.615000\nlon = 61.356667\ndisplay_scale = 5000\n"
       << "simplified_points = false\nboundary_style = Symbolized\nall_text_groups_selected = false\n";
  }

  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_MARINER_SELECTIONS_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmpdir.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString p1 = QDir(shot_dir).filePath("ms_default_off.png");
  const QString p2 = QDir(shot_dir).filePath("ms_day_panel.png");
  const QString p3 = QDir(shot_dir).filePath("ms_dusk_panel.png");
  const QString p4 = QDir(shot_dir).filePath("ms_night_panel.png");

  check(run_viewer(viewer, {chart, "--palette", "Day", "--snapshot", p1}) == 0,
        "capture ms_default_off.png");
  check(run_viewer(viewer, {chart, "--palette", "Day", "--mariner-selections", ini_path, "--snapshot", p2}) == 0,
        "capture ms_day_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Dusk", "--mariner-selections", ini_path, "--snapshot", p3}) == 0,
        "capture ms_dusk_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Night", "--mariner-selections", ini_path, "--snapshot", p4}) == 0,
        "capture ms_night_panel.png");

  const QImage i1(p1), i2(p2), i3(p3), i4(p4);
  check(!i1.isNull() && i1.width() == 1280 && i1.height() == 800, "ms_default_off 1280x800");
  check(!i2.isNull() && i2.width() == 1280 && i2.height() == 800, "ms_day_panel 1280x800");
  check(!i3.isNull() && i3.width() == 1280 && i3.height() == 800, "ms_dusk_panel 1280x800");
  check(!i4.isNull() && i4.width() == 1280 && i4.height() == 800, "ms_night_panel 1280x800");

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = mean_panel_luma(i2);
  const double dusk_luma = mean_panel_luma(i3);
  const double night_luma = mean_panel_luma(i4);

  std::printf("viewer_mariner_selections metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);
  std::fflush(stdout);

  check(diff12 > 5000, "diff12 > 5000");
  check(diff23 > 5000, "diff23 > 5000");
  check(diff34 > 5000, "diff34 > 5000");
  check(dusk_luma < day_luma - 20.0, "dusk_panel_luma < day_panel_luma - 20");
  check(night_luma < dusk_luma, "night_panel_luma < dusk_panel_luma");
  check(night_luma < 60.0, "night_panel_luma < 60");

  if (g_failures > 0) {
    std::cerr << "viewer_mariner_selections: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "viewer_mariner_selections: ALL CHECKS PASSED\n";
  return 0;
}
