#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QString>
#include <QTemporaryDir>
#include <QTextStream>

#include <cstdio>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      return 1;                                                                   \
    }                                                                             \
  } while (0)

namespace {

int count_diff_pixels(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) return -1;
  int diff = 0;
  for (int y = 0; y < a.height(); ++y) {
    for (int x = 0; x < a.width(); ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++diff;
    }
  }
  return diff;
}

double right_panel_mean_luma(const QImage& img) {
  const int x0 = img.width() - 300;
  const int x1 = img.width() - 20;
  const int y0 = 60;
  const int y1 = img.height() - 60;
  double sum = 0.0;
  int count = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const QRgb p = img.pixel(x, y);
      sum += 0.299 * qRed(p) + 0.587 * qGreen(p) + 0.114 * qBlue(p);
      ++count;
    }
  }
  return count > 0 ? sum / count : 0.0;
}

int run_viewer(const QString& viewer, const QStringList& args,
               QString* out_stdout, QString* out_stderr) {
  QProcess proc;
  proc.start(viewer, args);
  if (!proc.waitForStarted(30000)) return -1;
  if (!proc.waitForFinished(60000)) {
    proc.kill();
    return -2;
  }
  if (out_stdout) *out_stdout = QString::fromUtf8(proc.readAllStandardOutput());
  if (out_stderr) *out_stderr = QString::fromUtf8(proc.readAllStandardError());
  return proc.exitCode();
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  CHECK(argc >= 2);
  const QString viewer = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  CHECK(!testdata.isEmpty());
  const QString dataset = testdata + "/s101/101AA00DS0008.000";

  QTemporaryDir tmp;
  CHECK(tmp.isValid());
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_DQ_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString spec_path = tmp.path() + "/dq_spec.ini";
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[record.ds_101]\n"
       << "scope_level = Dataset\n"
       << "lineage_statement = Official HO multibeam survey compilation (S-44 Order 1a).\n\n"
       << "[step.ps1]\n"
       << "record = ds_101\n"
       << "description = Bathymetric validation & CUBE gridding\n"
       << "date_time = 2026-11-15T09:00:00Z\n\n"
       << "[source.s1]\n"
       << "record = ds_101\n"
       << "description = MBES Survey 2026-A\n"
       << "scale_denominator = 25000\n\n"
       << "[element.e_pos]\n"
       << "record = ds_101\n"
       << "type = DQ_AbsoluteExternalPositionalAccuracy\n"
       << "name_of_measure = CE95 Horiz\n"
       << "measure_identification = IHO-POS-01\n"
       << "evaluation_method_type = DirectExternal\n\n"
       << "[result.r_pos_c]\n"
       << "element = e_pos\n"
       << "kind = Conformance\n"
       << "specification = IHO S-44 Ed 6.1\n"
       << "explanation = Meets Order 1a horizontal limit\n"
       << "pass = true\n\n"
       << "[result.r_pos_q]\n"
       << "element = e_pos\n"
       << "kind = Quantitative\n"
       << "value_type = Real\n"
       << "value_unit = m\n"
       << "values = 1.25\n"
       << "error_statistic = CE95\n"
       << "threshold_op = <=\n"
       << "threshold = 2.0\n\n"
       << "[element.e_dom]\n"
       << "record = ds_101\n"
       << "type = DQ_DomainConsistency\n"
       << "name_of_measure = FC Domain\n"
       << "measure_identification = IHO-LC-02\n"
       << "evaluation_method_type = DirectInternal\n\n"
       << "[result.r_dom]\n"
       << "element = e_dom\n"
       << "kind = Conformance\n"
       << "specification = S-101 FC 2.0.0\n"
       << "explanation = All attribute domains valid\n"
       << "pass = true\n\n"
       << "[element.e_tmp]\n"
       << "record = ds_101\n"
       << "type = DQ_TemporalValidity\n"
       << "name_of_measure = Epoch Valid\n"
       << "measure_identification = IHO-TA-01\n"
       << "evaluation_method_type = DirectInternal\n\n"
       << "[result.r_tmp]\n"
       << "element = e_tmp\n"
       << "kind = Conformance\n"
       << "specification = S-101 Ed 2.0.0\n"
       << "explanation = Survey epoch within validity window\n"
       << "pass = true\n";
  }

  // CLI error checks -> exit 2
  {
    QString out, err;
    CHECK(run_viewer(viewer, {"--dump-dq"}, &out, &err) == 2);
    CHECK(!err.isEmpty());
    CHECK(run_viewer(viewer, {"--dq-spec", tmp.path() + "/missing.ini", "--dump-dq"}, &out, &err) == 2);
    CHECK(!err.isEmpty());
  }

  // CLI --dump-dq -> exit 0
  {
    QString out, err;
    CHECK(run_viewer(viewer, {"--dq-spec", spec_path, "--dump-dq"}, &out, &err) == 0);
    CHECK(out.contains("verdict=CONFORMANT"));
    CHECK(out.contains("CE95 Horiz"));
  }

  // 4-scene screenshots
  const QString p1 = shot_dir + "/dq_default_off.png";
  const QString p2 = shot_dir + "/dq_day_panel.png";
  const QString p3 = shot_dir + "/dq_dusk_panel.png";
  const QString p4 = shot_dir + "/dq_night_panel.png";

  QString out, err;
  CHECK(run_viewer(viewer, {"--palette", "Day", "--snapshot", p1, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Day", "--dq-spec", spec_path, "--snapshot", p2, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Dusk", "--dq-spec", spec_path, "--snapshot", p3, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Night", "--dq-spec", spec_path, "--snapshot", p4, dataset}, &out, &err) == 0);

  const QImage i1(p1), i2(p2), i3(p3), i4(p4);
  CHECK(!i1.isNull() && i1.width() == 1280 && i1.height() == 800);
  CHECK(!i2.isNull() && i2.width() == 1280 && i2.height() == 800);
  CHECK(!i3.isNull() && i3.width() == 1280 && i3.height() == 800);
  CHECK(!i4.isNull() && i4.width() == 1280 && i4.height() == 800);

  const int diff12 = count_diff_pixels(i1, i2);
  const int diff23 = count_diff_pixels(i2, i3);
  const int diff34 = count_diff_pixels(i3, i4);
  const double day_luma = right_panel_mean_luma(i2);
  const double dusk_luma = right_panel_mean_luma(i3);
  const double night_luma = right_panel_mean_luma(i4);

  std::printf("viewer_data_quality metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_data_quality: ALL CHECKS PASSED\n");
  return 0;
}
