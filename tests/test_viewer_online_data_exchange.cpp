#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QString>
#include <QTemporaryDir>
#include <QTextStream>

#include <cmath>
#include <cstdio>
#include <cstdlib>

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
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_ODX_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString spec_path = tmp.path() + "/odx_spec.ini";
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[odx]\n"
       << "session_timeout_sec = 300\n\n"
       << "[service.s101_odx]\n"
       << "name = S101_Online_Exchange\n"
       << "version = 1.2.0\n"
       << "status = Released\n"
       << "comm_mode = SessionOriented\n"
       << "service_type = S100_OnlineExchange\n"
       << "operated_datasets = 101AA00DS0008\n"
       << "operates_on = 101AA00DS0009\n\n"
       << "[requirement.r1]\n"
       << "service = s101_odx\n"
       << "name = SessionControl\n"
       << "text = Enforce S-100 Part 14 session lifecycle.\n"
       << "rationale = Authorized maritime data exchange.\n\n"
       << "[interface.rest_v1]\n"
       << "service = s101_odx\n"
       << "technology = Rest\n"
       << "interface_descriptions = https://example.org/s101/openapi.yaml\n"
       << "exchange_pattern = RequestResponse\n"
       << "encoding = JSON\n\n"
       << "[operation.StartSession]\ninterface = rest_v1\n"
       << "[operation.KeepAlive]\ninterface = rest_v1\n"
       << "[operation.GetMetaData]\ninterface = rest_v1\n"
       << "[operation.EndSession]\ninterface = rest_v1\n"
       << "[operation.GetDataset]\ninterface = rest_v1\n\n"
       << "[param.p1]\noperation = GetDataset\nname = datasetId\ndirection = In\nmin_occurs = 1\nmax_occurs = 1\n"
       << "[param.p2]\noperation = GetDataset\nname = payload\ndirection = Return\nmin_occurs = 1\nmax_occurs = 1\nencoding = ISO8211\n\n"
       << "[event.e1]\nservice = s101_odx\ntimestamp_sec = 10\ntype = StartSession\n"
       << "requester_urn = urn:mrn:iho:ship:01\nsession_id = 550e8400-e29b-41d4-a716-446655440001\n"
       << "[event.e2]\nservice = s101_odx\ntimestamp_sec = 40\ntype = KeepAlive\n"
       << "session_id = 550e8400-e29b-41d4-a716-446655440001\n"
       << "[event.e3]\nservice = s101_odx\ntimestamp_sec = 70\ntype = GetMetaData\n"
       << "session_id = 550e8400-e29b-41d4-a716-446655440001\nexchange_set_ref = EXSET-2026-01\n"
       << "[event.e4]\nservice = s101_odx\ntimestamp_sec = 100\ntype = InvokeOperation\n"
       << "session_id = 550e8400-e29b-41d4-a716-446655440001\noperation_name = GetDataset\n"
       << "[event.e5]\nservice = s101_odx\ntimestamp_sec = 140\ntype = EndSession\n"
       << "session_id = 550e8400-e29b-41d4-a716-446655440001\n";
  }

  // CLI error checks -> exit 2
  {
    QString out, err;
    CHECK(run_viewer(viewer, {"--dump-odx"}, &out, &err) == 2);
    CHECK(!err.isEmpty());
    CHECK(run_viewer(viewer, {"--odx-spec", tmp.path() + "/missing.ini", "--dump-odx"}, &out, &err) == 2);
    CHECK(!err.isEmpty());
  }

  // CLI --dump-odx -> exit 0
  {
    QString out, err;
    CHECK(run_viewer(viewer, {"--odx-spec", spec_path, "--dump-odx"}, &out, &err) == 0);
    CHECK(out.contains("verdict=PASS"));
    CHECK(out.contains("ISO8211"));
  }

  // 4-scene screenshots
  const QString p1 = shot_dir + "/odx_default_off.png";
  const QString p2 = shot_dir + "/odx_day_panel.png";
  const QString p3 = shot_dir + "/odx_dusk_panel.png";
  const QString p4 = shot_dir + "/odx_night_panel.png";

  QString out, err;
  CHECK(run_viewer(viewer, {"--palette", "Day", "--snapshot", p1, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Day", "--odx-spec", spec_path, "--snapshot", p2, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Dusk", "--odx-spec", spec_path, "--snapshot", p3, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Night", "--odx-spec", spec_path, "--snapshot", p4, dataset}, &out, &err) == 0);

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

  std::printf("viewer_online_data_exchange metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_online_data_exchange: ALL CHECKS PASSED\n");
  return 0;
}
