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
  const QString spec_path = tmp_dir.filePath(QStringLiteral("official_priority.ini"));
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Text), "open scenario ini for write");
    QTextStream ts(&f);
    ts << "[config]\n"
       << "remove_non_official = false\n"
       << "radar_overlay = true\n"
       << "radar_priority_override = false\n\n"
       << "[resource]\n"
       << "id = DS_OFF\n"
       << "product = S-101\n"
       << "kind = dataset\n"
       << "signed = true\n"
       << "c = GB\n"
       << "st = DATA_PRODUCER\n"
       << "o = UKHO\n"
       << "cn = urn:mrn:iho:GB00:00540\n"
       << "dataset_producer_alpha = GB00\n"
       << "dataset_producer_int = 540\n\n"
       << "[resource]\n"
       << "id = DS_PRIV\n"
       << "product = S-101\n"
       << "kind = dataset\n"
       << "signed = true\n"
       << "c = US\n"
       << "st = OTHER_DATA_PRODUCER\n"
       << "o = PrivateCharts\n"
       << "cn = urn:mrn:iho:PR01:100\n\n"
       << "[resource]\n"
       << "id = PC_BAD\n"
       << "product = S-101\n"
       << "kind = pc\n"
       << "signed = true\n"
       << "c = GB\n"
       << "st = DATA_PRODUCER\n"
       << "o = UKHO\n"
       << "cn = urn:mrn:iho:GB00:540\n\n"
       << "[layer]\n"
       << "id = L_ALERTS\n"
       << "label = ECDIS Alerts\n"
       << "priority = 1\n"
       << "pc_plane_order = 5\n"
       << "requested_z = 50\n\n"
       << "[layer]\n"
       << "id = L_OFF_S101\n"
       << "label = Official S-101\n"
       << "priority = 2\n"
       << "pc_plane_order = 1\n"
       << "requested_z = 40\n\n"
       << "[layer]\n"
       << "id = L_RADAR\n"
       << "label = Radar/AIS\n"
       << "priority = 7\n"
       << "pc_plane_order = 0\n"
       << "requested_z = 20\n\n"
       << "[layer]\n"
       << "id = L_BATHY\n"
       << "label = S-102 Bathy\n"
       << "priority = 5\n"
       << "pc_plane_order = -1\n"
       << "requested_z = 30\n\n"
       << "[layer]\n"
       << "id = L_PRIV\n"
       << "label = Private Fill\n"
       << "priority = 9\n"
       << "non_official = true\n"
       << "requested_z = 60\n\n"
       << "[note]\n"
       << "id = N_MAR\n"
       << "origin = mariner\n"
       << "text = Shoal caution\n\n"
       << "[note]\n"
       << "id = N_MFG\n"
       << "origin = manufacturer\n"
       << "text = Radar align note\n";
  }

  // 1. CLI --dump-official-priority + --remove-non-official / --radar-overlay overrides
  {
    const RunResult rr = run_viewer(viewer_bin,
                                    {QStringLiteral("--official-priority-spec"), spec_path,
                                     QStringLiteral("--dump-official-priority")});
    CHECK(rr.exit_code == 0, "--dump-official-priority exits 0");
    CHECK(rr.out.contains(QStringLiteral("Official: 1 | NonOfficial: 1 | Rejected: 1")), "dump has counts");
    CHECK(rr.out.contains(QStringLiteral("CHCRID01")), "dump has CHCRID01");
    CHECK(rr.out.contains(QStringLiteral("PriorityInversions: 4")), "dump has 4 inversions");

    const RunResult rr_rm = run_viewer(viewer_bin,
                                       {QStringLiteral("--official-priority-spec"), spec_path,
                                        QStringLiteral("--remove-non-official"),
                                        QStringLiteral("--radar-overlay"),
                                        QStringLiteral("--dump-official-priority")});
    CHECK(rr_rm.exit_code == 0, "--remove-non-official --radar-overlay exits 0");
    CHECK(rr_rm.out.contains(QStringLiteral("RemoveNonOfficial: ON")), "override RemoveNonOfficial ON");
    CHECK(rr_rm.out.contains(QStringLiteral("PriorityInversions: 0")), "inversions cleared after remove");
  }

  // 2. CLI error paths -> stderr + exit 2
  {
    const RunResult rr_no_arg = run_viewer(viewer_bin, {QStringLiteral("--official-priority-spec")});
    CHECK(rr_no_arg.exit_code == 2 && !rr_no_arg.err.isEmpty(),
          "--official-priority-spec without arg exits 2 with stderr");

    const RunResult rr_no_spec = run_viewer(viewer_bin, {QStringLiteral("--dump-official-priority")});
    CHECK(rr_no_spec.exit_code == 2 && !rr_no_spec.err.isEmpty(),
          "--dump-official-priority without spec exits 2 with stderr");

    const RunResult rr_missing = run_viewer(
        viewer_bin, {QStringLiteral("--official-priority-spec"), tmp_dir.filePath(QStringLiteral("missing.ini")),
                     QStringLiteral("--dump-official-priority")});
    CHECK(rr_missing.exit_code == 2 && !rr_missing.err.isEmpty(),
          "--official-priority-spec missing file exits 2 with stderr");
  }

  // 3. 4-scene 1280x800 offscreen screenshots + luminance gate
  const QString env_out = qEnvironmentVariable("S100_VIEWER_OFFICIAL_PRIORITY_OUT_DIR");
  const QString out_dir = env_out.isEmpty() ? tmp_dir.path() : env_out;
  QDir().mkpath(out_dir);

  const QString img1_path = QDir(out_dir).filePath(QStringLiteral("op_default_off.png"));
  const QString img2_path = QDir(out_dir).filePath(QStringLiteral("op_day_panel.png"));
  const QString img3_path = QDir(out_dir).filePath(QStringLiteral("op_dusk_panel.png"));
  const QString img4_path = QDir(out_dir).filePath(QStringLiteral("op_night_panel.png"));

  const RunResult r1 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Day"),
                                               QStringLiteral("--snapshot"), img1_path});
  const RunResult r2 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Day"),
                                               QStringLiteral("--official-priority-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img2_path});
  const RunResult r3 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Dusk"),
                                               QStringLiteral("--official-priority-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img3_path});
  const RunResult r4 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Night"),
                                               QStringLiteral("--official-priority-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img4_path});

  CHECK(r1.exit_code == 0, "scene 1 default off exit 0");
  CHECK(r2.exit_code == 0, "scene 2 day panel exit 0");
  CHECK(r3.exit_code == 0, "scene 3 dusk panel exit 0");
  CHECK(r4.exit_code == 0, "scene 4 night panel exit 0");

  QImage img1(img1_path), img2(img2_path), img3(img3_path), img4(img4_path);
  CHECK(!img1.isNull() && img1.width() == 1280 && img1.height() == 800, "op_default_off 1280x800");
  CHECK(!img2.isNull() && img2.width() == 1280 && img2.height() == 800, "op_day_panel 1280x800");
  CHECK(!img3.isNull() && img3.width() == 1280 && img3.height() == 800, "op_dusk_panel 1280x800");
  CHECK(!img4.isNull() && img4.width() == 1280 && img4.height() == 800, "op_night_panel 1280x800");

  const long long diff12 = count_diff_pixels(img1, img2);
  const long long diff23 = count_diff_pixels(img2, img3);
  const long long diff34 = count_diff_pixels(img3, img4);
  const double day_luma = right_panel_luma(img2);
  const double dusk_luma = right_panel_luma(img3);
  const double night_luma = right_panel_luma(img4);

  std::cout << "viewer_official_priority metrics: diff12=" << diff12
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
  std::cout << "viewer_official_priority: ALL CHECKS PASSED\n";
  return 0;
}
