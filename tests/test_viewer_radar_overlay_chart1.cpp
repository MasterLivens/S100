#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QTextStream>

#include <cstdio>
#include <cstdlib>

namespace {

int pixel_diff_count(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) return -1;
  int diff = 0;
  for (int y = 0; y < a.height(); ++y) {
    const QRgb* la = reinterpret_cast<const QRgb*>(a.constScanLine(y));
    const QRgb* lb = reinterpret_cast<const QRgb*>(b.constScanLine(y));
    for (int x = 0; x < a.width(); ++x) {
      if (la[x] != lb[x]) ++diff;
    }
  }
  return diff;
}

double region_mean_luma(const QImage& img, int x0, int y0, int x1, int y1) {
  double sum = 0.0;
  int cnt = 0;
  for (int y = y0; y < y1; ++y) {
    const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
    for (int x = x0; x < x1; ++x) {
      const QRgb p = line[x];
      sum += 0.299 * qRed(p) + 0.587 * qGreen(p) + 0.114 * qBlue(p);
      ++cnt;
    }
  }
  return cnt > 0 ? (sum / cnt) : 0.0;
}

bool run_viewer(const QString& viewer_exe,
                const QStringList& args,
                const QProcessEnvironment& env,
                int expected_exit,
                QByteArray* stdout_out = nullptr) {
  QProcess proc;
  proc.setProcessEnvironment(env);
  proc.start(viewer_exe, args);
  if (!proc.waitForFinished(60000)) {
    std::fprintf(stderr, "viewer timed out\n");
    return false;
  }
  if (stdout_out) *stdout_out = proc.readAllStandardOutput();
  if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != expected_exit) {
    std::fprintf(stderr, "viewer exit=%d expected=%d stderr=%s\n",
                 proc.exitCode(), expected_exit, proc.readAllStandardError().constData());
    return false;
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <s100_viewer>\n", argv[0]);
    return 1;
  }
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString chart = testdata + QStringLiteral("/s101/101AA00DS0008.000");

  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
  env.insert(QStringLiteral("QT_OPENGL"), QStringLiteral("software"));

  QTemporaryDir tmp;
  if (!tmp.isValid()) return 1;

  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_RADAR_OVERLAY_CHART1_OUT_DIR");
  QString out_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  QDir().mkpath(out_dir);

  const QString ini_path = tmp.path() + QStringLiteral("/roc_demo.ini");
  {
    QFile f(ini_path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    QTextStream ts(&f);
    ts << "[scenario]\n"
       << "scenario_name = S-164 §4.5 & §4.9.1 Viewer Suite\n"
       << "radar_image_overlay_enabled = true\n"
       << "high_radar_echo_noise = true\n"
       << "validate_chart_one = true\n\n"
       << "[radar_check]\n"
       << "check_id = RAD_OWN\n"
       << "feature_name = OwnShip\n"
       << "palette = Day\n"
       << "profile = DisplayBase+Lights\n"
       << "range_scale_nm = 3.0\n"
       << "expected_priority = OverRadar\n"
       << "observed_priority = OverRadar\n\n"
       << "[radar_check]\n"
       << "check_id = RAD_AIS\n"
       << "feature_name = AisTarget\n"
       << "palette = Dusk\n"
       << "profile = Other\n"
       << "range_scale_nm = 3.0\n"
       << "expected_priority = OverRadar\n"
       << "observed_priority = OverRadar\n"
       << "is_tracked_or_ais_target = true\n\n"
       << "[plot_check]\n"
       << "check_id = PLOT_6\n"
       << "plot_number = 6\n"
       << "compilation_scale_den = 14000\n"
       << "simplified_point_symbols = false\n"
       << "accuracy_selected = true\n\n"
       << "[plot_check]\n"
       << "check_id = PLOT_11\n"
       << "plot_number = 11\n"
       << "compilation_scale_den = 14000\n"
       << "simplified_point_symbols = true\n"
       << "accuracy_selected = false\n\n"
       << "[interrogation]\n"
       << "check_id = INT_1\n"
       << "symbol_name = ISODGR01\n"
       << "preslib_description = Isolated danger\n\n"
       << "[interrogation]\n"
       << "check_id = INT_2\n"
       << "symbol_name = BOYLAT14\n"
       << "preslib_description = Port lateral buoy\n\n"
       << "[interrogation]\n"
       << "check_id = INT_3\n"
       << "symbol_name = LIGHTS11\n"
       << "preslib_description = Light flare\n";
  }

  // CLI dump & error exit codes
  QByteArray dump_out;
  if (!run_viewer(viewer_exe, {QStringLiteral("--dump-radar-overlay-chart1")}, env, 0, &dump_out)) {
    return 1;
  }
  if (!dump_out.contains("Verdict: Warning") ||
      !dump_out.contains("HighRadarEchoNoiseScenario")) {
    std::fprintf(stderr, "unexpected dump output\n");
    return 1;
  }
  if (!run_viewer(viewer_exe,
                  {QStringLiteral("--radar-overlay-chart1"), tmp.path() + QStringLiteral("/missing.ini")},
                  env, 2)) {
    return 1;
  }

  // 4 scenarios: default off, day panel, dusk panel, night panel
  const QString p1 = out_dir + QStringLiteral("/roc_default_off.png");
  const QString p2 = out_dir + QStringLiteral("/roc_day_panel.png");
  const QString p3 = out_dir + QStringLiteral("/roc_dusk_panel.png");
  const QString p4 = out_dir + QStringLiteral("/roc_night_panel.png");

  if (!run_viewer(viewer_exe, {chart, QStringLiteral("--palette"), QStringLiteral("Day"),
                               QStringLiteral("--snapshot"), p1}, env, 0)) return 1;
  if (!run_viewer(viewer_exe, {chart, QStringLiteral("--palette"), QStringLiteral("Day"),
                               QStringLiteral("--radar-overlay-chart1"), ini_path,
                               QStringLiteral("--snapshot"), p2}, env, 0)) return 1;
  if (!run_viewer(viewer_exe, {chart, QStringLiteral("--palette"), QStringLiteral("Dusk"),
                               QStringLiteral("--radar-overlay-chart1"), ini_path,
                               QStringLiteral("--snapshot"), p3}, env, 0)) return 1;
  if (!run_viewer(viewer_exe, {chart, QStringLiteral("--palette"), QStringLiteral("Night"),
                               QStringLiteral("--radar-overlay-chart1"), ini_path,
                               QStringLiteral("--snapshot"), p4}, env, 0)) return 1;

  QImage i1(p1), i2(p2), i3(p3), i4(p4);
  if (i1.size() != QSize(1280, 800) || i2.size() != QSize(1280, 800) ||
      i3.size() != QSize(1280, 800) || i4.size() != QSize(1280, 800)) {
    std::fprintf(stderr, "unexpected screenshot dimensions\n");
    return 1;
  }

  const int diff12 = pixel_diff_count(i1, i2);
  const int diff23 = pixel_diff_count(i2, i3);
  const int diff34 = pixel_diff_count(i3, i4);
  const double day_luma = region_mean_luma(i2, 970, 50, 1270, 760);
  const double dusk_luma = region_mean_luma(i3, 970, 50, 1270, 760);
  const double night_luma = region_mean_luma(i4, 970, 50, 1270, 760);

  std::printf("viewer_radar_overlay_chart1 metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  if (diff12 <= 5000 || diff23 <= 5000 || diff34 <= 5000 ||
      !(dusk_luma < day_luma - 20.0) || !(night_luma < dusk_luma) || !(night_luma < 60.0)) {
    std::fprintf(stderr, "visual/luma gate failed\n");
    return 1;
  }

  std::printf("viewer_radar_overlay_chart1: ALL CHECKS PASSED\n");
  return 0;
}
