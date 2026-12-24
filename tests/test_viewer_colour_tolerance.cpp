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

  const QString spec_path = tmp.filePath("colour_tol_demo.ini");
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[meta]\n"
       << "palette = Day\n"
       << "method = integrated\n"
       << "display_id = ECDIS_MAIN_27\n"
       << "white_ref_token = CHWHT\n"
       << "\n"
       << "[sample]\n"
       << "token = CHWHT\n"
       << "defined_x = 0.28\n"
       << "defined_y = 0.31\n"
       << "defined_L = 80.0\n"
       << "measured_x = 0.28\n"
       << "measured_y = 0.31\n"
       << "measured_L = 80.0\n"
       << "\n"
       << "[sample]\n"
       << "token = DEPMD\n"
       << "defined_x = 0.26\n"
       << "defined_y = 0.29\n"
       << "defined_L = 65.0\n"
       << "measured_x = 0.262\n"
       << "measured_y = 0.291\n"
       << "measured_L = 64.0\n"
       << "\n"
       << "[sample]\n"
       << "token = CHRED\n"
       << "defined_x = 0.48\n"
       << "defined_y = 0.30\n"
       << "defined_L = 40.0\n"
       << "measured_x = 0.49\n"
       << "measured_y = 0.30\n"
       << "measured_L = 43.0\n"
       << "\n"
       << "[sample]\n"
       << "token = CHBLK\n"
       << "defined_x = 0.28\n"
       << "defined_y = 0.31\n"
       << "defined_L = 0.0\n"
       << "measured_x = 0.28\n"
       << "measured_y = 0.31\n"
       << "measured_L = 0.35\n"
       << "is_black = true\n";
  }

  // 1) CLI --dump-colour-tolerance success (exit 0).
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe,
                              {"--colour-tolerance-spec", spec_path, "--dump-colour-tolerance"},
                              &out, &err);
    CHECK(rc == 0);
    const std::string text = out.toStdString();
    CHECK(text.find("ECDIS_MAIN_27") != std::string::npos);
    CHECK(text.find("CHWHT") != std::string::npos);
    CHECK(text.find("TABLE_7") != std::string::npos);
    CHECK(text.find("PASS") != std::string::npos);
  }

  // 2) CLI error cases (exit 2 + stderr).
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe, {"--dump-colour-tolerance"}, &out, &err);
    CHECK(rc == 2);
    CHECK(!err.isEmpty());
  }
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe,
                              {"--colour-tolerance-spec", tmp.filePath("missing.ini"),
                               "--dump-colour-tolerance"},
                              &out, &err);
    CHECK(rc == 2);
    CHECK(!err.isEmpty());
  }

  // 3) 4-scenario 1280x800 screenshot gate.
  QString out_dir = tmp.path();
  const QByteArray env_dir = qgetenv("S100_VIEWER_COLOUR_TOLERANCE_OUT_DIR");
  if (!env_dir.isEmpty()) {
    out_dir = QString::fromLocal8Bit(env_dir);
    QDir().mkpath(out_dir);
  }

  const QString shot_off = QDir(out_dir).filePath("ct_default_off.png");
  const QString shot_day = QDir(out_dir).filePath("ct_day_panel.png");
  const QString shot_dusk = QDir(out_dir).filePath("ct_dusk_panel.png");
  const QString shot_night = QDir(out_dir).filePath("ct_night_panel.png");

  {
    QByteArray out, err;
    CHECK(run_viewer(viewer_exe,
                     {cell_path, "--palette", "Day", "--snapshot", shot_off},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, "--palette", "Day", "--colour-tolerance-spec", spec_path,
                      "--snapshot", shot_day},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, "--palette", "Dusk", "--colour-tolerance-spec", spec_path,
                      "--snapshot", shot_dusk},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, "--palette", "Night", "--colour-tolerance-spec", spec_path,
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

  std::cout << "viewer_colour_tolerance metrics: diff12=" << diff12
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

  std::cout << "viewer_colour_tolerance: ALL CHECKS PASSED\n";
  return 0;
}
