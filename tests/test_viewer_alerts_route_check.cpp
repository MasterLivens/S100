// Offscreen Qt6 Viewer CTest for IHO-S100-ALERTS-ROUTE-CHECK (S-98 §12.10.2-12.10.5 & §16).
// Verifies:
//   - Strict CLI validation (exit code 2 + stderr on invalid flags)
//   - --dump-alerts deterministic stdout summary & exit 0 (including --alert-hide-vg)
//   - 4 required 1280x800 scenes exported when S100_VIEWER_ALERTS_OUT_DIR is set:
//       1. alert_default_off.png
//       2. alert_route_plan.png
//       3. alert_monitor_zoc.png
//       4. alert_night_panel.png (Night panel mean luma < 60, strictly 1280x800)

#include <QCoreApplication>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStringList>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    ++g_failures;
  }
}

fs::path src_root() {
#ifdef S100_SOURCE_DIR
  return fs::path(S100_SOURCE_DIR);
#else
  return fs::current_path();
#endif
}

struct ProcResult {
  int exit_code{-1};
  std::string out;
  std::string err;
  bool finished{false};
};

ProcResult run_viewer(const QString& viewer_exe, const QStringList& args) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
  env.insert(QStringLiteral("QT_OPENGL"), QStringLiteral("software"));
  proc.setProcessEnvironment(env);
  proc.start(viewer_exe, args);
  ProcResult r;
  r.finished = proc.waitForFinished(60000);
  r.exit_code = proc.exitCode();
  r.out = proc.readAllStandardOutput().toStdString();
  r.err = proc.readAllStandardError().toStdString();
  return r;
}

std::size_t diff_pixels_rect(const QImage& a, const QImage& b, int x0, int y0, int x1, int y1) {
  if (a.size() != b.size()) return 0;
  std::size_t count = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++count;
    }
  }
  return count;
}

double mean_luma_rect(const QImage& img, int x0, int y0, int x1, int y1) {
  double sum = 0.0;
  std::size_t n = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const QRgb px = img.pixel(x, y);
      sum += 0.299 * qRed(px) + 0.587 * qGreen(px) + 0.114 * qBlue(px);
      ++n;
    }
  }
  return n > 0 ? (sum / static_cast<double>(n)) : 255.0;
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <s100_viewer_exe>\n", argv[0]);
    return 2;
  }
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);
  const QString cell = QString::fromStdString((src_root() / "testdata/s101/101AA00DS0008.000").string());

  const char* env_out = std::getenv("S100_VIEWER_ALERTS_OUT_DIR");
  fs::path out_dir;
  bool keep_dir = false;
  if (env_out && env_out[0] != '\0') {
    out_dir = fs::path(env_out);
    keep_dir = true;
  } else {
    const auto ts = std::chrono::steady_clock::now().time_since_epoch().count();
    out_dir = fs::temp_directory_path() / ("s100-viewer-alerts-" + std::to_string(ts));
  }
  fs::create_directories(out_dir);

  // 1. Strict CLI validation (exit code 2 + stderr)
  {
    const auto r1 = run_viewer(viewer_exe, {cell, "--alert-mode", "bogus"});
    check(r1.finished && r1.exit_code == 2 && !r1.err.empty(), "invalid --alert-mode exits 2");

    const auto r2 = run_viewer(viewer_exe, {cell, "--alert-mode", "plan"});
    check(r2.finished && r2.exit_code == 2 && !r2.err.empty(), "--alert-mode plan without --route exits 2");

    const auto r3 = run_viewer(viewer_exe, {cell, "--alert-mode", "plan", "--route", "62.7,-32.5"});
    check(r3.finished && r3.exit_code == 2 && !r3.err.empty(), "--route with 1 waypoint exits 2");

    const auto r4 = run_viewer(viewer_exe, {cell, "--alert-mode", "monitor"});
    check(r4.finished && r4.exit_code == 2 && !r4.err.empty(), "--alert-mode monitor without --own-ship exits 2");

    const auto r5 = run_viewer(viewer_exe, {cell, "--alert-mode", "monitor", "--own-ship", "62.7,-32.5,45"});
    check(r5.finished && r5.exit_code == 2 && !r5.err.empty(), "malformed --own-ship exits 2");

    const auto r6 = run_viewer(viewer_exe, {cell, "--lookahead-min", "0"});
    check(r6.finished && r6.exit_code == 2 && !r6.err.empty(), "--lookahead-min 0 exits 2");

    const auto r7 = run_viewer(viewer_exe, {cell, "--cross-track-m", "-5"});
    check(r7.finished && r7.exit_code == 2 && !r7.err.empty(), "--cross-track-m -5 exits 2");

    const auto r8 = run_viewer(viewer_exe, {cell, "--alert-hide-vg", "notanint"});
    check(r8.finished && r8.exit_code == 2 && !r8.err.empty(), "invalid --alert-hide-vg exits 2");
  }

  // 2. --dump-alerts deterministic stdout & exit 0 (including --alert-hide-vg)
  {
    const auto rd = run_viewer(
        viewer_exe,
        {cell, "--alert-mode", "plan", "--route", "62.67,-32.63;62.83,-32.47",
         "--cross-track-m", "500", "--alert-zoc-extend", "--alert-hide-vg", "53010",
         "--dump-alerts"});
    check(rd.finished && rd.exit_code == 0, "--dump-alerts exits 0");
    check(rd.out.find("Alerts & Route Check") != std::string::npos, "--dump-alerts header");
    check(rd.out.find("Mode: plan") != std::string::npos, "--dump-alerts Mode: plan");
    check(rd.out.find("ZOC extension (S-98 Table 3):") != std::string::npos, "--dump-alerts ZOC line");
    check(rd.out.find("SafetyContourHighlightOffMsg") != std::string::npos,
          "--dump-alerts emits SafetyContourHighlightOffMsg when vg 53010 hidden");
  }

  // 3. Export 4 required 1280x800 scenes
  const fs::path p1 = out_dir / "alert_default_off.png";
  const fs::path p2 = out_dir / "alert_route_plan.png";
  const fs::path p3 = out_dir / "alert_monitor_zoc.png";
  const fs::path p4 = out_dir / "alert_night_panel.png";

  const auto s1 = run_viewer(viewer_exe, {cell, "--snapshot", QString::fromStdString(p1.string())});
  check(s1.finished && s1.exit_code == 0, "scene 1 alert_default_off exits 0");

  const auto s2 = run_viewer(
      viewer_exe,
      {cell, "--alert-mode", "plan", "--route", "62.67,-32.63;62.83,-32.47",
       "--cross-track-m", "400", "--snapshot", QString::fromStdString(p2.string())});
  check(s2.finished && s2.exit_code == 0, "scene 2 alert_route_plan exits 0");

  const auto s3 = run_viewer(
      viewer_exe,
      {cell, "--alert-mode", "monitor", "--own-ship", "62.70,-32.58,45,15",
       "--lookahead-min", "25", "--cross-track-m", "300", "--alert-zoc-extend",
       "--snapshot", QString::fromStdString(p3.string())});
  check(s3.finished && s3.exit_code == 0, "scene 3 alert_monitor_zoc exits 0");

  const auto s4 = run_viewer(
      viewer_exe,
      {cell, "--palette", "Night", "--alert-mode", "monitor", "--own-ship", "62.70,-32.58,45,15",
       "--lookahead-min", "25", "--cross-track-m", "300", "--alert-zoc-extend",
       "--snapshot", QString::fromStdString(p4.string())});
  check(s4.finished && s4.exit_code == 0, "scene 4 alert_night_panel exits 0");

  QImage img1(QString::fromStdString(p1.string()));
  QImage img2(QString::fromStdString(p2.string()));
  QImage img3(QString::fromStdString(p3.string()));
  QImage img4(QString::fromStdString(p4.string()));

  check(!img1.isNull() && img1.width() == 1280 && img1.height() == 800, "scene 1 is 1280x800");
  check(!img2.isNull() && img2.width() == 1280 && img2.height() == 800, "scene 2 is 1280x800");
  check(!img3.isNull() && img3.width() == 1280 && img3.height() == 800, "scene 3 is 1280x800");
  check(!img4.isNull() && img4.width() == 1280 && img4.height() == 800, "scene 4 is 1280x800");

  if (!img1.isNull() && !img2.isNull() && !img3.isNull() && !img4.isNull()) {
    const std::size_t diff12_panel = diff_pixels_rect(img1, img2, 965, 65, 1270, 660);
    const std::size_t diff12_chart = diff_pixels_rect(img1, img2, 260, 65, 955, 740);
    const std::size_t diff23_panel = diff_pixels_rect(img2, img3, 965, 65, 1270, 660);
    const std::size_t diff23_chart = diff_pixels_rect(img2, img3, 260, 65, 955, 740);
    const double night_panel_luma = mean_luma_rect(img4, 965, 65, 1270, 660);

    std::printf(
        "viewer_alerts_route_check: diff12_panel=%zu diff12_chart=%zu diff23_panel=%zu "
        "diff23_chart=%zu night_panel_luma=%.2f\n",
        diff12_panel, diff12_chart, diff23_panel, diff23_chart, night_panel_luma);

    check(diff12_panel > 0, "diff12_panel > 0 (right panel visible in scene 2)");
    check(diff12_chart > 0, "diff12_chart > 0 (route corridor & highlights visible in scene 2)");
    check(diff23_panel > 0, "diff23_panel > 0 (panel text differs between plan & monitor+ZOC)");
    check(diff23_chart > 0, "diff23_chart > 0 (overlay differs between plan & monitor+ZOC)");
    if (!(night_panel_luma < 60.0)) {
      std::fprintf(stderr,
                   "DIAG night_panel_luma bands: x[965..1065]=%.2f x[1065..1165]=%.2f x[1165..1270]=%.2f\n",
                   mean_luma_rect(img4, 965, 65, 1065, 660),
                   mean_luma_rect(img4, 1065, 65, 1165, 660),
                   mean_luma_rect(img4, 1165, 65, 1270, 660));
    }
    check(night_panel_luma < 60.0, "Night panel mean luma < 60");
  }

  if (!keep_dir) {
    std::error_code ec;
    fs::remove_all(out_dir, ec);
  }

  if (g_failures > 0) {
    std::fprintf(stderr, "viewer_alerts_route_check: %d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("viewer_alerts_route_check: ALL CHECKS PASSED\n");
  return 0;
}
