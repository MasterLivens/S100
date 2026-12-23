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
  const QString spec_path = tmp_dir.filePath(QStringLiteral("language_scenario.ini"));
  {
    QFile f(spec_path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Text), "open scenario ini for write");
    const QByteArray utf8_ini =
        "# S-98 §10.2 Multilingual Language Selection Scenario\n"
        "[config]\n"
        "preferred_languages = sms, smn, zho\n"
        "national_language = true\n\n"
        "[feature]\n"
        "id = F_ISLAND\n"
        "product = S-101\n"
        "class = IslandGroup\n"
        "name = fin|1|Turvesaaret\n"
        "name = smn|2|Lav\xC5\x8B" "esuolluuh\n"
        "name = sms|2|L\xC3\xA2u'\xC5\x8B\xC5\x8B" "su\xC3\xB5llu\n"
        "name = eng|3|Legacy Ref\n"
        "info = eng|Notice|Rocky archipelago.\n"
        "info = zho|\xE6\x8F\x90\xE7\xA4\xBA|\xE7\xA4\x81\xE7\x9F\xB3\xE7\xBE\xA4\xE5\xB2\x9B\n\n"
        "[feature]\n"
        "id = F_LIGHT\n"
        "product = S-101\n"
        "class = LightAllAround\n"
        "name = fin|1|Rannikkovalo\n"
        "name = swe|2|Kustfyr\n\n"
        "[feature]\n"
        "id = F_WARN\n"
        "product = S-124\n"
        "class = NavigationalWarning\n"
        "name = eng|2|Dredging Zone\n"
        "info = eng|NavWarn|Active dredging.\n\n"
        "[feature]\n"
        "id = F_S57\n"
        "product = S-57\n"
        "class = SeaArea\n"
        "s57_default_name = East Channel\n"
        "s57_national_name = \xE4\xB8\x9C\xE8\x88\xAA\xE9\x81\x93\n\n"
        "[feature]\n"
        "id = F_HIST\n"
        "product = S-101\n"
        "class = Landmark\n"
        "name = eng|3|Pick-Only Historic\n";
    f.write(utf8_ini);
  }

  // 1. CLI --dump-language (default from spec + --preferred-languages override)
  {
    const RunResult rr = run_viewer(viewer_bin,
                                    {QStringLiteral("--language-spec"), spec_path,
                                     QStringLiteral("--dump-language")});
    CHECK(rr.exit_code == 0, "--dump-language exits 0");
    CHECK(rr.out.contains(QStringLiteral("PreferredLanguage: sms, smn, zho")), "dump has preferred list");
    CHECK(rr.out.contains(QStringLiteral("PREF_MATCH")), "dump has PREF_MATCH");
    CHECK(rr.out.contains(QStringLiteral("USAGE1")), "dump has USAGE1");
    CHECK(rr.out.contains(QStringLiteral("FALLBACK")), "dump has FALLBACK");
    CHECK(rr.out.contains(QStringLiteral("S57_NAT")), "dump has S57_NAT");
    CHECK(rr.out.contains(QStringLiteral("SUPP")), "dump has SUPP");

    const RunResult rr_ov = run_viewer(viewer_bin,
                                       {QStringLiteral("--language-spec"), spec_path,
                                        QStringLiteral("--preferred-languages"), QStringLiteral("smn,sms"),
                                        QStringLiteral("--dump-language")});
    CHECK(rr_ov.exit_code == 0, "--preferred-languages override exits 0");
    CHECK(rr_ov.out.contains(QStringLiteral("PreferredLanguage: smn, sms")), "override list applied");
    CHECK(rr_ov.out.contains(QString::fromUtf8("Lav\xC5\x8B" "esuolluuh")), "override resolves Inari Sami");

    const RunResult rr_empty = run_viewer(viewer_bin,
                                          {QStringLiteral("--language-spec"), spec_path,
                                           QStringLiteral("--preferred-languages"), QStringLiteral(""),
                                           QStringLiteral("--dump-language")});
    CHECK(rr_empty.exit_code == 0, "--preferred-languages empty string exits 0");
    CHECK(rr_empty.out.contains(QStringLiteral("PreferredLanguage: (none)")), "empty override clears list");
    CHECK(rr_empty.out.contains(QStringLiteral("Turvesaaret")), "empty override falls back to Turvesaaret");
  }

  // 2. CLI error paths -> stderr + exit 2
  {
    const RunResult rr_no_arg = run_viewer(viewer_bin, {QStringLiteral("--language-spec")});
    CHECK(rr_no_arg.exit_code == 2 && !rr_no_arg.err.isEmpty(),
          "--language-spec without arg exits 2 with stderr");

    const RunResult rr_no_pref = run_viewer(viewer_bin, {QStringLiteral("--preferred-languages")});
    CHECK(rr_no_pref.exit_code == 2 && !rr_no_pref.err.isEmpty(),
          "--preferred-languages without arg exits 2 with stderr");

    const RunResult rr_missing = run_viewer(
        viewer_bin, {QStringLiteral("--language-spec"), tmp_dir.filePath(QStringLiteral("missing.ini")),
                     QStringLiteral("--dump-language")});
    CHECK(rr_missing.exit_code == 2 && !rr_missing.err.isEmpty(),
          "--language-spec missing file exits 2 with stderr");
  }

  // 3. 4-scene 1280x800 offscreen screenshots + luminance gate
  const QString env_out = qEnvironmentVariable("S100_VIEWER_LANGUAGE_OUT_DIR");
  const QString out_dir = env_out.isEmpty() ? tmp_dir.path() : env_out;
  QDir().mkpath(out_dir);

  const QString img1_path = QDir(out_dir).filePath(QStringLiteral("lang_default_off.png"));
  const QString img2_path = QDir(out_dir).filePath(QStringLiteral("lang_day_panel.png"));
  const QString img3_path = QDir(out_dir).filePath(QStringLiteral("lang_dusk_panel.png"));
  const QString img4_path = QDir(out_dir).filePath(QStringLiteral("lang_night_panel.png"));

  const RunResult r1 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Day"),
                                               QStringLiteral("--snapshot"), img1_path});
  const RunResult r2 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Day"),
                                               QStringLiteral("--language-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img2_path});
  const RunResult r3 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Dusk"),
                                               QStringLiteral("--language-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img3_path});
  const RunResult r4 = run_viewer(viewer_bin, {cell, QStringLiteral("--pc"), pc,
                                               QStringLiteral("--palette"), QStringLiteral("Night"),
                                               QStringLiteral("--language-spec"), spec_path,
                                               QStringLiteral("--snapshot"), img4_path});

  CHECK(r1.exit_code == 0, "scene 1 default off exit 0");
  CHECK(r2.exit_code == 0, "scene 2 day panel exit 0");
  CHECK(r3.exit_code == 0, "scene 3 dusk panel exit 0");
  CHECK(r4.exit_code == 0, "scene 4 night panel exit 0");

  QImage img1(img1_path), img2(img2_path), img3(img3_path), img4(img4_path);
  CHECK(!img1.isNull() && img1.width() == 1280 && img1.height() == 800, "lang_default_off 1280x800");
  CHECK(!img2.isNull() && img2.width() == 1280 && img2.height() == 800, "lang_day_panel 1280x800");
  CHECK(!img3.isNull() && img3.width() == 1280 && img3.height() == 800, "lang_dusk_panel 1280x800");
  CHECK(!img4.isNull() && img4.width() == 1280 && img4.height() == 800, "lang_night_panel 1280x800");

  const long long diff12 = count_diff_pixels(img1, img2);
  const long long diff23 = count_diff_pixels(img2, img3);
  const long long diff34 = count_diff_pixels(img3, img4);
  const double day_luma = right_panel_luma(img2);
  const double dusk_luma = right_panel_luma(img3);
  const double night_luma = right_panel_luma(img4);

  std::cout << "viewer_language_selection metrics: diff12=" << diff12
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
  std::cout << "viewer_language_selection: ALL CHECKS PASSED\n";
  return 0;
}
