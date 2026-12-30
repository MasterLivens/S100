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
    std::cerr << "usage: s100_viewer_wla_display_operation_tests <s100_viewer>\n";
    return 2;
  }
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString chart = testdata + "/s101/101AA00DS0008.000";

  QTemporaryDir tmpdir;
  check(tmpdir.isValid(), "QTemporaryDir valid");

  // 1. --dump-wla-display-operation default builtin suite exits 0
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--dump-wla-display-operation"}, &out, &err);
    check(rc == 0, "--dump-wla-display-operation exits 0");
    check(out.contains("S-164 WLA Display & Operation Report"), "dump contains report title");
    check(out.contains("WlaActivePermanentNotice"), "dump contains WlaActivePermanentNotice warning");
    check(out.contains("IncompatibleDatasetsRejected"), "dump contains IncompatibleDatasetsRejected warning");
    check(out.contains("RouteShoalUnderWla"), "dump contains RouteShoalUnderWla warning");
  }

  // 2. --wla-display-operation missing file exits 2
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--wla-display-operation", tmpdir.filePath("missing.ini"),
                                       "--dump-wla-display-operation"}, &out, &err);
    check(rc == 2, "missing --wla-display-operation file exits 2");
  }

  // 3. Valid custom INI + 4 screenshots
  const QString ini_path = tmpdir.filePath("wdo_scene.ini");
  {
    QFile f(ini_path);
    check(f.open(QIODevice::WriteOnly | QIODevice::Text), "open temp INI");
    QTextStream ts(&f);
    ts << "[scenario]\n"
       << "scenario_name = S-164 §3.10 WLA Sample\n"
       << "\n[enable]\ncheck_id = WLA_EN_1\nwla_enabled = true\ninterop_level = 2\nsafety_contour_m = 11.4\nwla_boundary_m = 100.0\npermanent_indication_shown = true\nwla_boundary_shown = true\ns102_legend_datum = LAT\ns104_legend_datum = LAT\n"
       << "\n[adjustment]\nitem_id = ADJ_S104\nis_vertical_clearance = false\nraw_value_m = 10.6\nwater_level_m = 1.2\npick_source = S104AndS102\n"
       << "\n[adjustment]\nitem_id = ADJ_VCLR\nis_vertical_clearance = true\nraw_value_m = 25.0\nwater_level_m = 1.4\npick_source = VerticalClearance\n"
       << "\n[time_period]\ncheck_id = TP_1230\nstart_utc = 2021-11-08T12:30:00Z\nend_utc = 2021-11-08T14:00:00Z\nwindow_water_levels_m = 0.8, 0.3, 0.6\nraw_depth_m = 11.0\nsafety_contour_m = 11.4\npermanent_time_period_indication = true\n"
       << "\n[datum]\ndataset_id = 104AA005X01NW.H5\nreference_vertical_datum = LAT\ndataset_vertical_datum = MSL\n"
       << "\n[datum]\ndataset_id = 102AA005X01SE.H5\nreference_vertical_datum = LAT\ndataset_vertical_datum = LAT\n"
       << "\n[route_plan]\nplan_id = WLA_Low\ncell_id = 101AA00X01NW.000\ndeparture_utc = 2021-11-08T06:00:00Z\nspeed_kn = 11.0\nsafety_contour_m = 11.4\nmin_leg_raw_depth_m = 10.9\nwater_level_at_eta_m = 0.2\n"
       << "\n[route_plan]\nplan_id = WLA_High\ncell_id = 101AA00X01NW.000\ndeparture_utc = 2021-11-08T12:00:00Z\nspeed_kn = 11.0\nsafety_contour_m = 11.4\nmin_leg_raw_depth_m = 10.9\nwater_level_at_eta_m = 1.3\n";
  }

  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_WLA_DISPLAY_OP_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmpdir.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString p1 = QDir(shot_dir).filePath("wdo_default_off.png");
  const QString p2 = QDir(shot_dir).filePath("wdo_day_panel.png");
  const QString p3 = QDir(shot_dir).filePath("wdo_dusk_panel.png");
  const QString p4 = QDir(shot_dir).filePath("wdo_night_panel.png");

  check(run_viewer(viewer, {chart, "--palette", "Day", "--snapshot", p1}) == 0,
        "capture wdo_default_off.png");
  check(run_viewer(viewer, {chart, "--palette", "Day", "--wla-display-operation", ini_path, "--snapshot", p2}) == 0,
        "capture wdo_day_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Dusk", "--wla-display-operation", ini_path, "--snapshot", p3}) == 0,
        "capture wdo_dusk_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Night", "--wla-display-operation", ini_path, "--snapshot", p4}) == 0,
        "capture wdo_night_panel.png");

  const QImage i1(p1), i2(p2), i3(p3), i4(p4);
  check(!i1.isNull() && i1.width() == 1280 && i1.height() == 800, "wdo_default_off 1280x800");
  check(!i2.isNull() && i2.width() == 1280 && i2.height() == 800, "wdo_day_panel 1280x800");
  check(!i3.isNull() && i3.width() == 1280 && i3.height() == 800, "wdo_dusk_panel 1280x800");
  check(!i4.isNull() && i4.width() == 1280 && i4.height() == 800, "wdo_night_panel 1280x800");

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = mean_panel_luma(i2);
  const double dusk_luma = mean_panel_luma(i3);
  const double night_luma = mean_panel_luma(i4);

  std::printf("viewer_wla_display_operation metrics: diff12=%d diff23=%d diff34=%d "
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
    std::cerr << "viewer_wla_display_operation: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "viewer_wla_display_operation: ALL CHECKS PASSED\n";
  return 0;
}
