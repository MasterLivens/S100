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
  const QString ini_path = tmp.path() + "/sample_cd.ini";
  {
    QFile f(ini_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[register]\n"
       << "name=IHO GI Concept & DD\n"
       << "version=5.2.0\n"
       << "[concept.1]\n"
       << "name=Depth Area\n"
       << "definition=Water area within depth range\n"
       << "camel_case=depthArea\n"
       << "[concept.2]\n"
       << "name=Depth Value\n"
       << "definition=Vertical depth in metres\n"
       << "camel_case=depthValue\n"
       << "[concept.3]\n"
       << "name=Colour\n"
       << "definition=Visual colour enumeration\n"
       << "camel_case=colour\n"
       << "[concept.4]\n"
       << "name=Depth Group\n"
       << "definition=Grouped depth value\n"
       << "camel_case=depthGroup\n"
       << "[feature.DepthArea]\n"
       << "name=Depth Area\n"
       << "definition=Water area\n"
       << "feature_use_type=geographic\n"
       << "concept_reference=1\n"
       << "[simple_attribute.depthValue]\n"
       << "name=Depth Value\n"
       << "definition=Depth\n"
       << "concept_reference=2\n"
       << "value_type=real\n"
       << "quantity_spec=length\n"
       << "range_lower=0.0\n"
       << "range_upper=12000.0\n"
       << "precision=2\n"
       << "[simple_attribute.colour]\n"
       << "name=Colour\n"
       << "definition=Colour enum\n"
       << "concept_reference=3\n"
       << "value_type=enumeration\n"
       << "[complex_attribute.depthGroup]\n"
       << "name=Depth Group\n"
       << "definition=Complex depth\n"
       << "concept_reference=4\n"
       << "sub_attributes=depthValue:1..1\n";
  }

  // 1. CLI --dump-concept-dd
  {
    const auto r = run_viewer(viewer, {"--concept-dd", ini_path, "--dump-concept-dd"});
    CHECK(r.exit_code == 0);
    CHECK(r.out.contains("verdict=Warning"));
    CHECK(r.out.contains("concepts=4"));
    CHECK(r.out.contains("EmptyEnumerationDomain"));
  }

  // 2. CLI error exits == 2
  {
    const auto r1 = run_viewer(viewer, {"--concept-dd", tmp.path() + "/missing.ini"});
    CHECK(r1.exit_code == 2);
    CHECK(!r1.err.isEmpty());
    const auto r2 = run_viewer(viewer, {"--dump-concept-dd"});
    CHECK(r2.exit_code == 2);
    CHECK(!r2.err.isEmpty());
  }

  // 3. 4 scenarios: default_off, day, dusk, night
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_CONCEPT_DD_OUT_DIR");
  const QString out_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  CHECK(QDir().mkpath(out_dir));

  const QString p_off = out_dir + "/cd_default_off.png";
  const QString p_day = out_dir + "/cd_day_panel.png";
  const QString p_dusk = out_dir + "/cd_dusk_panel.png";
  const QString p_night = out_dir + "/cd_night_panel.png";

  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--snapshot", p_off}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--concept-dd", ini_path, "--snapshot", p_day}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Dusk", "--concept-dd", ini_path, "--snapshot", p_dusk}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Night", "--concept-dd", ini_path, "--snapshot", p_night}).exit_code == 0);

  QImage img_off(p_off), img_day(p_day), img_dusk(p_dusk), img_night(p_night);
  CHECK(!img_off.isNull() && img_off.width() == 1280 && img_off.height() == 800);
  CHECK(!img_day.isNull() && img_day.width() == 1280 && img_day.height() == 800);
  CHECK(!img_dusk.isNull() && img_dusk.width() == 1280 && img_dusk.height() == 800);
  CHECK(!img_night.isNull() && img_night.width() == 1280 && img_night.height() == 800);

  const int diff12 = count_diff_pixels(img_off, img_day);
  const int diff23 = count_diff_pixels(img_day, img_dusk);
  const int diff34 = count_diff_pixels(img_dusk, img_night);
  const double day_luma = panel_mean_luma(img_day);
  const double dusk_luma = panel_mean_luma(img_dusk);
  const double night_luma = panel_mean_luma(img_night);

  std::printf("viewer_concept_data_dictionary metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_concept_data_dictionary: ALL CHECKS PASSED\n");
  return 0;
}
