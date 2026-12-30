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
    std::cerr << "usage: s100_viewer_scale_nav_purpose_tests <s100_viewer>\n";
    return 2;
  }
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString chart = testdata + "/s101/101AA00DS0008.000";

  QTemporaryDir tmpdir;
  check(tmpdir.isValid(), "QTemporaryDir valid");

  // 1. --dump-scale-nav-purpose default builtin suite exits 0
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--dump-scale-nav-purpose"}, &out, &err);
    check(rc == 0, "--dump-scale-nav-purpose exits 0");
    check(out.contains("S-164 Scale & Navigation Purpose Report"), "dump contains report title");
    check(out.contains("OverscaleActive"), "dump contains OverscaleActive warning");
    check(out.contains("SameScaleOverlapPresent"), "dump contains SameScaleOverlapPresent warning");
    check(out.contains("ScaleMinimumDisabled"), "dump contains ScaleMinimumDisabled warning");
  }

  // 2. --scale-nav-purpose missing file exits 2
  {
    QString out, err;
    const int rc = run_viewer(viewer, {"--scale-nav-purpose", tmpdir.filePath("missing.ini"),
                                       "--dump-scale-nav-purpose"}, &out, &err);
    check(rc == 2, "missing --scale-nav-purpose file exits 2");
  }

  // 3. Valid custom INI + 4 screenshots
  const QString ini_path = tmpdir.filePath("snp_scene.ini");
  {
    QFile f(ini_path);
    check(f.open(QIODevice::WriteOnly | QIODevice::Text), "open temp INI");
    QTextStream ts(&f);
    ts << "[scenario]\n"
       << "scenario_name = S-164 §3.9 Sample\n"
       << "\n[case]\ncase_id = OS1_25K\ncase_name = OverscaleIndication1\nkind = OverscaleIndication\ncell_id = 101AA00X01NE.000\ndisplay_scale_den = 20000\nmax_display_scale_den = 25000\n"
       << "\n[case]\ncase_id = SB_45K\ncase_name = ScaleBoundary\nkind = ScaleBoundary\ncell_id = 101AA00X0000.000\ndisplay_scale_den = 45000\nmax_display_scale_den = 52000\nchart_scale_boundaries = true\nhas_adjacent_different_scale = true\nboundary_style = LC(SCLBDY51)\n"
       << "\n[case]\ncase_id = OV_90K\ncase_name = OverlappingData\nkind = OverlappingData\ncell_id = 101AA00OVRLP.000\ndisplay_scale_den = 90000\nmax_display_scale_den = 90000\nis_same_scale_overlap = true\ndisplayed_overlap_cell_count = 1\n"
       << "\n[case]\ncase_id = SM_200K_OFF\ncase_name = ScaleMinimum_200k_Off\nkind = ScaleMinimum\ncell_id = 101AA00SCAMN.000\ndisplay_scale_den = 200000\nmax_display_scale_den = 90000\nscale_minimum_enabled = false\n"
       << "\n[feature]\nfeature_id = F1\ncase_id = SM_200K_OFF\nscale_minimum = 119000\n"
       << "\n[feature]\nfeature_id = F2\ncase_id = SM_200K_OFF\nscale_minimum = 179999\n";
  }

  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_SCALE_NAV_PURPOSE_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmpdir.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString p1 = QDir(shot_dir).filePath("snp_default_off.png");
  const QString p2 = QDir(shot_dir).filePath("snp_day_panel.png");
  const QString p3 = QDir(shot_dir).filePath("snp_dusk_panel.png");
  const QString p4 = QDir(shot_dir).filePath("snp_night_panel.png");

  check(run_viewer(viewer, {chart, "--palette", "Day", "--snapshot", p1}) == 0,
        "capture snp_default_off.png");
  check(run_viewer(viewer, {chart, "--palette", "Day", "--scale-nav-purpose", ini_path, "--snapshot", p2}) == 0,
        "capture snp_day_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Dusk", "--scale-nav-purpose", ini_path, "--snapshot", p3}) == 0,
        "capture snp_dusk_panel.png");
  check(run_viewer(viewer, {chart, "--palette", "Night", "--scale-nav-purpose", ini_path, "--snapshot", p4}) == 0,
        "capture snp_night_panel.png");

  const QImage i1(p1), i2(p2), i3(p3), i4(p4);
  check(!i1.isNull() && i1.width() == 1280 && i1.height() == 800, "snp_default_off 1280x800");
  check(!i2.isNull() && i2.width() == 1280 && i2.height() == 800, "snp_day_panel 1280x800");
  check(!i3.isNull() && i3.width() == 1280 && i3.height() == 800, "snp_dusk_panel 1280x800");
  check(!i4.isNull() && i4.width() == 1280 && i4.height() == 800, "snp_night_panel 1280x800");

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = mean_panel_luma(i2);
  const double dusk_luma = mean_panel_luma(i3);
  const double night_luma = mean_panel_luma(i4);

  std::printf("viewer_scale_nav_purpose metrics: diff12=%d diff23=%d diff34=%d "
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
    std::cerr << "viewer_scale_nav_purpose: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "viewer_scale_nav_purpose: ALL CHECKS PASSED\n";
  return 0;
}
