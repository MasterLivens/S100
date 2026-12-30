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
  const QString ini_path = tmp.path() + "/sample_hp.ini";
  {
    QFile f(ini_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[profile]\n"
       << "profile_name=ECDIS Harmonised Profile\n"
       << "system_class=ECDIS\n"
       << "operation_mode=RouteMonitoring\n"
       << "layer_set_model=Fixed\n"
       << "width_mm=300.0\n"
       << "height_mm=280.0\n"
       << "r_steps=256\n"
       << "g_steps=256\n"
       << "b_steps=256\n"
       << "blacker_than_black_supported=true\n"
       << "colour_discrimination_verified=true\n"
       << "pick_report_order=S-101,S-102\n"
       << "[product]\n"
       << "product_id=S-101\n"
       << "visible=true\n"
       << "screen_layer_priority=100\n"
       << "uses_scale_min_max=true\n"
       << "scale_min_denominator=50000\n"
       << "scale_max_denominator=5000\n"
       << "symbol_source=IHO_S4\n"
       << "[product]\n"
       << "product_id=S-102\n"
       << "visible=true\n"
       << "screen_layer_priority=80\n"
       << "uses_interop_catalogue=true\n"
       << "symbol_source=IMO_SN243\n"
       << "uses_red_night_symbols=true\n"
       << "red_symbols_have_distinguishing_shape=false\n"
       << "[shared_token]\n"
       << "product_id=S-101\n"
       << "feature_concept=DepthArea\n"
       << "colour_token=DEPVS\n"
       << "[shared_token]\n"
       << "product_id=S-102\n"
       << "feature_concept=DepthArea\n"
       << "colour_token=DEPVS\n"
       << "[significant_feature]\n"
       << "product_id=S-101\n"
       << "feature_name=SafetyContour\n"
       << "enabled=true\n"
       << "obscured=false\n";
  }

  // 1. CLI --dump-harmonised-portrayal
  {
    const auto r = run_viewer(viewer, {"--harmonised-portrayal", ini_path, "--dump-harmonised-portrayal"});
    CHECK(r.exit_code == 0);
    CHECK(r.out.contains("verdict=Warning"));
    CHECK(r.out.contains("system_class=ECDIS"));
    CHECK(r.out.contains("NightRedSymbolAmbiguity"));
  }

  // 2. CLI error exits == 2
  {
    const auto r1 = run_viewer(viewer, {"--harmonised-portrayal", tmp.path() + "/missing.ini"});
    CHECK(r1.exit_code == 2);
    CHECK(!r1.err.isEmpty());
    const auto r2 = run_viewer(viewer, {"--dump-harmonised-portrayal"});
    CHECK(r2.exit_code == 2);
    CHECK(!r2.err.isEmpty());
  }

  // 3. 4 scenarios: default_off, day, dusk, night
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_HARMONISED_PORTRAYAL_OUT_DIR");
  const QString out_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  CHECK(QDir().mkpath(out_dir));

  const QString p_off = out_dir + "/hp_default_off.png";
  const QString p_day = out_dir + "/hp_day_panel.png";
  const QString p_dusk = out_dir + "/hp_dusk_panel.png";
  const QString p_night = out_dir + "/hp_night_panel.png";

  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--snapshot", p_off}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--harmonised-portrayal", ini_path, "--snapshot", p_day}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Dusk", "--harmonised-portrayal", ini_path, "--snapshot", p_dusk}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Night", "--harmonised-portrayal", ini_path, "--snapshot", p_night}).exit_code == 0);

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

  std::printf("viewer_harmonised_portrayal metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 5000);
  CHECK(diff23 > 5000);
  CHECK(diff34 > 5000);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_harmonised_portrayal: ALL CHECKS PASSED\n");
  return 0;
}
