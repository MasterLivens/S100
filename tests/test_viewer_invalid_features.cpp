#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextStream>

#include <cstdio>
#include <cstdlib>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

int count_diff_pixels(const QImage& a, const QImage& b) {
  CHECK(a.size() == b.size());
  int diff = 0;
  for (int y = 0; y < a.height(); ++y) {
    const QRgb* pa = reinterpret_cast<const QRgb*>(a.constScanLine(y));
    const QRgb* pb = reinterpret_cast<const QRgb*>(b.constScanLine(y));
    for (int x = 0; x < a.width(); ++x) {
      if (pa[x] != pb[x]) ++diff;
    }
  }
  return diff;
}

double panel_mean_luma(const QImage& img) {
  const int x0 = img.width() - 310;
  const int x1 = img.width() - 10;
  const int y0 = 50;
  const int y1 = img.height() - 50;
  double sum = 0.0;
  int cnt = 0;
  for (int y = y0; y < y1; ++y) {
    const QRgb* p = reinterpret_cast<const QRgb*>(img.constScanLine(y));
    for (int x = x0; x < x1; ++x) {
      sum += 0.2126 * qRed(p[x]) + 0.7152 * qGreen(p[x]) + 0.0722 * qBlue(p[x]);
      ++cnt;
    }
  }
  return cnt > 0 ? (sum / cnt) : 0.0;
}

struct RunRes {
  int exit_code{-1};
  QString out;
  QString err;
};

RunRes run_viewer(const QString& viewer, const QStringList& args) {
  QProcess p;
  p.start(viewer, args);
  CHECK(p.waitForStarted(15000));
  CHECK(p.waitForFinished(60000));
  return {p.exitCode(), QString::fromUtf8(p.readAllStandardOutput()),
          QString::fromUtf8(p.readAllStandardError())};
}

} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  CHECK(argc >= 2);
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  CHECK(!testdata.isEmpty());
  const QString cell = testdata + "/s101/101AA00DS0008.000";
  CHECK(QFile::exists(cell));

  QTemporaryDir tmp;
  CHECK(tmp.isValid());
  const QString ini_path = tmp.path() + "/sample_if.ini";
  {
    QFile f(ini_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[dataset]\n"
       << "name=S-164 §3.2 Sample Suite\n"
       << "[schema]\n"
       << "feature_code=Beacon\n"
       << "known_attributes=beaconShape,colour\n"
       << "mandatory_attributes=beaconShape\n"
       << "[schema]\n"
       << "feature_code=Wreck\n"
       << "known_attributes=categoryOfWreck\n"
       << "mandatory_attributes=categoryOfWreck\n"
       << "[feature]\n"
       << "id=PickA\n"
       << "feature_code=UnknownClass\n"
       << "geometry=Point\n"
       << "lat=-32.53\n"
       << "lon=61.16\n"
       << "selected=true\n"
       << "attr=Orientation|125\n"
       << "[feature]\n"
       << "id=PickC\n"
       << "feature_code=Wreck\n"
       << "geometry=Point\n"
       << "lat=-32.54\n"
       << "lon=61.17\n"
       << "selected=true\n"
       << "attr=categoryOfWreck|2\n"
       << "attr=extraTag|kept\n"
       << "[feature]\n"
       << "id=PickD\n"
       << "feature_code=Beacon\n"
       << "geometry=Point\n"
       << "lat=-32.55\n"
       << "lon=61.18\n"
       << "selected=true\n"
       << "attr=colour|3\n"
       << "attr=beaconShape|<NO_VALUE>\n";
  }

  // 1. --dump-invalid-features default built-in suite
  {
    const auto r = run_viewer(viewer, {"--dump-invalid-features"});
    CHECK(r.exit_code == 0);
    CHECK(r.out.contains("verdict=Warning"));
    CHECK(r.out.contains("InvalidFeaturesA_Pt"));
    CHECK(r.out.contains("InvalidFeaturesPickD"));
    CHECK(r.out.contains("SY(QUESMRK1)"));
  }

  // 2. --invalid-features <ini> --dump-invalid-features
  {
    const auto r = run_viewer(viewer, {"--invalid-features", ini_path, "--dump-invalid-features"});
    CHECK(r.exit_code == 0);
    CHECK(r.out.contains("S-164 §3.2 Sample Suite"));
    CHECK(r.out.contains("verdict=Warning"));
  }

  // 3. Invalid / missing file returns exit code 2
  {
    const auto r = run_viewer(viewer, {"--invalid-features", tmp.path() + "/missing.ini",
                                       "--dump-invalid-features"});
    CHECK(r.exit_code == 2);
  }

  // 4. 4-scenario 1280x800 offscreen screenshot gate
  QString out_dir = qEnvironmentVariable("S100_VIEWER_INVALID_FEATURES_OUT_DIR");
  if (out_dir.isEmpty()) {
    out_dir = tmp.path();
  } else {
    QDir().mkpath(out_dir);
  }

  const QString p1 = out_dir + "/if_default_off.png";
  const QString p2 = out_dir + "/if_day_panel.png";
  const QString p3 = out_dir + "/if_dusk_panel.png";
  const QString p4 = out_dir + "/if_night_panel.png";

  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--snapshot", p1}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--invalid-features", ini_path,
                            "--snapshot", p2}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Dusk", "--invalid-features", ini_path,
                            "--snapshot", p3}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Night", "--invalid-features", ini_path,
                            "--snapshot", p4}).exit_code == 0);

  const QImage i1(p1), i2(p2), i3(p3), i4(p4);
  CHECK(!i1.isNull() && !i2.isNull() && !i3.isNull() && !i4.isNull());
  CHECK(i1.width() == 1280 && i1.height() == 800);
  CHECK(i2.width() == 1280 && i2.height() == 800);
  CHECK(i3.width() == 1280 && i3.height() == 800);
  CHECK(i4.width() == 1280 && i4.height() == 800);

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = panel_mean_luma(i2);
  const double dusk_luma = panel_mean_luma(i3);
  const double night_luma = panel_mean_luma(i4);

  std::printf(
      "viewer_invalid_features metrics: diff12=%d diff23=%d diff34=%d "
      "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
      diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 5000);
  CHECK(diff23 > 5000);
  CHECK(diff34 > 5000);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_invalid_features: ALL CHECKS PASSED\n");
  return 0;
}
