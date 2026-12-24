#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": "     \
                << #cond << "\n";                                                \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

int run_viewer(const QString& viewer_exe,
               const QStringList& args,
               QByteArray* out_stdout,
               QByteArray* out_stderr) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  env.insert("QT_OPENGL", "software");
  proc.setProcessEnvironment(env);
  proc.start(viewer_exe, args);
  CHECK(proc.waitForStarted(15000));
  CHECK(proc.waitForFinished(60000));
  if (out_stdout) *out_stdout = proc.readAllStandardOutput();
  if (out_stderr) *out_stderr = proc.readAllStandardError();
  return proc.exitCode();
}

long long count_diff_pixels(const QImage& a, const QImage& b) {
  CHECK(a.size() == b.size());
  long long diff = 0;
  for (int y = 0; y < a.height(); ++y) {
    const QRgb* pa = reinterpret_cast<const QRgb*>(a.constScanLine(y));
    const QRgb* pb = reinterpret_cast<const QRgb*>(b.constScanLine(y));
    for (int x = 0; x < a.width(); ++x) {
      if (pa[x] != pb[x]) ++diff;
    }
  }
  return diff;
}

double mean_panel_luma(const QImage& img) {
  const int x0 = std::max(0, img.width() - 310);
  const int x1 = std::max(x0 + 1, img.width() - 10);
  const int y0 = 40;
  const int y1 = std::max(y0 + 1, img.height() - 30);
  double sum = 0.0;
  long long count = 0;
  for (int y = y0; y < y1; ++y) {
    const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
    for (int x = x0; x < x1; ++x) {
      const double r = qRed(row[x]);
      const double g = qGreen(row[x]);
      const double b = qBlue(row[x]);
      sum += 0.2126 * r + 0.7152 * g + 0.0722 * b;
      ++count;
    }
  }
  return count > 0 ? sum / static_cast<double>(count) : 0.0;
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  CHECK(argc >= 2);
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);

  const QByteArray testdata_env = qgetenv("S100_TESTDATA");
  const QString testdata = testdata_env.isEmpty() ? QStringLiteral("testdata")
                                                  : QString::fromLocal8Bit(testdata_env);
  const QString cell_path = QDir(testdata).filePath("s101/101AA00DS0008.000");
  CHECK(QFile::exists(cell_path));

  QTemporaryDir tmp;
  CHECK(tmp.isValid());

  const QString spec_path = tmp.filePath("manual_updates_demo.ini");
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[meta]\n"
       << "safety_contour_m = 10.0\n"
       << "voyage_id = VOY_SG_2026\n"
       << "\n"
       << "[update]\n"
       << "id = MU-01\n"
       << "action = add\n"
       << "geometry = point\n"
       << "symbol = Wreck\n"
       << "source = NAVTEX A42\n"
       << "entered_by = 2/O\n"
       << "entered_utc = 2026-12-24T01:00:00Z\n"
       << "depth_value_m = 7.5\n"
       << "point_count = 1\n"
       << "\n"
       << "[update]\n"
       << "id = MU-02\n"
       << "action = add\n"
       << "geometry = curve\n"
       << "symbol = Danger\n"
       << "source = NtM 18/26\n"
       << "entered_by = 2/O\n"
       << "entered_utc = 2026-12-24T01:10:00Z\n"
       << "point_count = 3\n"
       << "\n"
       << "[update]\n"
       << "id = MU-03\n"
       << "action = add\n"
       << "geometry = surface\n"
       << "symbol = Restricted Area\n"
       << "source = Local NtM\n"
       << "entered_by = C/O\n"
       << "entered_utc = 2026-12-24T01:20:00Z\n"
       << "information_text = Dredging works\n"
       << "point_count = 4\n"
       << "\n"
       << "[update]\n"
       << "id = MU-04\n"
       << "action = delete\n"
       << "geometry = point\n"
       << "symbol = Buoy\n"
       << "target_feature_id = ENC_BUOY_07\n"
       << "source = NtM 19/26\n"
       << "entered_by = 2/O\n"
       << "entered_utc = 2026-12-24T01:30:00Z\n"
       << "point_count = 1\n"
       << "\n"
       << "[update]\n"
       << "id = MU-05\n"
       << "action = add\n"
       << "geometry = point\n"
       << "symbol = Depth\n"
       << "source = Old NtM\n"
       << "entered_by = 3/O\n"
       << "entered_utc = 2026-12-20T00:00:00Z\n"
       << "depth_value_m = 6.0\n"
       << "point_count = 1\n"
       << "archived = true\n";
  }

  // 1) CLI --dump-manual-updates success (exit 0).
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe,
                              {"--manual-updates-spec", spec_path, "--dump-manual-updates"},
                              &out, &err);
    CHECK(rc == 0);
    const std::string text = out.toStdString();
    CHECK(text.find("VOY_SG_2026") != std::string::npos);
    CHECK(text.find("ALARM") != std::string::npos);
    CHECK(text.find("WARNING") != std::string::npos);
    CHECK(text.find("INDICATION") != std::string::npos);
    CHECK(text.find("ARCHIVED") != std::string::npos);
  }

  // 2) CLI error cases (exit 2 + stderr).
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe, {"--dump-manual-updates"}, &out, &err);
    CHECK(rc == 2);
    CHECK(!err.isEmpty());
  }
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe,
                              {"--manual-updates-spec", tmp.filePath("missing.ini"),
                               "--dump-manual-updates"},
                              &out, &err);
    CHECK(rc == 2);
    CHECK(!err.isEmpty());
  }

  // 3) 4-scenario 1280x800 screenshot gate.
  QString out_dir = tmp.path();
  const QByteArray env_dir = qgetenv("S100_VIEWER_MANUAL_UPDATES_OUT_DIR");
  if (!env_dir.isEmpty()) {
    out_dir = QString::fromLocal8Bit(env_dir);
    QDir().mkpath(out_dir);
  }

  const QString shot_off = QDir(out_dir).filePath("mu_default_off.png");
  const QString shot_day = QDir(out_dir).filePath("mu_day_panel.png");
  const QString shot_dusk = QDir(out_dir).filePath("mu_dusk_panel.png");
  const QString shot_night = QDir(out_dir).filePath("mu_night_panel.png");

  {
    QByteArray out, err;
    CHECK(run_viewer(viewer_exe,
                     {cell_path, "--palette", "Day", "--snapshot", shot_off},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, "--palette", "Day", "--manual-updates-spec", spec_path,
                      "--snapshot", shot_day},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, "--palette", "Dusk", "--manual-updates-spec", spec_path,
                      "--snapshot", shot_dusk},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, "--palette", "Night", "--manual-updates-spec", spec_path,
                      "--snapshot", shot_night},
                     &out, &err) == 0);
  }

  QImage img_off(shot_off);
  QImage img_day(shot_day);
  QImage img_dusk(shot_dusk);
  QImage img_night(shot_night);
  CHECK(!img_off.isNull() && img_off.width() == 1280 && img_off.height() == 800);
  CHECK(!img_day.isNull() && img_day.width() == 1280 && img_day.height() == 800);
  CHECK(!img_dusk.isNull() && img_dusk.width() == 1280 && img_dusk.height() == 800);
  CHECK(!img_night.isNull() && img_night.width() == 1280 && img_night.height() == 800);

  const long long diff12 = count_diff_pixels(img_off, img_day);
  const long long diff23 = count_diff_pixels(img_day, img_dusk);
  const long long diff34 = count_diff_pixels(img_dusk, img_night);
  const double day_luma = mean_panel_luma(img_day);
  const double dusk_luma = mean_panel_luma(img_dusk);
  const double night_luma = mean_panel_luma(img_night);

  std::cout << "viewer_manual_updates metrics: diff12=" << diff12
            << " diff23=" << diff23
            << " diff34=" << diff34
            << " day_panel_luma=" << day_luma
            << " dusk_panel_luma=" << dusk_luma
            << " night_panel_luma=" << night_luma << "\n";

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::cout << "viewer_manual_updates: ALL CHECKS PASSED\n";
  return 0;
}
