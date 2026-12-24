#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>

#include <cstdio>
#include <string>

namespace {

int g_failures = 0;

#define CHECK(cond, msg)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "FAIL [line %d]: %s\n", __LINE__, msg);             \
      ++g_failures;                                                            \
    }                                                                          \
  } while (0)

struct RunResult {
  int exit_code{-1};
  QByteArray stdout_bytes;
  QByteArray stderr_bytes;
};

RunResult run_viewer(const QString& viewer_exe, const QStringList& args) {
  QProcess proc;
  proc.start(viewer_exe, args);
  RunResult res;
  if (!proc.waitForStarted(15000)) { res.exit_code = -2; return res; }
  if (!proc.waitForFinished(60000)) {
    proc.kill();
    proc.waitForFinished(5000);
    res.exit_code = -3;
    return res;
  }
  res.exit_code = proc.exitCode();
  res.stdout_bytes = proc.readAllStandardOutput();
  res.stderr_bytes = proc.readAllStandardError();
  return res;
}

long long diff_pixels(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) return -1;
  const QImage ia = a.convertToFormat(QImage::Format_ARGB32);
  const QImage ib = b.convertToFormat(QImage::Format_ARGB32);
  long long diff = 0;
  for (int y = 0; y < ia.height(); ++y) {
    const QRgb* pa = reinterpret_cast<const QRgb*>(ia.constScanLine(y));
    const QRgb* pb = reinterpret_cast<const QRgb*>(ib.constScanLine(y));
    for (int x = 0; x < ia.width(); ++x) {
      if (pa[x] != pb[x]) ++diff;
    }
  }
  return diff;
}

double right_panel_luma(const QImage& img) {
  const QImage ia = img.convertToFormat(QImage::Format_ARGB32);
  const int x0 = ia.width() - 310;
  const int x1 = ia.width() - 10;
  const int y0 = 60;
  const int y1 = ia.height() - 40;
  double sum = 0.0;
  long long cnt = 0;
  for (int y = y0; y < y1; ++y) {
    const QRgb* p = reinterpret_cast<const QRgb*>(ia.constScanLine(y));
    for (int x = x0; x < x1; ++x) {
      const QRgb c = p[x];
      sum += 0.2126 * qRed(c) + 0.7152 * qGreen(c) + 0.0722 * qBlue(c);
      ++cnt;
    }
  }
  return cnt > 0 ? (sum / static_cast<double>(cnt)) : 0.0;
}

} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::fprintf(stderr, "Usage: %s <s100_viewer_exe>\n", argv[0]);
    return 2;
  }
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString dataset = testdata + "/s101/101AA00DS0008.000";
  CHECK(QFile::exists(dataset), "S-101 test dataset exists");

  QTemporaryDir tmp;
  CHECK(tmp.isValid(), "QTemporaryDir valid");

  QString out_dir = qEnvironmentVariable("S100_VIEWER_WLA_ROUTE_OUT_DIR");
  if (out_dir.isEmpty()) {
    out_dir = tmp.path();
  } else {
    QDir().mkpath(out_dir);
  }

  const QString spec_path = tmp.path() + "/wlar_spec.ini";
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate), "write wlar_spec.ini");
    f.write(
        "[route]\n"
        "mode = monitored\n"
        "monitored_schedule = planned\n"
        "own_ship_delta_min = 12\n"
        "off_schedule_tolerance_min = 5\n"
        "base_utc = 2026-12-24T08:00Z\n"
        "half_width = 10\n"
        "time_step_min = 30\n"
        "s101_datum = LAT\n"
        "s102_datum = LAT\n"
        "s104_datum = LAT\n"
        "\n"
        "[waypoint]\n"
        "id = WP1\n"
        "x = 0\n"
        "y = 0\n"
        "eta_min = 0\n"
        "\n"
        "[waypoint]\n"
        "id = WP2\n"
        "x = 60\n"
        "y = 0\n"
        "eta_min = 60\n"
        "\n"
        "[s102_cell]\n"
        "id = C_OVLP\n"
        "min_x = 10\n"
        "min_y = -2\n"
        "max_x = 20\n"
        "max_y = 2\n"
        "depth_m = 10.0\n"
        "\n"
        "[s102_cell]\n"
        "id = C_EAST\n"
        "min_x = 190\n"
        "min_y = -5\n"
        "max_x = 210\n"
        "max_y = 5\n"
        "depth_m = 12.3\n"
        "\n"
        "[s104_record]\n"
        "id = WL_0\n"
        "min_x = 0\n"
        "min_y = -20\n"
        "max_x = 60\n"
        "max_y = 20\n"
        "time_min = 5\n"
        "water_level_m = 1.2\n"
        "\n"
        "[s104_record]\n"
        "id = WL_1\n"
        "min_x = 0\n"
        "min_y = -20\n"
        "max_x = 60\n"
        "max_y = 20\n"
        "time_min = 25\n"
        "water_level_m = 0.4\n"
        "\n"
        "[s104_record]\n"
        "id = WL_2\n"
        "min_x = 0\n"
        "min_y = -20\n"
        "max_x = 60\n"
        "max_y = 20\n"
        "time_min = 45\n"
        "water_level_m = 2.5\n"
        "\n"
        "[s101_feature]\n"
        "id = F_SND\n"
        "name = Sounding E\n"
        "primitive = point\n"
        "min_x = 200\n"
        "min_y = 0\n"
        "max_x = 200\n"
        "max_y = 0\n"
        "attr = sounding\n"
        "value_m = 14.0\n"
        "datum = LAT\n"
        "\n"
        "[s101_feature]\n"
        "id = F_DEP\n"
        "name = Fairway\n"
        "primitive = curve\n"
        "min_x = 12\n"
        "min_y = 0\n"
        "max_x = 18\n"
        "max_y = 0\n"
        "attr = depth_min\n"
        "value_m = 11.0\n"
        "datum = LAT\n"
        "\n"
        "[s101_feature]\n"
        "id = F_BRG\n"
        "name = Main Bridge\n"
        "primitive = curve\n"
        "min_x = 15\n"
        "min_y = -5\n"
        "max_x = 15\n"
        "max_y = 5\n"
        "attr = clearance\n"
        "value_m = 20.0\n"
        "datum = LAT\n"
        "\n"
        "[s101_feature]\n"
        "id = F_PIER\n"
        "name = Pier Light\n"
        "primitive = point\n"
        "min_x = 15\n"
        "min_y = 0\n"
        "max_x = 15\n"
        "max_y = 0\n"
        "attr = height\n"
        "value_m = 15.0\n"
        "datum = MHHW\n");
    f.close();
  }

  // CLI error cases (exit 2 + stderr)
  {
    const auto r_missing = run_viewer(viewer_exe, {dataset, "--wla-route-spec", tmp.path() + "/missing.ini"});
    CHECK(r_missing.exit_code == 2, "missing --wla-route-spec exits 2");
    CHECK(!r_missing.stderr_bytes.isEmpty(), "missing spec writes stderr");

    const auto r_dump_nospec = run_viewer(viewer_exe, {dataset, "--dump-wla-route"});
    CHECK(r_dump_nospec.exit_code == 2, "--dump-wla-route without spec exits 2");
    CHECK(!r_dump_nospec.stderr_bytes.isEmpty(), "dump without spec writes stderr");
  }

  // CLI --dump-wla-route (exit 0 + stdout)
  {
    const auto r_dump = run_viewer(viewer_exe, {dataset, "--wla-route-spec", spec_path, "--dump-wla-route"});
    CHECK(r_dump.exit_code == 0, "--dump-wla-route exits 0");
    const std::string out = r_dump.stdout_bytes.toStdString();
    CHECK(out.find("WLA from 08:00 24 Dec 2026 to 09:00 24 Dec 2026") != std::string::npos, "dump has WLA window");
    CHECK(out.find("Overlap Shoaler Resolved: 1") != std::string::npos, "dump has overlap shoaler resolved");
    CHECK(out.find("Off-Schedule Caution: ACTIVE") != std::string::npos, "dump has off-schedule caution");
    CHECK(out.find("Incompatible vertical datums") != std::string::npos, "dump has incompatible datums");
    CHECK(out.find("17.5 m LAT [WLA from ") != std::string::npos, "dump has 17.5 m clearance");
  }

  // 4-scene 1280x800 screenshot gate
  const QString p1 = out_dir + "/wlar_default_off.png";
  const QString p2 = out_dir + "/wlar_day_panel.png";
  const QString p3 = out_dir + "/wlar_dusk_panel.png";
  const QString p4 = out_dir + "/wlar_night_panel.png";

  CHECK(run_viewer(viewer_exe, {dataset, "--palette", "Day", "--snapshot", p1}).exit_code == 0,
        "wlar_default_off.png snapshot");
  CHECK(run_viewer(viewer_exe, {dataset, "--palette", "Day", "--wla-route-spec", spec_path, "--snapshot", p2}).exit_code == 0,
        "wlar_day_panel.png snapshot");
  CHECK(run_viewer(viewer_exe, {dataset, "--palette", "Dusk", "--wla-route-spec", spec_path, "--snapshot", p3}).exit_code == 0,
        "wlar_dusk_panel.png snapshot");
  CHECK(run_viewer(viewer_exe, {dataset, "--palette", "Night", "--wla-route-spec", spec_path, "--snapshot", p4}).exit_code == 0,
        "wlar_night_panel.png snapshot");

  QImage i1(p1), i2(p2), i3(p3), i4(p4);
  CHECK(!i1.isNull() && i1.width() == 1280 && i1.height() == 800, "wlar_default_off 1280x800");
  CHECK(!i2.isNull() && i2.width() == 1280 && i2.height() == 800, "wlar_day_panel 1280x800");
  CHECK(!i3.isNull() && i3.width() == 1280 && i3.height() == 800, "wlar_dusk_panel 1280x800");
  CHECK(!i4.isNull() && i4.width() == 1280 && i4.height() == 800, "wlar_night_panel 1280x800");

  const long long d12 = diff_pixels(i1, i2);
  const long long d23 = diff_pixels(i2, i3);
  const long long d34 = diff_pixels(i3, i4);
  const double l_day = right_panel_luma(i2);
  const double l_dusk = right_panel_luma(i3);
  const double l_night = right_panel_luma(i4);

  std::printf("viewer_wla_route metrics: diff12=%lld diff23=%lld diff34=%lld day_panel_luma=%.3f dusk_panel_luma=%.4f night_panel_luma=%.4f\n",
              d12, d23, d34, l_day, l_dusk, l_night);

  CHECK(d12 > 0, "diff12 > 0");
  CHECK(d23 > 0, "diff23 > 0");
  CHECK(d34 > 0, "diff34 > 0");
  CHECK(l_dusk < l_day - 20.0, "dusk_panel_luma < day_panel_luma - 20.0");
  CHECK(l_night < l_dusk, "night_panel_luma < dusk_panel_luma");
  CHECK(l_night < 60.0, "night_panel_luma < 60.0");

  if (g_failures > 0) {
    std::fprintf(stderr, "Total failures: %d\n", g_failures);
    return 1;
  }
  std::printf("viewer_wla_route: ALL CHECKS PASSED\n");
  return 0;
}
