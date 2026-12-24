#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": " \
                << #cond << "\n";                                            \
      std::exit(1);                                                          \
    }                                                                        \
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

  const QString spec_path = tmp.filePath("langpack_demo.ini");
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[request]\n"
       << "requested_language = fra\n"
       << "fallback_language = eng\n"
       << "\n"
       << "[resource.S101_FC]\n"
       << "source_language = eng\n"
       << "\n"
       << "[node.n1]\n"
       << "resource = S101_FC\n"
       << "path = /fc/ver\n"
       << "text = 2.0.0\n"
       << "\n"
       << "[node.n2]\n"
       << "resource = S101_FC\n"
       << "path = /fc/DepthArea\n"
       << "text = Depth Area\n"
       << "\n"
       << "[node.n3]\n"
       << "resource = S101_FC\n"
       << "path = /fc/Wreck\n"
       << "text = Wreck\n"
       << "\n"
       << "[node.n4]\n"
       << "resource = S101_FC\n"
       << "path = /fc/Beacon\n"
       << "text = Beacon\n"
       << "\n"
       << "[package.LP_FRA]\n"
       << "language = fra\n"
       << "issue_date = 2026-12-24\n"
       << "party = SHOM|originator\n"
       << "\n"
       << "[source_file.sf1]\n"
       << "package = LP_FRA\n"
       << "resource_id = S101_FC\n"
       << "\n"
       << "[ident.id1]\n"
       << "source_file = sf1\n"
       << "path = /fc/ver\n"
       << "expected_value = 2.0.0\n"
       << "\n"
       << "[item.i1]\n"
       << "source_file = sf1\n"
       << "path = /fc/DepthArea\n"
       << "original = Depth Area\n"
       << "status = translated\n"
       << "translation = Zone Prof.\n"
       << "\n"
       << "[item.i2]\n"
       << "source_file = sf1\n"
       << "path = /fc/Wreck\n"
       << "original = Wreck\n"
       << "status = translated\n"
       << "translation = Epave\n"
       << "\n"
       << "[item.i3]\n"
       << "source_file = sf1\n"
       << "path = /fc/Beacon\n"
       << "original = Old Beacon\n"
       << "status = translated\n"
       << "translation = Balise\n";
  }

  // 1) CLI --dump-langpack success (exit 0).
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe,
                              {QStringLiteral("--langpack-spec"), spec_path,
                               QStringLiteral("--dump-langpack")},
                              &out, &err);
    CHECK(rc == 0);
    const QString txt = QString::fromUtf8(out);
    CHECK(txt.contains("IHO S-100 LANGUAGE PACKS REPORT"));
    CHECK(txt.contains("requested_language=fra"));
    CHECK(txt.contains("verdict=PARTIAL_FALLBACK"));
    CHECK(txt.contains("Epave"));
  }

  // 2) CLI --dump-langpack without spec -> exit 2 + stderr.
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe, {QStringLiteral("--dump-langpack")}, &out, &err);
    CHECK(rc == 2);
    CHECK(!err.trimmed().isEmpty());
  }

  // 3) CLI --langpack-spec missing file -> exit 2 + stderr.
  {
    QByteArray out, err;
    const int rc = run_viewer(viewer_exe,
                              {QStringLiteral("--langpack-spec"), tmp.filePath("missing_lp.ini")},
                              &out, &err);
    CHECK(rc == 2);
    CHECK(!err.trimmed().isEmpty());
  }

  // 4) 4-scenario 1280x800 screenshot gate.
  const QByteArray out_dir_env = qgetenv("S100_VIEWER_LANGPACK_OUT_DIR");
  QString out_dir = out_dir_env.isEmpty() ? tmp.path() : QString::fromLocal8Bit(out_dir_env);
  if (!out_dir_env.isEmpty()) {
    CHECK(QDir().mkpath(out_dir));
  }

  const QString p_off = QDir(out_dir).filePath("lp_default_off.png");
  const QString p_day = QDir(out_dir).filePath("lp_day_panel.png");
  const QString p_dusk = QDir(out_dir).filePath("lp_dusk_panel.png");
  const QString p_night = QDir(out_dir).filePath("lp_night_panel.png");

  {
    QByteArray out, err;
    CHECK(run_viewer(viewer_exe,
                     {cell_path, QStringLiteral("--palette"), QStringLiteral("Day"),
                      QStringLiteral("--snapshot"), p_off},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, QStringLiteral("--palette"), QStringLiteral("Day"),
                      QStringLiteral("--langpack-spec"), spec_path,
                      QStringLiteral("--snapshot"), p_day},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, QStringLiteral("--palette"), QStringLiteral("Dusk"),
                      QStringLiteral("--langpack-spec"), spec_path,
                      QStringLiteral("--snapshot"), p_dusk},
                     &out, &err) == 0);
    CHECK(run_viewer(viewer_exe,
                     {cell_path, QStringLiteral("--palette"), QStringLiteral("Night"),
                      QStringLiteral("--langpack-spec"), spec_path,
                      QStringLiteral("--snapshot"), p_night},
                     &out, &err) == 0);
  }

  QImage img_off(p_off);
  QImage img_day(p_day);
  QImage img_dusk(p_dusk);
  QImage img_night(p_night);
  CHECK(!img_off.isNull() && img_off.width() == 1280 && img_off.height() == 800);
  CHECK(!img_day.isNull() && img_day.width() == 1280 && img_day.height() == 800);
  CHECK(!img_dusk.isNull() && img_dusk.width() == 1280 && img_dusk.height() == 800);
  CHECK(!img_night.isNull() && img_night.width() == 1280 && img_night.height() == 800);

  img_off = img_off.convertToFormat(QImage::Format_ARGB32);
  img_day = img_day.convertToFormat(QImage::Format_ARGB32);
  img_dusk = img_dusk.convertToFormat(QImage::Format_ARGB32);
  img_night = img_night.convertToFormat(QImage::Format_ARGB32);

  const long long diff12 = count_diff_pixels(img_off, img_day);
  const long long diff23 = count_diff_pixels(img_day, img_dusk);
  const long long diff34 = count_diff_pixels(img_dusk, img_night);
  const double day_panel_luma = mean_panel_luma(img_day);
  const double dusk_panel_luma = mean_panel_luma(img_dusk);
  const double night_panel_luma = mean_panel_luma(img_night);

  std::cout << "viewer_language_packs metrics:"
            << " diff12=" << diff12
            << " diff23=" << diff23
            << " diff34=" << diff34
            << " day_panel_luma=" << day_panel_luma
            << " dusk_panel_luma=" << dusk_panel_luma
            << " night_panel_luma=" << night_panel_luma << "\n";

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_panel_luma < day_panel_luma - 20.0);
  CHECK(night_panel_luma < dusk_panel_luma);
  CHECK(night_panel_luma < 60.0);

  std::cout << "viewer_language_packs: ALL CHECKS PASSED\n";
  return 0;
}
