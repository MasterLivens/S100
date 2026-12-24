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
  const QString out_dir_env = qEnvironmentVariable("S100_VIEWER_CRS_OUT_DIR");
  const QString shot_dir = out_dir_env.isEmpty() ? tmp.path() : out_dir_env;
  QDir().mkpath(shot_dir);

  const QString spec_path = tmp.path() + "/crs_spec.ini";
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream ts(&f);
    ts << "[prime_meridian.pm0]\ncode = 8901\ngreenwich_longitude = 0.0\n\n"
       << "[ellipsoid.wgs84]\ncode = 7030\nsemi_major_axis = 6378137.0\ninverse_flattening = 298.257223563\n\n"
       << "[datum.d_wgs84]\ncode = 6326\nkind = Geodetic\nscopes = Navigation\n"
       << "ellipsoid_id = wgs84\nprime_meridian_id = pm0\ndomain_of_validity = World\n\n"
       << "[datum.d_lat]\ncode = 1027\nkind = Vertical\nscopes = Hydrography\ndomain_of_validity = World\n\n"
       << "[cs.ell2d]\ncode = 6422\nkind = Ellipsoidal\n"
       << "[axis.lat]\ncs = ell2d\ncode = Lat\nabbrev = lat\nunit = deg\ndirection = North\nmin_value = -90\nmax_value = 90\nrange_meaning = Exact\n"
       << "[axis.lon]\ncs = ell2d\ncode = Lon\nabbrev = lon\nunit = deg\ndirection = East\nmin_value = -180\nmax_value = 180\nrange_meaning = WrapAround\n\n"
       << "[cs.vert1d]\ncode = 6498\nkind = Vertical\n"
       << "[axis.depth]\ncs = vert1d\ncode = Depth\nabbrev = D\nunit = m\ndirection = Down\n\n"
       << "[crs.WGS84]\ncode = 4326\nkind = Geodetic\ncs_id = ell2d\ndatum_id = d_wgs84\ndomain_of_validity = World\n"
       << "[crs.LAT]\ncode = 5861\nkind = Vertical\ncs_id = vert1d\ndatum_id = d_lat\ndomain_of_validity = World\n"
       << "[crs.COMP]\ncode = S100-C1\nkind = Compound\ncomponent_crs_ids = WGS84, LAT\ndomain_of_validity = World\n";
  }

  // CLI error checks -> exit 2
  {
    QString out, err;
    CHECK(run_viewer(viewer, {"--dump-crs"}, &out, &err) == 2);
    CHECK(!err.isEmpty());
    CHECK(run_viewer(viewer, {"--crs-spec", tmp.path() + "/missing.ini", "--dump-crs"}, &out, &err) == 2);
    CHECK(!err.isEmpty());
  }

  // CLI --dump-crs -> exit 0
  {
    QString out, err;
    CHECK(run_viewer(viewer, {"--crs-spec", spec_path, "--dump-crs"}, &out, &err) == 0);
    CHECK(out.contains("verdict=VALID"));
    CHECK(out.contains("CompoundCRS"));
  }

  // 4-scene screenshots
  const QString p1 = shot_dir + "/crs_default_off.png";
  const QString p2 = shot_dir + "/crs_day_panel.png";
  const QString p3 = shot_dir + "/crs_dusk_panel.png";
  const QString p4 = shot_dir + "/crs_night_panel.png";

  QString out, err;
  CHECK(run_viewer(viewer, {"--palette", "Day", "--snapshot", p1, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Day", "--crs-spec", spec_path, "--snapshot", p2, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Dusk", "--crs-spec", spec_path, "--snapshot", p3, dataset}, &out, &err) == 0);
  CHECK(run_viewer(viewer, {"--palette", "Night", "--crs-spec", spec_path, "--snapshot", p4, dataset}, &out, &err) == 0);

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

  std::printf("viewer_crs metrics: diff12=%d diff23=%d diff34=%d "
              "day_panel_luma=%.3f dusk_panel_luma=%.3f night_panel_luma=%.3f\n",
              diff12, diff23, diff34, day_luma, dusk_luma, night_luma);

  CHECK(diff12 > 0);
  CHECK(diff23 > 0);
  CHECK(diff34 > 0);
  CHECK(dusk_luma < day_luma - 20.0);
  CHECK(night_luma < dusk_luma);
  CHECK(night_luma < 60.0);

  std::printf("viewer_crs: ALL CHECKS PASSED\n");
  return 0;
}
