#include <QDir>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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
    std::cerr << "usage: s100_viewer_tidal_stream_panel_tests <viewer_exe>\n";
    return 2;
  }
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);
  const QString cell =
      QString::fromStdString((src_root() / "testdata/s101/101AA00DS0008.000").string());
  const QString pc =
      QString::fromStdString((src_root() / "catalogues/S-101/PC_2.0.0").string());

  // Offline synthetic fixture: S-98 §15.4 Table 6 Plymouth Devonport / 0014 + second table.
  QTemporaryDir fix_tmp;
  const fs::path ini_path = fs::path(fix_tmp.path().toStdString()) / "tidal_panels.ini";
  {
    std::ofstream ofs(ini_path, std::ios::binary);
    ofs << R"(# S-98 §15.4 Table 6 synthetic fixture
[table]
station_name = Plymouth Devonport
station_number = 0014
data_from = S-101
reference_tide = High Water
reference_tide_type = Springs
stream_depth = 1.0
entry = -6, 317, 1.1
entry = -3, 305, 0.8
entry = 0, 113, 0.1
entry = 3, 128, 0.9
entry = 6, 305, 0.9

[table]
station_name = Falmouth Bay
station_number = 0021
data_from = S-101
reference_tide = Low Water
reference_tide_type = Neaps
stream_depth = 0.5
entry = -2, 085, 0.5
entry = 0, 092, 0.2
entry = 2, 260, 0.7
)";
  }
  const QString ini_arg = QString::fromStdString(ini_path.string());

  // 1) Invalid/missing --tidal-stream exits 2 with stderr.
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--tidal-stream", "/nonexistent/tidal.ini"});
    check(r.finished && r.exit_code == 2,
          "invalid --tidal-stream exits 2 (got " + std::to_string(r.exit_code) + ")");
    check(!r.stderr_text.isEmpty(), "invalid --tidal-stream writes stderr");
  }
  {
    const auto r = run_viewer(viewer_exe, {cell, "--pc", pc, "--tidal-stream"});
    check(r.finished && r.exit_code == 2,
          "missing --tidal-stream value exits 2 (got " + std::to_string(r.exit_code) + ")");
    check(!r.stderr_text.isEmpty(), "missing --tidal-stream value writes stderr");
  }

  // 2) --dump-tidal-stream prints deterministic S-98 Table 6 summary and exits 0.
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--tidal-stream", ini_arg,
                               "--dump-tidal-stream"});
    check(r.finished && r.exit_code == 0,
          "--dump-tidal-stream exits 0 (got " + std::to_string(r.exit_code) + ")");
    check(r.stdout_text.contains("Plymouth Devonport"), "dump contains Plymouth Devonport");
    check(r.stdout_text.contains("0014"), "dump contains 0014");
    check(r.stdout_text.contains("high water"), "dump contains high water");
    check(r.stdout_text.contains("=== Table 2/2 ==="), "dump contains Table 2/2 header");
    check(r.stdout_text.contains("Falmouth Bay"), "dump contains Falmouth Bay");
  }

  // 3) 4-scene 1280x800 screenshot gate via S100_VIEWER_TIDAL_STREAM_OUT_DIR.
  QTemporaryDir out_tmp;
  QString out_dir = out_tmp.path();
  if (const char* env_dir = std::getenv("S100_VIEWER_TIDAL_STREAM_OUT_DIR")) {
    if (*env_dir) {
      out_dir = QString::fromLocal8Bit(env_dir);
      QDir().mkpath(out_dir);
    }
  }

  const QString p1 = out_dir + "/ts_default_off.png";
  const QString p2 = out_dir + "/ts_day_panel.png";
  const QString p3 = out_dir + "/ts_dusk_panel.png";
  const QString p4 = out_dir + "/ts_night_panel.png";

  {
    const auto r = run_viewer(viewer_exe, {cell, "--pc", pc, "--palette", "Day", "--snapshot", p1});
    check(r.finished && r.exit_code == 0, "scene 1 default off exits 0");
  }
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Day",
                               "--tidal-stream", ini_arg, "--snapshot", p2});
    check(r.finished && r.exit_code == 0, "scene 2 Day panel exits 0");
  }
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Dusk",
                               "--tidal-stream", ini_arg, "--snapshot", p3});
    check(r.finished && r.exit_code == 0, "scene 3 Dusk panel exits 0");
  }
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Night",
                               "--tidal-stream", ini_arg, "--snapshot", p4});
    check(r.finished && r.exit_code == 0, "scene 4 Night panel exits 0");
  }

  const QImage img1(p1);
  const QImage img2(p2);
  const QImage img3(p3);
  const QImage img4(p4);
  check(!img1.isNull() && img1.width() == 1280 && img1.height() == 800,
        "ts_default_off.png is 1280x800");
  check(!img2.isNull() && img2.width() == 1280 && img2.height() == 800,
        "ts_day_panel.png is 1280x800");
  check(!img3.isNull() && img3.width() == 1280 && img3.height() == 800,
        "ts_dusk_panel.png is 1280x800");
  check(!img4.isNull() && img4.width() == 1280 && img4.height() == 800,
        "ts_night_panel.png is 1280x800");

  if (!img1.isNull() && !img2.isNull() && !img3.isNull() && !img4.isNull()) {
    const long long diff12 = count_diff_pixels(img1, img2, 950, 1280);
    const long long diff23 = count_diff_pixels(img2, img3, 950, 1280);
    const long long diff34 = count_diff_pixels(img3, img4, 950, 1280);
    const double day_luma = mean_luma_region(img2, 960, 50, 1275, 760);
    const double dusk_luma = mean_luma_region(img3, 960, 50, 1275, 760);
    const double night_luma = mean_luma_region(img4, 960, 50, 1275, 760);

    std::printf(
        "viewer_tidal_stream_panel: diff12=%lld diff23=%lld diff34=%lld "
        "day_panel_luma=%.2f dusk_panel_luma=%.2f night_panel_luma=%.2f\n",
        diff12, diff23, diff34, day_luma, dusk_luma, night_luma);
    check(diff12 > 20000, "diff12 > 20000");
    check(diff23 > 20000, "diff23 > 20000");
    check(diff34 > 20000, "diff34 > 20000");
    check(dusk_luma < day_luma - 20.0, "dusk_panel_luma < day_panel_luma - 20.0");
    check(night_luma < dusk_luma, "night_panel_luma < dusk_panel_luma");
    check(night_luma < 60.0, "night_panel_luma < 60.0");
  }

  if (g_failures > 0) {
    std::cerr << "viewer_tidal_stream_panel: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "viewer_tidal_stream_panel: ALL CHECKS PASSED\n";
  return 0;
}
