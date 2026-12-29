#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>

#include <cstdio>
#include <cstdlib>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      std::exit(1);                                                               \
    }                                                                             \
  } while (0)

namespace {

int count_diff_pixels(const QImage& a, const QImage& b) {
  CHECK(a.size() == b.size());
  int diff = 0;
  for (int y = 0; y < a.height(); ++y) {
    const QRgb* la = reinterpret_cast<const QRgb*>(a.constScanLine(y));
    const QRgb* lb = reinterpret_cast<const QRgb*>(b.constScanLine(y));
    for (int x = 0; x < a.width(); ++x) {
      if (la[x] != lb[x]) ++diff;
    }
  }
  return diff;
}

double right_panel_luma(const QImage& img) {
  const int x0 = img.width() - 300;
  const int x1 = img.width() - 10;
  const int y0 = 60;
  const int y1 = img.height() - 40;
  double sum = 0.0;
  int cnt = 0;
  for (int y = y0; y < y1; ++y) {
    const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
    for (int x = x0; x < x1; ++x) {
      const QRgb px = line[x];
      sum += 0.299 * qRed(px) + 0.587 * qGreen(px) + 0.114 * qBlue(px);
      ++cnt;
    }
  }
  return cnt > 0 ? sum / static_cast<double>(cnt) : 0.0;
}

int run_viewer(const QString& viewer, const QStringList& args,
               QByteArray* out = nullptr, QByteArray* err = nullptr) {
  QProcess p;
  p.start(viewer, args);
  CHECK(p.waitForStarted(15000));
  CHECK(p.waitForFinished(60000));
  if (out) *out = p.readAllStandardOutput();
  if (err) *err = p.readAllStandardError();
  return p.exitCode();
}

} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  CHECK(argc >= 2);
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  CHECK(!testdata.isEmpty());
  const QString dataset = testdata + "/s101/101AA00DS0008.000";
  CHECK(QFile::exists(dataset));

  QTemporaryDir tmp;
  CHECK(tmp.isValid());
  const QString ini_path = tmp.path() + "/sample_part1_csl.ini";
  {
    QFile f(ini_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream ts(&f);
    ts << R"INI(
[schema]
package_name = S100_CSL_Part1
version = 5.2.0

[sample.DATE_LEAP]
type = Date
literal = 2024-02-29

[sample.SF_CABLES]
type = SupportFileUri
literal = file:/CABLES01.TXT

[range.DEPTH_0_20]
closure = closedInterval
lower = 0.0
upper = 20.0

[measure.LEN_M]
kind = Length
value = 18.5
uom_name = metre
uom_symbol = m

[period.SEASON]
closure = closedInterval
begin_date = ----0401
end_date = ----1031

[class.AtonBase]
stereotype = Type
has_operations = true

[attribute.AtonBase.beaconName]
type = CharacterString
visibility = public
multiplicity = 1..1

[class.ColorEnum]
stereotype = Enumeration
literals = day, dusk, night

[association.AtonComp]
kind = composition
has_direction = true
ends = AtonBase:owner:0..1:container; AtonBase:part:0..*
)INI";
  }

  // 1) --dump-conceptual-schema returns 0
  QByteArray dump_out, dump_err;
  const int rc_dump = run_viewer(
      viewer, {dataset, "--conceptual-schema", ini_path, "--dump-conceptual-schema"},
      &dump_out, &dump_err);
  CHECK(rc_dump == 0);
  CHECK(dump_out.contains("S-100 Part 1 Conceptual Schema Language (CSL) Audit"));
  CHECK(dump_out.contains("Verdict: WARNING"));
  CHECK(dump_out.contains("ClassHasOperations"));

  // 2) Missing / invalid --conceptual-schema and bare --dump-conceptual-schema exit 2
  QByteArray bad_err;
  CHECK(run_viewer(viewer, {dataset, "--conceptual-schema", tmp.path() + "/missing.ini"},
                   nullptr, &bad_err) == 2);
  CHECK(!bad_err.isEmpty());
  bad_err.clear();
  CHECK(run_viewer(viewer, {dataset, "--dump-conceptual-schema"}, nullptr, &bad_err) == 2);
  CHECK(!bad_err.isEmpty());

  // 3) 4 screenshots (1280x800)
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_CONCEPTUAL_SCHEMA_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  if (!out_dir_env.isEmpty()) QDir().mkpath(out_dir_env);

  const QString p1 = shot_dir + "/csl_default_off.png";
  const QString p2 = shot_dir + "/csl_day_panel.png";
  const QString p3 = shot_dir + "/csl_dusk_panel.png";
  const QString p4 = shot_dir + "/csl_night_panel.png";

  CHECK(run_viewer(viewer, {dataset, "--palette", "Day", "--snapshot", p1}) == 0);
  CHECK(run_viewer(viewer, {dataset, "--palette", "Day", "--conceptual-schema", ini_path, "--snapshot", p2}) == 0);
  CHECK(run_viewer(viewer, {dataset, "--palette", "Dusk", "--conceptual-schema", ini_path, "--snapshot", p3}) == 0);
  CHECK(run_viewer(viewer, {dataset, "--palette", "Night", "--conceptual-schema", ini_path, "--snapshot", p4}) == 0);

  QImage i1(p1), i2(p2), i3(p3), i4(p4);
  CHECK(!i1.isNull() && !i2.isNull() && !i3.isNull() && !i4.isNull());
  CHECK(i1.width() == 1280 && i1.height() == 800);
  CHECK(i2.width() == 1280 && i2.height() == 800);
  CHECK(i3.width() == 1280 && i3.height() == 800);
  CHECK(i4.width() == 1280 && i4.height() == 800);

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = right_panel_luma(i2);
  const double dusk_luma = right_panel_luma(i3);
  const double night_luma = right_panel_luma(i4);

  std::printf("viewer_conceptual_schema metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_conceptual_schema: ALL CHECKS PASSED\n");
  return 0;
}
