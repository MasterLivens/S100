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
    std::cerr << "usage: s100_viewer_special_conditions_tests <s100_viewer>\n";
    return 2;
  }
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString chart = testdata + "/s101/101AA00DS0008.000";

  QTemporaryDir tmpdir;
  check(tmpdir.isValid(), "QTemporaryDir valid");

  // 1. --dump-special-conditions default builtin suite exits 0
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--dump-special-conditions"}, &out, &err);
    check(rc == 0, "--dump-special-conditions exits 0");
    check(out.contains("S-164 Special Conditions Report"), "dump contains report title");
    check(out.contains("LargestScaleOverridesDisplayCell"), "dump contains override warning");
  }

  // 2. --special-conditions missing file exits 2
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--special-conditions", tmpdir.filePath("missing.ini"),
                                       "--dump-special-conditions"}, &out, &err);
    check(rc == 2, "missing --special-conditions file exits 2");
  }

  // 3. Valid custom INI + 4 screenshots
  const QString ini_path = tmpdir.filePath("sc_scene.ini");
  {
    QFile f(ini_path);
    check(f.open(QIODevice::WriteOnly | QIODevice::Text), "open temp INI");
    QTextStream ts(&f);
    ts << "[scenario]\n"
       << "scenario_name = S-164 §6.1-§6.4 Sample\n"
       << "mode = RoutePlanning\n"
       << "displayed_cell_id = 101AA00OVRVU.000\n"
       << "display_scale = 350000\n"
       << "threshold_nm = 0.1\n"
       << "enabled_categories = TrafficSeparationZone, RestrictedArea, OffshoreProductionArea, MilitaryPracticeArea, PSSA\n"
       << "\n[cell]\n"
       << "cell_id = 101AA00OVRVU.000\nmin_lat = 54.0\nmax_lat = 55.5\nmin_lon = 10.0\nmax_lon = 12.0\nmax_display_scale = 350000\n"
       << "\n[cell]\n"
       << "cell_id = 101AA00ARSPC.000\nmin_lat = 54.4\nmax_lat = 54.9\nmin_lon = 10.4\nmax_lon = 11.1\nmax_display_scale = 45000\n"
       << "\n[area]\narea_id = SC01_TSZ\ncell_id = 101AA00ARSPC.000\ncategory = TrafficSeparationZone\nname = TSS Zone\nbbox = 54.58,10.52,54.62,10.58\n"
       << "\n[area]\narea_id = SC03_RES\ncell_id = 101AA00ARSPC.000\ncategory = RestrictedArea\nname = Restricted North\nbbox = 54.58,10.62,54.62,10.68\n"
       << "\n[area]\narea_id = SC05_OSP\ncell_id = 101AA00ARSPC.000\ncategory = OffshoreProductionArea\nname = Offshore Prod\nbbox = 54.58,10.72,54.62,10.78\n"
       << "\n[area]\narea_id = SC09_SUB\ncell_id = 101AA00ARSPC.000\ncategory = SubmarineTransitLane\nname = Sub Lane\nbbox = 54.58,10.92,54.62,10.98\n"
       << "\n[area]\narea_id = SC_OVRVU\ncell_id = 101AA00OVRVU.000\ncategory = RestrictedArea\nname = Superseded Overview\nbbox = 54.57,10.60,54.63,10.70\n"
       << "\n[waypoint]\nname = WP1\nlat = 54.60\nlon = 10.48\n"
       << "\n[waypoint]\nname = WP2\nlat = 54.60\nlon = 11.02\n";
  }

  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_SPECIAL_CONDITIONS_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmpdir.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString p1 = QDir(shot_dir).filePath("sc_default_off.png");
  const QString p2 = QDir(shot_dir).filePath("sc_day_panel.png");
  const QString p3 = QDir(shot_dir).filePath("sc_dusk_panel.png");
  const QString p4 = QDir(shot_dir).filePath("sc_night_panel.png");

  check(run_viewer(viewer, {chart, "--palette", "Day", "--snapshot", p1}) == 0,
        "capture sc_default_off.png");
  check(run_viewer(viewer, {chart, "--palette", "Day", "--special-conditions", ini_path, "--snapshot", p2}) == 0,
        "capture sc_day_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Dusk", "--special-conditions", ini_path, "--snapshot", p3}) == 0,
        "capture sc_dusk_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Night", "--special-conditions", ini_path, "--snapshot", p4}) == 0,
        "capture sc_night_panel.png");

  const QImage i1(p1), i2(p2), i3(p3), i4(p4);
  check(!i1.isNull() && i1.width() == 1280 && i1.height() == 800, "sc_default_off 1280x800");
  check(!i2.isNull() && i2.width() == 1280 && i2.height() == 800, "sc_day_panel 1280x800");
  check(!i3.isNull() && i3.width() == 1280 && i3.height() == 800, "sc_dusk_panel 1280x800");
  check(!i4.isNull() && i4.width() == 1280 && i4.height() == 800, "sc_night_panel 1280x800");

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = mean_panel_luma(i2);
  const double dusk_luma = mean_panel_luma(i3);
  const double night_luma = mean_panel_luma(i4);

  std::printf("viewer_special_conditions metrics: diff12=%d diff23=%d diff34=%d "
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
    std::cerr << "viewer_special_conditions: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "viewer_special_conditions: ALL CHECKS PASSED\n";
  return 0;
}
