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

  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_DUAL_FUEL_DISPLAY_PICK_OUT_DIR");
  QString out_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  QDir().mkpath(out_dir);

  const QString ini_path = tmp.path() + QStringLiteral("/dfd_demo.ini");
  {
    QFile f(ini_path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return 1;
    QTextStream ts(&f);
    ts << "[scenario]\n"
       << "name = S-164 §9.4 & §9.5 Dual Fuel Viewer Suite\n\n"
       << "[display]\n"
       << "check_id = DFD_45K\n"
       << "display_scale_den = 45000\n"
       << "center_lat_deg = 60.9963\n"
       << "center_lon_deg = -32.4806\n"
       << "s101_portrayed = true\n"
       << "s57_portrayed = false\n"
       << "s100_overlays_on_s101 = true\n"
       << "s100_overlays_on_s57 = false\n"
       << "active_overlays = S-102,S-104,S-124\n\n"
       << "[display]\n"
       << "check_id = DFD_22K\n"
       << "display_scale_den = 22000\n"
       << "center_lat_deg = 60.9963\n"
       << "center_lon_deg = -32.4806\n"
       << "s101_portrayed = true\n"
       << "s57_portrayed = true\n"
       << "older_format_notice_shown = true\n"
       << "format_boundary_shown = true\n"
       << "s100_overlays_on_s101 = true\n"
       << "s100_overlays_on_s57 = false\n"
       << "active_overlays = S-102,S-104,S-124\n\n"
       << "[pick]\n"
       << "check_id = DFD_PICK\n"
       << "display_scale_den = 45000\n"
       << "pick_lat_deg = 60.9277\n"
       << "pick_lon_deg = -32.4966\n"
       << "unified_display = true\n"
       << "expect_both_formats = true\n\n"
       << "[pick_entry]\n"
       << "format = S57\n"
       << "feature_class = DRGARE\n"
       << "source_cell = GB5X01NW.000\n"
       << "provenance_shown = true\n\n"
       << "[pick_entry]\n"
       << "format = S101\n"
       << "feature_class = DredgedArea\n"
       << "source_cell = 101AA00X01NW.000\n"
       << "provenance_shown = true\n";
  }

  // CLI dump & error exit codes
  QByteArray dump_out;
  if (!run_viewer(viewer_exe, {QStringLiteral("--dump-dual-fuel-display-pick")}, env, 0, &dump_out)) {
    return 1;
  }
  if (!dump_out.contains("Verdict: Warning") ||
      !dump_out.contains("MixedFormatPickUnified")) {
    std::fprintf(stderr, "unexpected dump output\n");
    return 1;
  }
  if (!run_viewer(viewer_exe,
                  {QStringLiteral("--dual-fuel-display-pick"), tmp.path() + QStringLiteral("/missing.ini")},
                  env, 2)) {
    return 1;
  }

  // 4 scenarios: default off, day panel, dusk panel, night panel
  const QString p1 = out_dir + QStringLiteral("/dfd_default_off.png");
  const QString p2 = out_dir + QStringLiteral("/dfd_day_panel.png");
  const QString p3 = out_dir + QStringLiteral("/dfd_dusk_panel.png");
  const QString p4 = out_dir + QStringLiteral("/dfd_night_panel.png");

  if (!run_viewer(viewer_exe, {chart, QStringLiteral("--palette"), QStringLiteral("Day"),
                               QStringLiteral("--snapshot"), p1}, env, 0)) return 1;
  if (!run_viewer(viewer_exe, {chart, QStringLiteral("--palette"), QStringLiteral("Day"),
                               QStringLiteral("--dual-fuel-display-pick"), ini_path,
                               QStringLiteral("--snapshot"), p2}, env, 0)) return 1;
  if (!run_viewer(viewer_exe, {chart, QStringLiteral("--palette"), QStringLiteral("Dusk"),
                               QStringLiteral("--dual-fuel-display-pick"), ini_path,
                               QStringLiteral("--snapshot"), p3}, env, 0)) return 1;
  if (!run_viewer(viewer_exe, {chart, QStringLiteral("--palette"), QStringLiteral("Night"),
                               QStringLiteral("--dual-fuel-display-pick"), ini_path,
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

  std::printf("viewer_dual_fuel_display_pick metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  if (diff12 <= 5000 || diff23 <= 5000 || diff34 <= 5000 ||
      !(dusk_luma < day_luma - 20.0) || !(night_luma < dusk_luma) || !(night_luma < 60.0)) {
    std::fprintf(stderr, "visual/luma gate failed\n");
    return 1;
  }

  std::printf("viewer_dual_fuel_display_pick: ALL CHECKS PASSED\n");
  return 0;
}
