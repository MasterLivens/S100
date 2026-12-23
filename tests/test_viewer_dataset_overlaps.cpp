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
  const QString spec_path = tmp_dir.filePath(QStringLiteral("overlaps_scenario.ini"));
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Text), "open scenario ini for write");
    QTextStream ts(&f);
    ts << "# S-98 §20.3 multi-product overlap scenario\n"
       << "[dataset]\n"
       << "id = 101GB00BUF1\n"
       << "product = S-101\n"
       << "producer = GB\n"
       << "opt_scale = 22000\n"
       << "edition = 1\n"
       << "update = 0\n"
       << "bounds = 1.00000, 0.00000, 1.01000, 0.01000\n\n"
       << "[dataset]\n"
       << "id = 101GB00BUF2\n"
       << "product = S-101\n"
       << "producer = GB\n"
       << "opt_scale = 22000\n"
       << "edition = 1\n"
       << "update = 0\n"
       << "bounds = 1.00997, 0.00000, 1.02000, 0.01000\n\n"
       << "[dataset]\n"
       << "id = 101GB00OVL1\n"
       << "product = S-101\n"
       << "producer = GB\n"
       << "min_scale = 45000\n"
       << "opt_scale = 22000\n"
       << "edition = 3\n"
       << "update = 2\n"
       << "bounds = 2.0000, 50.0000, 2.0100, 50.0100\n\n"
       << "[dataset]\n"
       << "id = 101GB00OVL2\n"
       << "product = S-101\n"
       << "producer = GB\n"
       << "min_scale = 45000\n"
       << "opt_scale = 22000\n"
       << "edition = 2\n"
       << "update = 0\n"
       << "bounds = 2.0080, 50.0000, 2.0180, 50.0100\n\n"
       << "[dataset]\n"
       << "id = 104GB00WLA1\n"
       << "product = S-104\n"
       << "producer = GB\n"
       << "opt_scale = 45000\n"
       << "edition = 2\n"
       << "used_for_wla = true\n"
       << "bounds = 3.0000, 51.0000, 3.0200, 51.0200\n\n"
       << "[dataset]\n"
       << "id = 104GB00WLA2\n"
       << "product = S-104\n"
       << "producer = GB\n"
       << "opt_scale = 45000\n"
       << "edition = 1\n"
       << "used_for_wla = true\n"
       << "bounds = 3.0100, 51.0000, 3.0300, 51.0200\n\n"
       << "[dataset]\n"
       << "id = 111US00CUR1\n"
       << "product = S-111\n"
       << "producer = US\n"
       << "opt_scale = 45000\n"
       << "bounds = 4.0000, 52.0000, 4.0200, 52.0200\n\n"
       << "[dataset]\n"
       << "id = 111US00CUR2\n"
       << "product = S-111\n"
       << "producer = US\n"
       << "opt_scale = 45000\n"
       << "bounds = 4.0100, 52.0000, 4.0300, 52.0200\n\n"
       << "[dataset]\n"
       << "id = 111US00GAP3\n"
       << "product = S-111\n"
       << "producer = US\n"
       << "opt_scale = 45000\n"
       << "bounds = 4.1000, 52.0000, 4.1200, 52.0200\n\n"
       << "[dataset]\n"
       << "id = 124GB00NW1\n"
       << "product = S-124\n"
       << "producer = GB\n"
       << "opt_scale = 45000\n"
       << "bounds = 4.0000, 52.0000, 4.0200, 52.0200\n\n"
       << "[dataset]\n"
       << "id = 101GB00XSC\n"
       << "product = S-101\n"
       << "producer = GB\n"
       << "min_scale = 3000000\n"
       << "opt_scale = 1500000\n"
       << "bounds = 2.0000, 50.0000, 2.0100, 50.0100\n";
  }

  // 1) Invalid --overlap-spec exits 2 with stderr
  {
    const auto r_missing = run_viewer(
        viewer_bin, {cell, "--pc", pc, "--overlap-spec", "/nonexistent/overlaps.ini", "--dump-overlaps"});
    CHECK(r_missing.exit_code == 2 && !r_missing.err.trimmed().isEmpty(),
          "missing --overlap-spec exits 2 with stderr");

    const QString bad_path = tmp_dir.filePath(QStringLiteral("bad_overlaps.ini"));
    {
      QFile bf(bad_path);
      CHECK(bf.open(QIODevice::WriteOnly | QIODevice::Text), "open bad ini");
      bf.write("[dataset]\nid = BAD\nproduct = S-101\nopt_scale = 0\nbounds = 2,1,1,2\n");
    }
    const auto r_bad = run_viewer(
        viewer_bin, {cell, "--pc", pc, "--overlap-spec", bad_path, "--dump-overlaps"});
    CHECK(r_bad.exit_code == 2 && !r_bad.err.trimmed().isEmpty(),
          "invalid --overlap-spec exits 2 with stderr");
  }

  // 2) Valid --dump-overlaps exits 0 with deterministic stdout
  {
    const auto r_dump = run_viewer(
        viewer_bin, {cell, "--pc", pc, "--overlap-spec", spec_path, "--dump-overlaps"});
    CHECK(r_dump.exit_code == 0, "--dump-overlaps exits 0");
    CHECK(r_dump.out.contains(QStringLiteral("overlap")), "dump contains permanent 'overlap'");
    CHECK(r_dump.out.contains(QStringLiteral("Overlap in S-111 data")),
          "dump contains on-demand 'Overlap in S-111 data'");
    CHECK(r_dump.out.contains(QStringLiteral("BUFFER_OK")), "dump contains BUFFER_OK");
    CHECK(r_dump.out.contains(QStringLiteral("selected=101GB00OVL1")),
          "dump contains ENC winner 101GB00OVL1");
    CHECK(r_dump.out.contains(QStringLiteral("selected=104GB00WLA1")),
          "dump contains WLA winner 104GB00WLA1");
    CHECK(r_dump.out.contains(QStringLiteral("Non-ENC Gaps:")),
          "dump contains Non-ENC Gaps suppression count");
    CHECK(r_dump.out.contains(QStringLiteral("Cross-Product Overlaps:")),
          "dump contains Cross-Product Overlaps suppression count");
    CHECK(r_dump.out.contains(QStringLiteral("Cross-Scale Overlaps: 2")),
          "dump contains Cross-Scale Overlaps suppression count");
  }

  // 3) 4-scene 1280x800 screenshot gate
  QString out_dir = qEnvironmentVariable("S100_VIEWER_OVERLAPS_OUT_DIR");
  if (out_dir.isEmpty()) out_dir = tmp_dir.path();
  QDir().mkpath(out_dir);

  const QString p1 = QDir(out_dir).filePath(QStringLiteral("ovl_default_off.png"));
  const QString p2 = QDir(out_dir).filePath(QStringLiteral("ovl_day_panel.png"));
  const QString p3 = QDir(out_dir).filePath(QStringLiteral("ovl_dusk_panel.png"));
  const QString p4 = QDir(out_dir).filePath(QStringLiteral("ovl_night_panel.png"));

  auto snap = [&](const QString& path, const QString& palette, bool with_panel) {
    QStringList args = {cell, "--pc", pc, "--snapshot", path};
    if (!palette.isEmpty()) args << "--palette" << palette;
    if (with_panel) args << "--overlap-spec" << spec_path;
    const auto r = run_viewer(viewer_bin, args);
    CHECK(r.exit_code == 0, "viewer snapshot exited 0");
    QImage img(path);
    CHECK(!img.isNull(), "snapshot image loaded");
    CHECK(img.width() == 1280 && img.height() == 800, "snapshot is strictly 1280x800");
    return img;
  };

  const QImage i1 = snap(p1, QStringLiteral("Day"), false);
  const QImage i2 = snap(p2, QStringLiteral("Day"), true);
  const QImage i3 = snap(p3, QStringLiteral("Dusk"), true);
  const QImage i4 = snap(p4, QStringLiteral("Night"), true);

  const long long diff12 = count_diff_pixels(i1, i2);
  const long long diff23 = count_diff_pixels(i2, i3);
  const long long diff34 = count_diff_pixels(i3, i4);
  const double day_luma = right_panel_luma(i2);
  const double dusk_luma = right_panel_luma(i3);
  const double night_luma = right_panel_luma(i4);

  std::cout << "viewer_dataset_overlaps metrics: diff12=" << diff12
            << " diff23=" << diff23 << " diff34=" << diff34
            << " day_panel_luma=" << day_luma
            << " dusk_panel_luma=" << dusk_luma
            << " night_panel_luma=" << night_luma << "\n";

  CHECK(diff12 > 0, "diff12 > 0 (default off vs Day panel)");
  CHECK(diff23 > 0, "diff23 > 0 (Day panel vs Dusk panel)");
  CHECK(diff34 > 0, "diff34 > 0 (Dusk panel vs Night panel)");
  CHECK(dusk_luma < day_luma - 20.0, "dusk_panel_luma < day_panel_luma - 20.0");
  CHECK(night_luma < dusk_luma, "night_panel_luma < dusk_panel_luma");
  CHECK(night_luma < 60.0, "night_panel_luma < 60.0");

  if (g_failures == 0) {
    std::cout << "viewer_dataset_overlaps: ALL CHECKS PASSED\n";
    return 0;
  }
  std::cerr << "viewer_dataset_overlaps: " << g_failures << " FAILED\n";
  return 1;
}
