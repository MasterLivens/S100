#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

int count_diff_pixels(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) {
    return -1;
  }
  int diff = 0;
  for (int y = 0; y < a.height(); ++y) {
    for (int x = 0; x < a.width(); ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) {
        ++diff;
      }
    }
  }
  return diff;
}

double right_panel_luma(const QImage& img) {
  // Sample right-side panel region (x in [img.width()-300, img.width()-16], y in [40, img.height()-40])
  const int x0 = std::max(0, img.width() - 300);
  const int x1 = std::max(x0 + 1, img.width() - 16);
  const int y0 = 40;
  const int y1 = std::max(y0 + 1, img.height() - 40);
  double sum = 0.0;
  int count = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const QRgb px = img.pixel(x, y);
      sum += 0.299 * qRed(px) + 0.587 * qGreen(px) + 0.114 * qBlue(px);
      ++count;
    }
  }
  return count > 0 ? (sum / static_cast<double>(count)) : 0.0;
}

bool run_viewer(const QString& viewer_bin, const QStringList& args,
                int expected_rc, QString* out_stdout = nullptr) {
  QProcess proc;
  proc.setProgram(viewer_bin);
  proc.setArguments(args);
  proc.start();
  if (!proc.waitForFinished(60000)) {
    std::cerr << "FAIL: viewer timed out\n";
    proc.kill();
    return false;
  }
  if (out_stdout) {
    *out_stdout = QString::fromUtf8(proc.readAllStandardOutput());
  }
  if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != expected_rc) {
    std::cerr << "FAIL: viewer exit code " << proc.exitCode()
              << " expected " << expected_rc << "\n"
              << proc.readAllStandardError().toStdString() << "\n";
    return false;
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::cerr << "Usage: s100_viewer_display_settings_extras_tests <viewer_binary>\n";
    return 2;
  }
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);
  const QByteArray testdata_env = qgetenv("S100_TESTDATA");
  const QString testdata_dir = testdata_env.isEmpty()
                                   ? QDir::currentPath() + "/testdata"
                                   : QString::fromLocal8Bit(testdata_env);
  const QString s101_file = testdata_dir + "/s101/101AA00DS0008.000";

  // 1. CLI --dump-display-settings-extras (builtin) -> exit 0
  QString dump_out;
  check(run_viewer(viewer_bin, {"--dump-display-settings-extras"}, 0, &dump_out),
        "--dump-display-settings-extras builtin exit 0");
  check(dump_out.contains("Verdict: Warning"), "dump output contains Verdict: Warning");
  check(dump_out.contains("ScaleMinimumDisabled"), "dump output contains ScaleMinimumDisabled");

  // 2. CLI missing / invalid file -> exit 2
  check(run_viewer(viewer_bin,
                   {"--display-settings-extras", "/nonexistent_dse_file_xyz.ini",
                    "--dump-display-settings-extras"},
                   2),
        "missing INI file exits with code 2");
  check(run_viewer(viewer_bin, {"--display-settings-extras"}, 2),
        "missing --display-settings-extras arg exits with code 2");

  // 3. Four 1280x800 snapshots
  QTemporaryDir tmp_dir;
  check(tmp_dir.isValid(), "QTemporaryDir valid");

  const QByteArray out_dir_env = qgetenv("S100_VIEWER_DISPLAY_SETTINGS_EXTRAS_OUT_DIR");
  QString shot_dir = tmp_dir.path();
  if (!out_dir_env.isEmpty()) {
    shot_dir = QString::fromLocal8Bit(out_dir_env);
    QDir().mkpath(shot_dir);
  }

  const QString p_off = shot_dir + "/dse_default_off.png";
  const QString p_day = shot_dir + "/dse_day_panel.png";
  const QString p_dusk = shot_dir + "/dse_dusk_panel.png";
  const QString p_night = shot_dir + "/dse_night_panel.png";

  check(run_viewer(viewer_bin, {s101_file, "--palette", "Day", "--snapshot", p_off}, 0),
        "snapshot dse_default_off");
  check(run_viewer(viewer_bin,
                   {s101_file, "--palette", "Day", "--display-settings-extras", "builtin",
                    "--snapshot", p_day},
                   0),
        "snapshot dse_day_panel");
  check(run_viewer(viewer_bin,
                   {s101_file, "--palette", "Dusk", "--display-settings-extras", "builtin",
                    "--snapshot", p_dusk},
                   0),
        "snapshot dse_dusk_panel");
  check(run_viewer(viewer_bin,
                   {s101_file, "--palette", "Night", "--display-settings-extras", "builtin",
                    "--snapshot", p_night},
                   0),
        "snapshot dse_night_panel");

  QImage img_off(p_off);
  QImage img_day(p_day);
  QImage img_dusk(p_dusk);
  QImage img_night(p_night);

  check(!img_off.isNull() && img_off.width() == 1280 && img_off.height() == 800,
        "dse_default_off is 1280x800");
  check(!img_day.isNull() && img_day.width() == 1280 && img_day.height() == 800,
        "dse_day_panel is 1280x800");
  check(!img_dusk.isNull() && img_dusk.width() == 1280 && img_dusk.height() == 800,
        "dse_dusk_panel is 1280x800");
  check(!img_night.isNull() && img_night.width() == 1280 && img_night.height() == 800,
        "dse_night_panel is 1280x800");

  const int diff12 = count_diff_pixels(img_off, img_day);
  const int diff23 = count_diff_pixels(img_day, img_dusk);
  const int diff34 = count_diff_pixels(img_dusk, img_night);
  const double day_luma = right_panel_luma(img_day);
  const double dusk_luma = right_panel_luma(img_dusk);
  const double night_luma = right_panel_luma(img_night);

  std::cout << "viewer_display_settings_extras metrics: diff12=" << diff12
            << " diff23=" << diff23 << " diff34=" << diff34
            << " day_panel_luma=" << day_luma
            << " dusk_panel_luma=" << dusk_luma
            << " night_panel_luma=" << night_luma << "\n";

  check(diff12 > 5000, "diff12 > 5000");
  check(diff23 > 5000, "diff23 > 5000");
  check(diff34 > 5000, "diff34 > 5000");
  check(dusk_luma < day_luma - 20.0, "dusk_panel_luma < day_panel_luma - 20");
  check(night_luma < dusk_luma, "night_panel_luma < dusk_panel_luma");
  check(night_luma < 60.0, "night_panel_luma < 60");

  if (g_failures > 0) {
    std::cerr << "viewer_display_settings_extras FAILED with " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "viewer_display_settings_extras: ALL CHECKS PASSED\n";
  return 0;
}
