#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <cstdio>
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
    std::cerr << "usage: s100_viewer_safety_depth_shallow_labels_tests <s100_viewer>\n";
    return 2;
  }
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString chart = testdata + "/s101/101AA00DS0008.000";

  QTemporaryDir tmpdir;
  check(tmpdir.isValid(), "QTemporaryDir valid");

  // 1. --dump-safety-depth-labels default builtin suite exits 0
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--dump-safety-depth-labels"}, &out, &err);
    check(rc == 0, "--dump-safety-depth-labels exits 0");
    check(out.contains("S-164 Safety Depth, Shallow Pattern & Contour Labels Report"),
          "dump contains report title");
    check(out.contains("SafetyDepthExceedsSafetyContour"),
          "dump contains SafetyDepthExceedsSafetyContour warning");
    check(out.contains("ShallowPatternActive"),
          "dump contains ShallowPatternActive warning");
    check(out.contains("SpotSoundingsHidden"),
          "dump contains SpotSoundingsHidden warning");
  }

  // 2. --safety-depth-labels missing file exits 2
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--safety-depth-labels", tmpdir.filePath("missing.ini"),
                                       "--dump-safety-depth-labels"}, &out, &err);
    check(rc == 2, "missing --safety-depth-labels file exits 2");
  }

  // 3. Valid custom INI + 4 screenshots
  const QString ini_path = tmpdir.filePath("sdl_scene.ini");
  {
    QFile f(ini_path);
    check(f.open(QIODevice::WriteOnly | QIODevice::Text), "open temp INI");
    QTextStream ts(&f);
    ts << "[scenario]\n"
       << "scenario_name = S-164 §3.4.2-§3.4.4 Sample\n"
       << "\n[case]\ncase_id = SD_10_30\ncase_name = SafetyDepth_10_30\ncell_id = 101AA00X0000.000\ndisplay_scale = 52000\nsafety_depth_m = 10\nsafety_contour_m = 30\nspot_soundings_on = true\n"
       << "\n[sounding]\nitem_id = S1\ncase_id = SD_10_30\ndepth_m = 8.5\n"
       << "\n[sounding]\nitem_id = S2\ncase_id = SD_10_30\ndepth_m = 14.0\n"
       << "\n[case]\ncase_id = SD_12_10\ncase_name = SafetyDepth_12_10\ncell_id = 101AA00X0000.000\ndisplay_scale = 52000\nsafety_depth_m = 12\nsafety_contour_m = 10\nspot_soundings_on = true\n"
       << "\n[sounding]\nitem_id = S3\ncase_id = SD_12_10\ndepth_m = 11.2\n"
       << "\n[case]\ncase_id = SP_10\ncase_name = ShallowPattern_10\ncell_id = 101AA00X0000.000\ndisplay_scale = 52000\nsafety_depth_m = 10\nsafety_contour_m = 10\nspot_soundings_on = false\nshallow_pattern_on = true\n"
       << "\n[sounding]\nitem_id = S4\ncase_id = SP_10\ndepth_m = 7.5\n"
       << "\n[depth_area]\nitem_id = DA1\ncase_id = SP_10\nmin_depth_m = 0\nmax_depth_m = 5\n"
       << "\n[depth_area]\nitem_id = DA2\ncase_id = SP_10\nmin_depth_m = 5\nmax_depth_m = 10\n"
       << "\n[depth_area]\nitem_id = DA3\ncase_id = SP_10\nmin_depth_m = 10\nmax_depth_m = 20\n"
       << "\n[case]\ncase_id = CL_10\ncase_name = ContourLabels_10\ncell_id = 101AA00X01NE.000\ndisplay_scale = 25000\nsafety_depth_m = 10\nsafety_contour_m = 10\ncontour_labels = true\nother_depth_contours = true\n"
       << "\n[contour]\nitem_id = K1\ncase_id = CL_10\ndepth_m = 5\n"
       << "\n[contour]\nitem_id = K2\ncase_id = CL_10\ndepth_m = 10\n"
       << "\n[contour]\nitem_id = K3\ncase_id = CL_10\ndepth_m = 20\n";
  }

  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_SAFETY_DEPTH_LABELS_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmpdir.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString p1 = QDir(shot_dir).filePath("sdl_default_off.png");
  const QString p2 = QDir(shot_dir).filePath("sdl_day_panel.png");
  const QString p3 = QDir(shot_dir).filePath("sdl_dusk_panel.png");
  const QString p4 = QDir(shot_dir).filePath("sdl_night_panel.png");

  check(run_viewer(viewer, {chart, "--palette", "Day", "--snapshot", p1}) == 0,
        "capture sdl_default_off.png");
  check(run_viewer(viewer, {chart, "--palette", "Day", "--safety-depth-labels", ini_path, "--snapshot", p2}) == 0,
        "capture sdl_day_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Dusk", "--safety-depth-labels", ini_path, "--snapshot", p3}) == 0,
        "capture sdl_dusk_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Night", "--safety-depth-labels", ini_path, "--snapshot", p4}) == 0,
        "capture sdl_night_panel.png");

  const QImage i1(p1), i2(p2), i3(p3), i4(p4);
  check(!i1.isNull() && i1.width() == 1280 && i1.height() == 800, "sdl_default_off 1280x800");
  check(!i2.isNull() && i2.width() == 1280 && i2.height() == 800, "sdl_day_panel 1280x800");
  check(!i3.isNull() && i3.width() == 1280 && i3.height() == 800, "sdl_dusk_panel 1280x800");
  check(!i4.isNull() && i4.width() == 1280 && i4.height() == 800, "sdl_night_panel 1280x800");

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = mean_panel_luma(i2);
  const double dusk_luma = mean_panel_luma(i3);
  const double night_luma = mean_panel_luma(i4);

  std::printf("viewer_safety_depth_shallow_labels metrics: diff12=%d diff23=%d diff34=%d "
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
    std::cerr << "viewer_safety_depth_shallow_labels: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "viewer_safety_depth_shallow_labels: ALL CHECKS PASSED\n";
  return 0;
}
