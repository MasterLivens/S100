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
  const QString ini_path = tmp.path() + "/sample_pr.ini";
  {
    QFile f(ini_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[register]\n"
       << "name=IHO Portrayal Register\n"
       << "owner_short_name=IHO\n"
       << "owner_full_name=International Hydrographic Organization\n"
       << "domain_name=portrayal\n"
       << "domain_description=S-100 Part 2b\n"
       << "ecdis_intended=true\n"
       << "[schema]\n"
       << "xml_id=symSchema\n"
       << "schema_type=SymbolSchema\n"
       << "xml_schema_ref=symbol.xsd\n"
       << "[visual_item]\n"
       << "xml_id=symBoy\n"
       << "kind=Symbol\n"
       << "item_schema=symSchema\n"
       << "[colour_value]\n"
       << "xml_id=cvBlack\n"
       << "srgb=0,0,0\n"
       << "[colour_palette]\n"
       << "xml_id=palDay\n"
       << "[colour_token]\n"
       << "xml_id=tokCHBLK\n"
       << "token=CHBLK\n"
       << "value=cvBlack|palDay|0.0\n"
       << "[font]\n"
       << "xml_id=fontSans\n"
       << "font_file_ref=sans.ttf\n"
       << "font_type=ttf\n"
       << "[display_mode]\n"
       << "xml_id=dmStd\n"
       << "[viewing_group_layer]\n"
       << "xml_id=vglBase\n"
       << "display_modes=dmStd\n"
       << "[viewing_group]\n"
       << "xml_id=vgBase\n"
       << "viewing_group_layers=vglBase\n"
       << "[display_plane]\n"
       << "xml_id=dpUnder\n"
       << "order=1\n"
       << "[drawing_priority]\n"
       << "xml_id=prio1\n"
       << "priority=3\n"
       << "[context_parameter]\n"
       << "xml_id=cpFlag\n"
       << "parameter_type=boolean\n"
       << "default_value=true\n"
       << "[alert_message]\n"
       << "xml_id=msgDepth\n"
       << "text=eng|Depth alert\n"
       << "[alert_highlight]\n"
       << "xml_id=hlDepth\n"
       << "viewing_groups=vgBase\n"
       << "msg=msgDepth\n"
       << "[alert]\n"
       << "xml_id=alertDepth\n"
       << "route_monitor=alarm|msgDepth|hlDepth\n";
  }

  // 1. CLI --dump-portrayal-reg
  {
    const auto r = run_viewer(viewer, {"--portrayal-reg", ini_path, "--dump-portrayal-reg"});
    CHECK(r.exit_code == 0);
    CHECK(r.out.contains("verdict=Warning"));
    CHECK(r.out.contains("colour_tokens=1"));
    CHECK(r.out.contains("EcdisColourTokenTooFewPalettes"));
  }

  // 2. CLI error exits == 2
  {
    const auto r1 = run_viewer(viewer, {"--portrayal-reg", tmp.path() + "/missing.ini"});
    CHECK(r1.exit_code == 2);
    CHECK(!r1.err.isEmpty());
    const auto r2 = run_viewer(viewer, {"--dump-portrayal-reg"});
    CHECK(r2.exit_code == 2);
    CHECK(!r2.err.isEmpty());
  }

  // 3. 4 scenarios: default_off, day, dusk, night
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_PORTRAYAL_REG_OUT_DIR");
  const QString out_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  CHECK(QDir().mkpath(out_dir));

  const QString p_off = out_dir + "/pr_default_off.png";
  const QString p_day = out_dir + "/pr_day_panel.png";
  const QString p_dusk = out_dir + "/pr_dusk_panel.png";
  const QString p_night = out_dir + "/pr_night_panel.png";

  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--snapshot", p_off}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--portrayal-reg", ini_path, "--snapshot", p_day}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Dusk", "--portrayal-reg", ini_path, "--snapshot", p_dusk}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Night", "--portrayal-reg", ini_path, "--snapshot", p_night}).exit_code == 0);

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

  std::printf("viewer_portrayal_register metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 5000);
  CHECK(diff23 > 5000);
  CHECK(diff34 > 5000);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_portrayal_register: ALL CHECKS PASSED\n");
  return 0;
}
