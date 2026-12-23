#include <QDir>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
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

struct RunResult {
  int exit_code = -1;
  QString stdout_text;
  QString stderr_text;
  bool finished = false;
};

RunResult run_viewer(const QString& viewer_exe, const QStringList& args) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  env.insert("QT_OPENGL", "software");
  proc.setProcessEnvironment(env);
  proc.start(viewer_exe, args);
  RunResult res;
  if (!proc.waitForStarted(15000)) return res;
  res.finished = proc.waitForFinished(60000);
  if (res.finished) {
    res.exit_code = proc.exitCode();
    res.stdout_text = QString::fromUtf8(proc.readAllStandardOutput());
    res.stderr_text = QString::fromUtf8(proc.readAllStandardError());
  }
  return res;
}

long long count_diff_pixels(const QImage& a, const QImage& b, int x0, int x1) {
  if (a.size() != b.size()) return -1;
  const int w = a.width();
  const int h = a.height();
  const int xs = std::max(0, x0);
  const int xe = std::min(w, x1);
  long long diff = 0;
  for (int y = 0; y < h; ++y) {
    for (int x = xs; x < xe; ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++diff;
    }
  }
  return diff;
}

double mean_luma_region(const QImage& img, int x0, int y0, int x1, int y1) {
  const int xs = std::max(0, x0);
  const int ys = std::max(0, y0);
  const int xe = std::min(img.width(), x1);
  const int ye = std::min(img.height(), y1);
  double sum = 0.0;
  long long cnt = 0;
  for (int y = ys; y < ye; ++y) {
    for (int x = xs; x < xe; ++x) {
      const QRgb px = img.pixel(x, y);
      sum += 0.2126 * qRed(px) + 0.7152 * qGreen(px) + 0.0722 * qBlue(px);
      ++cnt;
    }
  }
  return cnt > 0 ? sum / static_cast<double>(cnt) : 255.0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "usage: s100_viewer_display_calibration_tests <viewer_exe>\n";
    return 2;
  }
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);
  const QString cell =
      QString::fromStdString((src_root() / "testdata/s101/101AA00DS0008.000").string());
  const QString pc =
      QString::fromStdString((src_root() / "catalogues/S-101/PC_2.0.0").string());

  // 1) Invalid --calibration-mode exits 2 with stderr.
  {
    const auto r = run_viewer(viewer_exe, {cell, "--pc", pc, "--calibration-mode", "bogus"});
    check(r.finished && r.exit_code == 2,
          "invalid --calibration-mode exits 2 (got " + std::to_string(r.exit_code) + ")");
    check(!r.stderr_text.isEmpty(), "invalid --calibration-mode writes stderr");
  }
  {
    const auto r = run_viewer(viewer_exe, {cell, "--pc", pc, "--calibration-mode"});
    check(r.finished && r.exit_code == 2,
          "missing --calibration-mode value exits 2 (got " + std::to_string(r.exit_code) + ")");
    check(!r.stderr_text.isEmpty(), "missing --calibration-mode value writes stderr");
  }

  // 2) --dump-calibration prints deterministic report to stdout and exits 0.
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Dusk", "--dump-calibration"});
    check(r.finished && r.exit_code == 0,
          "--dump-calibration exits 0 (got " + std::to_string(r.exit_code) + ")");
    check(r.stdout_text.contains("Display Calibration (S-98"),
          "--dump-calibration header present");
    check(r.stdout_text.contains("Palette: Dusk"),
          "--dump-calibration reflects Dusk palette");
    check(r.stdout_text.contains("BLKADJ01"), "--dump-calibration contains BLKADJ01");
    check(r.stdout_text.contains("CHKSYM01"), "--dump-calibration contains CHKSYM01");
    check(r.stdout_text.contains("20/20 distinguishable"),
          "--dump-calibration reports 20/20 distinguishable");
  }

  // 3) 4-scene 1280x800 screenshot gate.
  QTemporaryDir tmp_dir;
  QString out_dir = tmp_dir.path();
  if (const char* env_dir = std::getenv("S100_VIEWER_CALIBRATION_OUT_DIR")) {
    if (*env_dir) {
      out_dir = QString::fromLocal8Bit(env_dir);
      QDir().mkpath(out_dir);
    }
  }

  const QString p1 = out_dir + "/cal_default_off.png";
  const QString p2 = out_dir + "/cal_color_test_day.png";
  const QString p3 = out_dir + "/cal_full_dusk.png";
  const QString p4 = out_dir + "/cal_full_night.png";

  // Scene 1: default off
  {
    const auto r = run_viewer(viewer_exe, {cell, "--pc", pc, "--palette", "Day", "--snapshot", p1});
    check(r.finished && r.exit_code == 0, "scene 1 default off exits 0");
  }
  // Scene 2: color-test Day
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Day",
                               "--calibration-mode", "color-test", "--snapshot", p2});
    check(r.finished && r.exit_code == 0, "scene 2 color-test Day exits 0");
  }
  // Scene 3: full Dusk
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Dusk",
                               "--calibration-mode", "full", "--snapshot", p3});
    check(r.finished && r.exit_code == 0, "scene 3 full Dusk exits 0");
  }
  // Scene 4: full Night
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Night",
                               "--calibration-mode", "full", "--snapshot", p4});
    check(r.finished && r.exit_code == 0, "scene 4 full Night exits 0");
  }

  const QImage img1(p1);
  const QImage img2(p2);
  const QImage img3(p3);
  const QImage img4(p4);
  check(!img1.isNull() && img1.width() == 1280 && img1.height() == 800,
        "cal_default_off.png is 1280x800");
  check(!img2.isNull() && img2.width() == 1280 && img2.height() == 800,
        "cal_color_test_day.png is 1280x800");
  check(!img3.isNull() && img3.width() == 1280 && img3.height() == 800,
        "cal_full_dusk.png is 1280x800");
  check(!img4.isNull() && img4.width() == 1280 && img4.height() == 800,
        "cal_full_night.png is 1280x800");

  if (!img1.isNull() && !img2.isNull() && !img3.isNull() && !img4.isNull()) {
    const long long diff12 = count_diff_pixels(img1, img2, 260, 1280);
    const long long diff23 = count_diff_pixels(img2, img3, 260, 1280);
    const long long diff34 = count_diff_pixels(img3, img4, 260, 1280);
    const double night_panel_luma = mean_luma_region(img4, 960, 50, 1275, 760);

    std::printf("viewer_display_calibration: diff12=%lld diff23=%lld diff34=%lld night_panel_luma=%.2f\n",
                diff12, diff23, diff34, night_panel_luma);
    check(diff12 > 50000, "diff12 > 50000 (color-test Day visibly differs from default off)");
    check(diff23 > 50000, "diff23 > 50000 (full Dusk visibly differs from color-test Day)");
    check(diff34 > 50000, "diff34 > 50000 (full Night visibly differs from full Dusk)");
    check(night_panel_luma < 60.0, "Night right-side calibration panel mean luma < 60");
  }

  if (g_failures > 0) {
    std::cerr << "viewer_display_calibration: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "viewer_display_calibration: ALL CHECKS PASSED\n";
  return 0;
}
