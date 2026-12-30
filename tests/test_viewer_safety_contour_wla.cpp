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
    std::cerr << "usage: s100_viewer_safety_contour_wla_tests <s100_viewer>\n";
    return 2;
  }
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString chart = testdata + "/s101/101AA00DS0008.000";

  QTemporaryDir tmpdir;
  check(tmpdir.isValid(), "QTemporaryDir valid");

  // 1. --dump-safety-contour-wla default builtin suite exits 0
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--dump-safety-contour-wla"}, &out, &err);
    check(rc == 0, "--dump-safety-contour-wla exits 0");
    check(out.contains("S-164 Safety Contour WLA Report"), "dump contains report title");
    check(out.contains("PartialWlaCoverageFallback"), "dump contains seam warning");
  }

  // 2. --safety-contour-wla missing file exits 2
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--safety-contour-wla", tmpdir.filePath("missing.ini"),
                                       "--dump-safety-contour-wla"}, &out, &err);
    check(rc == 2, "missing --safety-contour-wla file exits 2");
  }

  // 3. Valid custom INI + 4 screenshots
  const QString ini_path = tmpdir.filePath("scw_scene.ini");
  {
    QFile f(ini_path);
    check(f.open(QIODevice::WriteOnly | QIODevice::Text), "open temp INI");
    QTextStream ts(&f);
    ts << "[scenario]\n"
       << "scenario_name = S-164 §7.2.1 SafetyContourWLA Sample\n"
       << "user_safety_contour_m = 11.4\n"
       << "detection_distance_nm = 0.1\n"
       << "wla_enabled = true\n"
       << "wla_area_delimited = true\n"
       << "permanent_wla_indication_shown = true\n"
       << "system_date = 2022-11-14\n"
       << "\n[zone]\nzone_id = ZONE_S101_ONLY\nregime = S101Only\nmin_lat = 1.20\nmax_lat = 1.40\nmin_lon = 103.80\nmax_lon = 103.90\ns101_contours = 5,10,15,20\n"
       << "\n[zone]\nzone_id = ZONE_S101_S102\nregime = S101PlusS102Only\nmin_lat = 1.20\nmax_lat = 1.40\nmin_lon = 103.90\nmax_lon = 104.00\n"
       << "\n[zone]\nzone_id = ZONE_S101_S102_S104\nregime = S101PlusS102PlusS104\nmin_lat = 1.20\nmax_lat = 1.40\nmin_lon = 104.00\nmax_lon = 104.10\ns104_water_level_m = -0.8\ns104_valid_from = 2022-11-13\ns104_valid_to = 2022-11-15\n"
       << "\n[sample]\nsample_id = SMP_S101\nzone_id = ZONE_S101_ONLY\nlat = 1.30\nlon = 103.85\ncharted_depth_m = 12.0\n"
       << "\n[sample]\nsample_id = SMP_S102_SHALLOW\nzone_id = ZONE_S101_S102\nlat = 1.30\nlon = 103.97\ncharted_depth_m = 11.0\n"
       << "\n[sample]\nsample_id = SMP_S104_SHOAL\nzone_id = ZONE_S101_S102_S104\nlat = 1.30\nlon = 104.04\ncharted_depth_m = 12.0\n"
       << "\n[waypoint]\nname = WP1\nlat = 1.30\nlon = 103.82\n"
       << "\n[waypoint]\nname = WP2\nlat = 1.30\nlon = 104.08\n";
  }

  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_SAFETY_CONTOUR_WLA_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmpdir.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString p1 = QDir(shot_dir).filePath("scw_default_off.png");
  const QString p2 = QDir(shot_dir).filePath("scw_day_panel.png");
  const QString p3 = QDir(shot_dir).filePath("scw_dusk_panel.png");
  const QString p4 = QDir(shot_dir).filePath("scw_night_panel.png");

  check(run_viewer(viewer, {chart, "--palette", "Day", "--snapshot", p1}) == 0,
        "capture scw_default_off.png");
  check(run_viewer(viewer, {chart, "--palette", "Day", "--safety-contour-wla", ini_path, "--snapshot", p2}) == 0,
        "capture scw_day_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Dusk", "--safety-contour-wla", ini_path, "--snapshot", p3}) == 0,
        "capture scw_dusk_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Night", "--safety-contour-wla", ini_path, "--snapshot", p4}) == 0,
        "capture scw_night_panel.png");

  const QImage i1(p1), i2(p2), i3(p3), i4(p4);
  check(!i1.isNull() && i1.width() == 1280 && i1.height() == 800, "scw_default_off 1280x800");
  check(!i2.isNull() && i2.width() == 1280 && i2.height() == 800, "scw_day_panel 1280x800");
  check(!i3.isNull() && i3.width() == 1280 && i3.height() == 800, "scw_dusk_panel 1280x800");
  check(!i4.isNull() && i4.width() == 1280 && i4.height() == 800, "scw_night_panel 1280x800");

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = mean_panel_luma(i2);
  const double dusk_luma = mean_panel_luma(i3);
  const double night_luma = mean_panel_luma(i4);

  std::printf("viewer_safety_contour_wla metrics: diff12=%d diff23=%d diff34=%d "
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
    std::cerr << "viewer_safety_contour_wla: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "viewer_safety_contour_wla: ALL CHECKS PASSED\n";
  return 0;
}
