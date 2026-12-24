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
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_PERMIT_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString spec_path = tmp.path() + "/permit_spec.ini";
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[station]\n"
       << "hw_id = 40384B45B54596201114FE9904220101\n"
       << "m_key = 4D5A79677065774A7343705272664F72\n"
       << "m_id = 859868\n"
       << "evaluation_date = 2026-12-24\n"
       << "expiring_soon_days = 30\n\n"
       << "[cipher_check.s100_15_6_2_5]\n"
       << "key_hex = 123456789abcdef0123456789abcdef0\n"
       << "ciphertext_hex = ba45ee0602a629357ae3902c224dd9d5dd3b073b847f4d432871194397d9a603\n"
       << "expected_plaintext_hex = fedcba9876543210\n\n"
       << "[permit_file.ho_main]\n"
       << "issue_date = 2026-01-01\n"
       << "dataserver_name = HO Primary\n"
       << "dataserver_id = HO1\n"
       << "version = 1.0.0\n"
       << "target_user_permit = AD1DAD797C966EC9F6A55B66ED98281599B3C7B1859868\n"
       << "sign_file_present = true\n"
       << "sign_verified = true\n\n"
       << "[permit.p1]\nfile = ho_main\nproduct_id = S-101\nfilename = 101AA00DS0008.000\n"
       << "edition_number = 1\nexpiry_date = 2027-06-30\nencrypted_key_hex = 00112233445566778899AABBCCDDEEFF\n"
       << "[permit.p2]\nfile = ho_main\nproduct_id = S-102\nfilename = 102AA00DS0001.h5\n"
       << "edition_number = 2\nexpiry_date = 2027-01-10\nencrypted_key_hex = 11223344556677889900AABBCCDDEEFF\n"
       << "[permit.p3]\nfile = ho_main\nproduct_id = S-104\nfilename = 104AA00DS0001.h5\n"
       << "edition_number = 1\nexpiry_date = 2027-09-30\nencrypted_key_hex = 22334455667788990011AABBCCDDEEFF\n";
  }

  // CLI error checks -> exit 2
  {
    QString out, err;
    CHECK(run_viewer(viewer, {"--dump-permits"}, &out, &err) == 2);
    CHECK(!err.isEmpty());
    CHECK(run_viewer(viewer, {"--permit-spec", tmp.path() + "/missing.ini", "--dump-permits"}, &out, &err) == 2);
    CHECK(!err.isEmpty());
  }

  // CLI --dump-permits -> exit 0
  {
    QString out, err;
    CHECK(run_viewer(viewer, {"--permit-spec", spec_path, "--dump-permits"}, &out, &err) == 0);
    CHECK(out.contains("verdict=WARNING"));
    CHECK(out.contains("AD1DAD797C966EC9F6A55B66ED98281599B3C7B1859868"));
  }

  // 4-scene screenshots
  const QString p1 = shot_dir + "/permit_default_off.png";
  const QString p2 = shot_dir + "/permit_day_panel.png";
  const QString p3 = shot_dir + "/permit_dusk_panel.png";
  const QString p4 = shot_dir + "/permit_night_panel.png";

  QString out, err;
  CHECK(run_viewer(viewer, {"--palette", "Day", "--snapshot", p1, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Day", "--permit-spec", spec_path, "--snapshot", p2, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Dusk", "--permit-spec", spec_path, "--snapshot", p3, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Night", "--permit-spec", spec_path, "--snapshot", p4, dataset}, &out, &err) == 0);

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

  std::printf("viewer_data_protection_permits metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_data_protection_permits: ALL CHECKS PASSED\n");
  return 0;
}
