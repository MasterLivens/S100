#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QString>
#include <QTemporaryDir>

#include <algorithm>
#include <iostream>

namespace {

int count_diff_pixels(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) return -1;
  QImage ca = a.convertToFormat(QImage::Format_ARGB32);
  QImage cb = b.convertToFormat(QImage::Format_ARGB32);
  int diff = 0;
  for (int y = 0; y < ca.height(); ++y) {
    const QRgb* ra = reinterpret_cast<const QRgb*>(ca.constScanLine(y));
    const QRgb* rb = reinterpret_cast<const QRgb*>(cb.constScanLine(y));
    for (int x = 0; x < ca.width(); ++x) {
      if (ra[x] != rb[x]) ++diff;
    }
  }
  return diff;
}

double region_mean_luma(const QImage& img, int x0, int y0, int w, int h) {
  QImage c = img.convertToFormat(QImage::Format_ARGB32);
  const int x1 = std::min(c.width(), x0 + w);
  const int y1 = std::min(c.height(), y0 + h);
  double sum = 0.0;
  long long count = 0;
  for (int y = std::max(0, y0); y < y1; ++y) {
    const QRgb* row = reinterpret_cast<const QRgb*>(c.constScanLine(y));
    for (int x = std::max(0, x0); x < x1; ++x) {
      const QRgb p = row[x];
      sum += 0.299 * qRed(p) + 0.587 * qGreen(p) + 0.114 * qBlue(p);
      ++count;
    }
  }
  return count > 0 ? (sum / static_cast<double>(count)) : 0.0;
}

int run_viewer(const QString& viewer_bin, const QStringList& args, QByteArray* out = nullptr) {
  QProcess proc;
  proc.setProcessChannelMode(QProcess::MergedChannels);
  proc.start(viewer_bin, args);
  if (!proc.waitForStarted(15000)) {
    std::cerr << "Failed to start viewer\n";
    return -1;
  }
  if (!proc.waitForFinished(60000)) {
    proc.kill();
    std::cerr << "Viewer timed out\n";
    return -2;
  }
  if (out) *out = proc.readAll();
  return proc.exitCode();
}

} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::cerr << "Usage: s100_viewer_unencrypted_dataset_updates_tests <path-to-s100_viewer>\n";
    return 1;
  }
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);
  const QByteArray testdata_env = qgetenv("S100_TESTDATA");
  const QString testdata_root =
      testdata_env.isEmpty() ? QStringLiteral("testdata") : QString::fromLocal8Bit(testdata_env);
  const QString s101_dir = QFile::exists(testdata_root + "/101AA00DS0008.000")
                               ? testdata_root
                               : (testdata_root + "/s101");
  const QString dataset_path = s101_dir + "/101AA00DS0008.000";

  // 1. CLI --dump-unencrypted-dataset-updates
  {
    QByteArray out;
    const int rc = run_viewer(viewer_bin, {"--dump-unencrypted-dataset-updates"}, &out);
    if (rc != 0 || !out.contains("Unencrypted Dataset & Updates") || !out.contains("Verdict: Warning")) {
      std::cerr << "FAIL: --dump-unencrypted-dataset-updates rc=" << rc << " out=" << out.toStdString() << "\n";
      return 1;
    }
  }

  // 2. CLI invalid/missing path must exit 2
  {
    const int rc_missing = run_viewer(viewer_bin, {"--unencrypted-dataset-updates", "/nonexistent/udu_missing.ini"});
    if (rc_missing != 2) {
      std::cerr << "FAIL: missing file expected rc=2, got " << rc_missing << "\n";
      return 1;
    }
    const int rc_noarg = run_viewer(viewer_bin, {"--unencrypted-dataset-updates"});
    if (rc_noarg != 2) {
      std::cerr << "FAIL: missing arg expected rc=2, got " << rc_noarg << "\n";
      return 1;
    }
  }

  // 3. Four-scenario screenshots (1280x800)
  QTemporaryDir tmp_dir;
  if (!tmp_dir.isValid()) {
    std::cerr << "FAIL: could not create temporary directory\n";
    return 1;
  }

  QString out_dir = tmp_dir.path();
  const QByteArray env_out = qgetenv("S100_VIEWER_UNENCRYPTED_DATASET_UPDATES_OUT_DIR");
  if (!env_out.isEmpty()) {
    out_dir = QString::fromLocal8Bit(env_out);
    QDir().mkpath(out_dir);
  }

  const QString p1 = out_dir + "/udu_default_off.png";
  const QString p2 = out_dir + "/udu_day_panel.png";
  const QString p3 = out_dir + "/udu_dusk_panel.png";
  const QString p4 = out_dir + "/udu_night_panel.png";

  const int rc1 = run_viewer(viewer_bin, {dataset_path, "--palette", "Day", "--snapshot", p1});
  const int rc2 = run_viewer(viewer_bin, {dataset_path, "--palette", "Day", "--unencrypted-dataset-updates", "builtin", "--snapshot", p2});
  const int rc3 = run_viewer(viewer_bin, {dataset_path, "--palette", "Dusk", "--unencrypted-dataset-updates", "builtin", "--snapshot", p3});
  const int rc4 = run_viewer(viewer_bin, {dataset_path, "--palette", "Night", "--unencrypted-dataset-updates", "builtin", "--snapshot", p4});

  if (rc1 != 0 || rc2 != 0 || rc3 != 0 || rc4 != 0) {
    std::cerr << "FAIL: snapshot exit codes rc1=" << rc1 << " rc2=" << rc2 << " rc3=" << rc3 << " rc4=" << rc4 << "\n";
    return 1;
  }

  QImage img1(p1), img2(p2), img3(p3), img4(p4);
  if (img1.isNull() || img2.isNull() || img3.isNull() || img4.isNull()) {
    std::cerr << "FAIL: one or more snapshots failed to load\n";
    return 1;
  }
  if (img1.width() != 1280 || img1.height() != 800 ||
      img2.width() != 1280 || img2.height() != 800 ||
      img3.width() != 1280 || img3.height() != 800 ||
      img4.width() != 1280 || img4.height() != 800) {
    std::cerr << "FAIL: snapshots must be 1280x800\n";
    return 1;
  }

  const int diff12 = count_diff_pixels(img1, img2);
  const int diff23 = count_diff_pixels(img2, img3);
  const int diff34 = count_diff_pixels(img3, img4);

  const double day_luma = region_mean_luma(img2, 980, 60, 280, 680);
  const double dusk_luma = region_mean_luma(img3, 980, 60, 280, 680);
  const double night_luma = region_mean_luma(img4, 980, 60, 280, 680);

  std::cout << "viewer_unencrypted_dataset_updates metrics: diff12=" << diff12
            << " diff23=" << diff23 << " diff34=" << diff34
            << " day_panel_luma=" << day_luma
            << " dusk_panel_luma=" << dusk_luma
            << " night_panel_luma=" << night_luma << "\n";

  if (diff12 <= 5000 || diff23 <= 5000 || diff34 <= 5000) {
    std::cerr << "FAIL: insufficient pixel diff between scenarios\n";
    return 1;
  }
  if (!(dusk_luma < day_luma - 20.0 && night_luma < dusk_luma && night_luma < 60.0)) {
    std::cerr << "FAIL: panel luma thresholds not satisfied\n";
    return 1;
  }

  std::cout << "viewer_unencrypted_dataset_updates: ALL CHECKS PASSED\n";
  return 0;
}
