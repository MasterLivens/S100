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
  const QString ini_path = tmp.path() + "/sample_re.ini";
  {
    QFile f(ini_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[register]\n"
       << "name=IHO GI Concept Register\n"
       << "kind=Concept\n"
       << "language=eng\n"
       << "content_summary=S-100 Part 2 Concept Register\n"
       << "uri=https://registry.iho.int/concept\n"
       << "date_of_last_change=2024-06-30\n"
       << "periodic_report_months=14\n"
       << "[submitting_org.IHO]\n"
       << "name=IHO S-100WG\n"
       << "representative_name=Chair\n"
       << "representative_contact=chair@iho.int\n"
       << "qualified=true\n"
       << "[item.101]\n"
       << "name=Depth Area\n"
       << "definition=Water area within a defined depth range\n"
       << "item_status=valid\n"
       << "camel_case=depthArea\n"
       << "is_concept=true\n"
       << "[management.101.1]\n"
       << "proposal_type=addition\n"
       << "submitting_organisation=IHO\n"
       << "proposed_change=Add Depth Area\n"
       << "justification=Core ENC concept\n"
       << "date_proposed=2024-01-10\n"
       << "date_amended=2024-01-20\n"
       << "date_accepted=2024-02-01\n"
       << "proposal_status=accepted\n"
       << "coordination_days=10\n"
       << "[item.102]\n"
       << "name=Depth Contour\n"
       << "definition=Line joining equal depths\n"
       << "item_status=clarified\n"
       << "camel_case=depthContour\n"
       << "is_concept=true\n"
       << "[management.102.1]\n"
       << "proposal_type=clarification\n"
       << "submitting_organisation=IHO\n"
       << "proposed_change=Clarify wording\n"
       << "justification=Editorial\n"
       << "date_proposed=2024-03-01\n"
       << "date_amended=2024-03-05\n"
       << "date_accepted=2024-03-10\n"
       << "proposal_status=accepted\n"
       << "modified_fields=definition,remarks\n";
  }

  // 1. CLI --dump-register
  {
    const auto r = run_viewer(viewer, {"--register-spec", ini_path, "--dump-register"});
    CHECK(r.exit_code == 0);
    CHECK(r.out.contains("verdict=Warning"));
    CHECK(r.out.contains("register_kind=Concept"));
    CHECK(r.out.contains("PeriodicReportIntervalExceeded"));
  }

  // 2. CLI error exits == 2
  {
    const auto r1 = run_viewer(viewer, {"--register-spec", tmp.path() + "/missing.ini"});
    CHECK(r1.exit_code == 2);
    CHECK(!r1.err.isEmpty());
    const auto r2 = run_viewer(viewer, {"--dump-register"});
    CHECK(r2.exit_code == 2);
    CHECK(!r2.err.isEmpty());
  }

  // 3. 4 scenarios: default_off, day, dusk, night
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_REGISTER_OUT_DIR");
  const QString out_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  CHECK(QDir().mkpath(out_dir));

  const QString p_off = out_dir + "/re_default_off.png";
  const QString p_day = out_dir + "/re_day_panel.png";
  const QString p_dusk = out_dir + "/re_dusk_panel.png";
  const QString p_night = out_dir + "/re_night_panel.png";

  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--snapshot", p_off}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--register-spec", ini_path, "--snapshot", p_day}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Dusk", "--register-spec", ini_path, "--snapshot", p_dusk}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Night", "--register-spec", ini_path, "--snapshot", p_night}).exit_code == 0);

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

  std::printf("viewer_register_management metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_register_management: ALL CHECKS PASSED\n");
  return 0;
}
