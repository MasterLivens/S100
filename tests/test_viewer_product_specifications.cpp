#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextStream>

#include <cstdio>
#include <cstdlib>
#include <string>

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
      const double r = qRed(p[x]);
      const double g = qGreen(p[x]);
      const double b = qBlue(p[x]);
      sum += 0.2126 * r + 0.7152 * g + 0.0722 * b;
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
  const QString ini_path = tmp.path() + "/sample_ps.ini";
  {
    QFile f(ini_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[overview]\n"
       << "title=S-101 ENC Product Spec\n"
       << "abstract=IHO S-101 ENC\n"
       << "content=Vector features\n"
       << "spatial_extent=Global\n"
       << "specific_purpose=ECDIS navigation\n"
       << "[metadata]\n"
       << "title=S-101 ENC\n"
       << "version=2.0.0\n"
       << "date=2024-12-01\n"
       << "languages=eng\n"
       << "contact=IHO Secretariat\n"
       << "identifier=INT.IHO.S-101.2.0.0\n"
       << "maintenance=Continuous\n"
       << "url=https://registry.iho.int/s101\n"
       << "compliancy_category=category4\n"
       << "is_navigation_product=true\n"
       << "[scope.dataset]\n"
       << "level=dataset\n"
       << "level_name=ENC Dataset\n"
       << "[identification]\n"
       << "scope_id=dataset\n"
       << "title=S-101 ENC\n"
       << "abstract=Electronic Navigational Chart\n"
       << "geographic_description=Global navigable waters\n"
       << "spatial_resolution=1:10000\n"
       << "purpose=Navigation\n"
       << "languages=eng\n"
       << "[content.dataset]\n"
       << "kind=feature\n"
       << "application_schema=S101_AS_2.0\n"
       << "feature_catalogue=S101_FC_2.0\n"
       << "spatial_reference_systems=EPSG:4326\n"
       << "object_id_strategy=mrn\n"
       << "uses_interoperability_identifier=true\n"
       << "[quality.dataset]\n"
       << "completeness=checked\n"
       << "logical_consistency=checked\n"
       << "positional_accuracy=S-44\n"
       << "temporal_accuracy=not applicable\n"
       << "thematic_accuracy=checked\n"
       << "[data_capture]\n"
       << "scope_id=dataset\n"
       << "data_source=HO surveys\n"
       << "production_process=S-101 DCEG\n"
       << "[portrayal]\n"
       << "scope_id=dataset\n"
       << "portrayal_library_citation=S-101 PC 2.0.0\n"
       << "[encoding.dataset]\n"
       << "format_names=GML\n"
       << "character_set=utf8\n"
       << "[delivery]\n"
       << "scope_id=dataset\n"
       << "transfer_size_mb=10.0\n"
       << "medium_name=Part 17 Exchange Set\n"
       << "other_delivery_info=Online\n"
       << "[metadata_signature]\n"
       << "scope_id=dataset\n"
       << "signature_scheme=S100p15\n";
  }

  // 1. CLI --dump-product-spec
  {
    const auto r = run_viewer(viewer, {"--product-spec", ini_path, "--dump-product-spec"});
    CHECK(r.exit_code == 0);
    CHECK(r.out.contains("verdict=Warning"));
    CHECK(r.out.contains("identifier=INT.IHO.S-101.2.0.0"));
    CHECK(r.out.contains("mandatory_sections=10/10"));
    CHECK(r.out.contains("GmlEncodingConstraintWarning"));
  }

  // 2. CLI error exits == 2
  {
    const auto r1 = run_viewer(viewer, {"--product-spec", tmp.path() + "/missing.ini"});
    CHECK(r1.exit_code == 2);
    CHECK(!r1.err.isEmpty());
    const auto r2 = run_viewer(viewer, {"--dump-product-spec"});
    CHECK(r2.exit_code == 2);
    CHECK(!r2.err.isEmpty());
  }

  // 3. 4 scenarios: default_off, day, dusk, night
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_PRODUCT_SPEC_OUT_DIR");
  const QString out_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  CHECK(QDir().mkpath(out_dir));

  const QString p_off = out_dir + "/ps_default_off.png";
  const QString p_day = out_dir + "/ps_day_panel.png";
  const QString p_dusk = out_dir + "/ps_dusk_panel.png";
  const QString p_night = out_dir + "/ps_night_panel.png";

  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--snapshot", p_off}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Day", "--product-spec", ini_path, "--snapshot", p_day}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Dusk", "--product-spec", ini_path, "--snapshot", p_dusk}).exit_code == 0);
  CHECK(run_viewer(viewer, {cell, "--palette", "Night", "--product-spec", ini_path, "--snapshot", p_night}).exit_code == 0);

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

  std::printf("viewer_product_specifications metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_product_specifications: ALL CHECKS PASSED\n");
  return 0;
}
