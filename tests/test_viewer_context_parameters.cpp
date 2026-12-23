#include <QDir>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <algorithm>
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
    std::cerr << "usage: s100_viewer_context_parameters_tests <viewer_exe>\n";
    return 2;
  }
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);
  const QString cell =
      QString::fromStdString((src_root() / "testdata/s101/101AA00DS0008.000").string());
  const QString pc =
      QString::fromStdString((src_root() / "catalogues/S-101/PC_2.0.0").string());
  const QString cat_root =
      QString::fromStdString((src_root() / "catalogues").string());

  // 1) Invalid --context-pc-root / --set-context-param exit 2 with stderr.
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--context-pc-root", "/nonexistent/ctx"});
    check(r.finished && r.exit_code == 2 && !r.stderr_text.isEmpty(),
          "invalid --context-pc-root exits 2 with stderr");
  }
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--context-pc-root", cat_root,
                               "--set-context-param", "S-101:NationalLanguage=EN"});
    check(r.finished && r.exit_code == 2 && !r.stderr_text.isEmpty(),
          "invalid regex --set-context-param S-101:NationalLanguage=EN exits 2");
  }
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--context-pc-root", cat_root,
                               "--set-context-param", "S-101:ShallowContour=99"});
    check(r.finished && r.exit_code == 2 && !r.stderr_text.isEmpty(),
          "invalid xpath --set-context-param S-101:ShallowContour=99 exits 2");
  }

  // 2) --dump-context-params exits 0 with expected multi-product S-98 §17 summary.
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc,
                               "--context-pc-root", cat_root,
                               "--set-context-param", "S-101:FourShades=true",
                               "--set-context-param", "S-101:NationalLanguage=zho",
                               "--set-context-param", "S-124:PreferredLanguage=eng, zho",
                               "--dump-context-params"});
    check(r.finished && r.exit_code == 0,
          "--dump-context-params exits 0 (got " + std::to_string(r.exit_code) + ")");
    check(r.stdout_text.contains("S-101"), "dump has S-101");
    check(r.stdout_text.contains("S-102"), "dump has S-102");
    check(r.stdout_text.contains("S-111"), "dump has S-111");
    check(r.stdout_text.contains("S-124"), "dump has S-124");
    check(r.stdout_text.contains("MARINER-EXPOSED"), "dump has MARINER-EXPOSED");
    check(r.stdout_text.contains("[override]"), "dump has [override]");
    check(r.stdout_text.contains("Validation: OK"), "dump has Validation: OK");
  }

  // 3) 4-scene 1280x800 screenshot gate (S100_VIEWER_CONTEXT_PARAMS_OUT_DIR).
  QTemporaryDir shot_tmp;
  QString out_dir = shot_tmp.path();
  if (const char* env_out = std::getenv("S100_VIEWER_CONTEXT_PARAMS_OUT_DIR");
      env_out && env_out[0] != '\0') {
    out_dir = QString::fromLocal8Bit(env_out);
    QDir().mkpath(out_dir);
  }
  const QString p1 = out_dir + "/ctx_default_off.png";
  const QString p2 = out_dir + "/ctx_day_panel.png";
  const QString p3 = out_dir + "/ctx_dusk_panel.png";
  const QString p4 = out_dir + "/ctx_night_panel.png";

  const QStringList common_ctx = {
      "--context-pc-root", cat_root,
      "--set-context-param", "S-101:FourShades=true",
      "--set-context-param", "S-101:NationalLanguage=zho",
      "--set-context-param", "S-124:PreferredLanguage=eng, zho",
  };

  auto snap = [&](const QString& path, const QStringList& extra) {
    QStringList args = {cell, "--pc", pc, "--snapshot", path};
    args.append(extra);
    const auto r = run_viewer(viewer_exe, args);
    check(r.finished && r.exit_code == 0,
          "snapshot " + path.toStdString() + " exits 0 (got " +
              std::to_string(r.exit_code) + ", stderr=" + r.stderr_text.toStdString() + ")");
    QImage img(path);
    check(!img.isNull() && img.width() == 1280 && img.height() == 800,
          "snapshot " + path.toStdString() + " is 1280x800");
    return img;
  };

  const QImage img_off = snap(p1, {"--palette", "Day"});
  QStringList day_args = {"--palette", "Day"};
  day_args.append(common_ctx);
  const QImage img_day = snap(p2, day_args);

  QStringList dusk_args = {"--palette", "Dusk"};
  dusk_args.append(common_ctx);
  const QImage img_dusk = snap(p3, dusk_args);

  QStringList night_args = {"--palette", "Night"};
  night_args.append(common_ctx);
  const QImage img_night = snap(p4, night_args);

  const long long diff12 = count_diff_pixels(img_off, img_day, 960, 1280);
  const long long diff23 = count_diff_pixels(img_day, img_dusk, 960, 1280);
  const long long diff34 = count_diff_pixels(img_dusk, img_night, 960, 1280);

  const double day_luma = mean_luma_region(img_day, 970, 80, 1270, 760);
  const double dusk_luma = mean_luma_region(img_dusk, 970, 80, 1270, 760);
  const double night_luma = mean_luma_region(img_night, 970, 80, 1270, 760);

  std::cout << "viewer_context_parameters metrics: diff12=" << diff12
            << " diff23=" << diff23 << " diff34=" << diff34
            << " day_panel_luma=" << day_luma
            << " dusk_panel_luma=" << dusk_luma
            << " night_panel_luma=" << night_luma << "\n";

  check(diff12 > 0, "diff12 > 0 (default off vs day panel)");
  check(diff23 > 0, "diff23 > 0 (day vs dusk panel)");
  check(diff34 > 0, "diff34 > 0 (dusk vs night panel)");
  check(dusk_luma < day_luma - 20.0, "dusk_panel_luma < day_panel_luma - 20");
  check(night_luma < dusk_luma, "night_panel_luma < dusk_panel_luma");
  check(night_luma < 60.0, "night_panel_luma < 60");

  if (g_failures > 0) {
    std::cerr << "viewer_context_parameters: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "viewer_context_parameters: ALL CHECKS PASSED\n";
  return 0;
}
