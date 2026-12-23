#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextStream>

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg, int line) {
  if (!cond) {
    std::cerr << "FAIL [line " << line << "]: " << msg << "\n";
    ++g_failures;
  }
}

#define CHECK(cond, msg) check((cond), (msg), __LINE__)

struct RunResult {
  int exit_code{-1};
  QString out;
  QString err;
};

RunResult run_viewer(const QString& viewer_bin, const QStringList& args) {
  QProcess proc;
  proc.setProgram(viewer_bin);
  proc.setArguments(args);
  proc.start();
  if (!proc.waitForFinished(60000)) {
    proc.kill();
    return {-1, QString(), QStringLiteral("timeout")};
  }
  return {proc.exitCode(),
          QString::fromUtf8(proc.readAllStandardOutput()),
          QString::fromUtf8(proc.readAllStandardError())};
}

long long count_diff_pixels(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) return -1;
  QImage ca = a.convertToFormat(QImage::Format_RGBA8888);
  QImage cb = b.convertToFormat(QImage::Format_RGBA8888);
  long long diff = 0;
  for (int y = 0; y < ca.height(); ++y) {
    const uchar* ra = ca.constScanLine(y);
    const uchar* rb = cb.constScanLine(y);
    for (int x = 0; x < ca.width(); ++x) {
      const int idx = x * 4;
      if (ra[idx] != rb[idx] || ra[idx + 1] != rb[idx + 1] || ra[idx + 2] != rb[idx + 2]) {
        ++diff;
      }
    }
  }
  return diff;
}

double right_panel_luma(const QImage& img) {
  QImage c = img.convertToFormat(QImage::Format_RGBA8888);
  const int x0 = std::max(0, c.width() - 310);
  const int x1 = c.width() - 10;
  const int y0 = 60;
  const int y1 = c.height() - 40;
  double sum = 0.0;
  long long cnt = 0;
  for (int y = y0; y < y1; ++y) {
    const uchar* row = c.constScanLine(y);
    for (int x = x0; x < x1; ++x) {
      const int idx = x * 4;
      sum += 0.299 * row[idx] + 0.587 * row[idx + 1] + 0.114 * row[idx + 2];
      ++cnt;
    }
  }
  return cnt > 0 ? (sum / static_cast<double>(cnt)) : 0.0;
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::cerr << "Usage: " << argv[0] << " <s100_viewer_bin>\n";
    return 2;
  }
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);
  const QString testdata = qEnvironmentVariable("S100_TESTDATA");
  const QString cell = testdata + QStringLiteral("/s101/101AA00DS0008.000");
  const QString pc = testdata + QStringLiteral("/../catalogues/S-101/PC_2.0.0/portrayal_catalogue.xml");

  QTemporaryDir tmp_dir;
  CHECK(tmp_dir.isValid(), "temporary dir created");
  const QString spec_path = tmp_dir.filePath(QStringLiteral("projected_scenario.ini"));
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Text), "open scenario ini for write");
    QTextStream ts(&f);
    ts << "# S-98 §6.1.2 & Appendix H Projected Data scenario\n"
       << "[point]\n"
       << "id = S102_UTM31N\n"
       << "product = S-102\n"
       << "epsg = 32631\n"
       << "easting = 500000.0\n"
       << "northing = 5700000.0\n\n"
       << "[point]\n"
       << "id = S104_UPS_NP\n"
       << "product = S-104\n"
       << "epsg = 5041\n"
       << "easting = 2000000.0\n"
       << "northing = 2000000.0\n\n"
       << "[dataset]\n"
       << "id = S102_ARCTIC\n"
       << "product = S-102\n"
       << "epsg = 5041\n"
       << "origin_e = 1950000.0\n"
       << "origin_n = 1950000.0\n"
       << "dx = 10000.0\n"
       << "dy = 10000.0\n"
       << "ncols = 11\n"
       << "nrows = 11\n\n"
       << "[point]\n"
       << "id = S101_WGS84\n"
       << "product = S-101\n"
       << "epsg = 4326\n"
       << "lon = 103.8198\n"
       << "lat = 1.3521\n\n"
       << "[point]\n"
       << "id = S101_UTM_REJ\n"
       << "product = S-101\n"
       << "epsg = 32648\n"
       << "easting = 368800.0\n"
       << "northing = 149500.0\n\n"
       << "[point]\n"
       << "id = S102_BAD_CRS\n"
       << "product = S-102\n"
       << "epsg = 3857\n"
       << "easting = 1000.0\n"
       << "northing = 2000.0\n";
  }

  // 1. CLI --dump-projected
  {
    const RunResult rr = run_viewer(viewer_bin,
                                    {QStringLiteral("--projected-spec"), spec_path,
                                     QStringLiteral("--dump-projected")});
    CHECK(rr.exit_code == 0, "--dump-projected exits 0");
    CHECK(rr.out.contains(QStringLiteral("Items: 6")), "dump has Items: 6");
    CHECK(rr.out.contains(QStringLiteral("Allowed: 4")), "dump has Allowed: 4");
    CHECK(rr.out.contains(QStringLiteral("Policy Rejected: 1")), "dump has Policy Rejected: 1");
    CHECK(rr.out.contains(QStringLiteral("Unsupported CRS: 1")), "dump has Unsupported CRS: 1");
    CHECK(rr.out.contains(QStringLiteral("UTM 31N")), "dump has UTM 31N");
    CHECK(rr.out.contains(QStringLiteral("UPS North")), "dump has UPS North");
    CHECK(rr.out.contains(QStringLiteral("REJECTED")), "dump has REJECTED");
    CHECK(rr.out.contains(QStringLiteral("UNSUPP")), "dump has UNSUPP");
  }

  // 2. CLI error paths -> stderr + exit 2
  {
    const RunResult rr_missing_arg = run_viewer(viewer_bin, {QStringLiteral("--projected-spec")});
    CHECK(rr_missing_arg.exit_code == 2 && !rr_missing_arg.err.isEmpty(),
          "--projected-spec without arg exits 2 with stderr");

    const RunResult rr_missing_file = run_viewer(
        viewer_bin, {QStringLiteral("--projected-spec"), tmp_dir.filePath(QStringLiteral("missing.ini")),
                     QStringLiteral("--dump-projected")});
    CHECK(rr_missing_file.exit_code == 2 && !rr_missing_file.err.isEmpty(),
          "--projected-spec missing file exits 2 with stderr");

    const QString bad_path = tmp_dir.filePath(QStringLiteral("bad_projected.ini"));
    {
      QFile f(bad_path);
      CHECK(f.open(QIODevice::WriteOnly | QIODevice::Text), "write bad ini");
      QTextStream ts(&f);
      ts << "[dataset]\nid = BAD\nproduct = S-102\nepsg = 32631\norigin_e = 0\norigin_n = 0\ndx = -5\ndy = 5\nncols = 2\nnrows = 2\n";
    }
    const RunResult rr_bad = run_viewer(
        viewer_bin, {QStringLiteral("--projected-spec"), bad_path, QStringLiteral("--dump-projected")});
    CHECK(rr_bad.exit_code == 2 && !rr_bad.err.isEmpty(),
          "--projected-spec invalid ini exits 2 with stderr");
  }

  // 3. 4-scene 1280x800 offscreen screenshots + luminance gate
  const QString env_out = qEnvironmentVariable("S100_VIEWER_PROJECTED_OUT_DIR");
  const QString out_dir = env_out.isEmpty() ? tmp_dir.path() : env_out;
  QDir().mkpath(out_dir);

  const QString img1_path = QDir(out_dir).filePath(QStringLiteral("prj_default_off.png"));
  const QString img2_path = QDir(out_dir).filePath(QStringLiteral("prj_day_panel.png"));
  const QString img3_path = QDir(out_dir).filePath(QStringLiteral("prj_dusk_panel.png"));
  const QString img4_path = QDir(out_dir).filePath(QStringLiteral("prj_night_panel.png"));

  const RunResult r1 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Day"),
                                               QStringLiteral("--snapshot"), img1_path});
  const RunResult r2 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Day"),
                                               QStringLiteral("--projected-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img2_path});
  const RunResult r3 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Dusk"),
                                               QStringLiteral("--projected-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img3_path});
  const RunResult r4 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Night"),
                                               QStringLiteral("--projected-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img4_path});

  CHECK(r1.exit_code == 0, "scene 1 default off exit 0");
  CHECK(r2.exit_code == 0, "scene 2 day panel exit 0");
  CHECK(r3.exit_code == 0, "scene 3 dusk panel exit 0");
  CHECK(r4.exit_code == 0, "scene 4 night panel exit 0");

  QImage img1(img1_path), img2(img2_path), img3(img3_path), img4(img4_path);
  CHECK(!img1.isNull() && img1.width() == 1280 && img1.height() == 800, "prj_default_off 1280x800");
  CHECK(!img2.isNull() && img2.width() == 1280 && img2.height() == 800, "prj_day_panel 1280x800");
  CHECK(!img3.isNull() && img3.width() == 1280 && img3.height() == 800, "prj_dusk_panel 1280x800");
  CHECK(!img4.isNull() && img4.width() == 1280 && img4.height() == 800, "prj_night_panel 1280x800");

  const long long diff12 = count_diff_pixels(img1, img2);
  const long long diff23 = count_diff_pixels(img2, img3);
  const long long diff34 = count_diff_pixels(img3, img4);
  const double day_luma = right_panel_luma(img2);
  const double dusk_luma = right_panel_luma(img3);
  const double night_luma = right_panel_luma(img4);

  std::cout << "viewer_projected_data metrics: diff12=" << diff12
            << " diff23=" << diff23 << " diff34=" << diff34
            << " day_panel_luma=" << day_luma
            << " dusk_panel_luma=" << dusk_luma
            << " night_panel_luma=" << night_luma << "\n";

  CHECK(diff12 > 0, "diff12 > 0 (panel expands cleanly)");
  CHECK(diff23 > 0, "diff23 > 0 (Day vs Dusk)");
  CHECK(diff34 > 0, "diff34 > 0 (Dusk vs Night)");
  CHECK(dusk_luma < day_luma - 20.0, "dusk_panel_luma < day_panel_luma - 20");
  CHECK(night_luma < dusk_luma, "night_panel_luma < dusk_panel_luma");
  CHECK(night_luma < 60.0, "night_panel_luma < 60");

  if (g_failures > 0) {
    std::cerr << "Total failures: " << g_failures << "\n";
    return 1;
  }
  std::cout << "viewer_projected_data: ALL CHECKS PASSED\n";
  return 0;
}
