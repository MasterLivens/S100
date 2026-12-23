// Offscreen Qt6 Viewer CTest for IHO-S100-UPDATE-REVIEW (S-98 §12.12 + Appendix A).
// Verifies:
//   - Strict CLI validation (exit code 2 + stderr on invalid --update-base,
//     invalid/malformed --manual-updates, missing flag arguments)
//   - --dump-update-review prints deterministic summary to stdout and exits 0
//   - 4 required 1280x800 scenes exported when S100_VIEWER_UPDATE_REVIEW_OUT_DIR is set:
//       1. ur_default_off.png        (default hidden panel, zero overlay, zero regression)
//       2. ur_auto_highlight.png     (--update-review --update-base, clear diff vs scene 1)
//       3. ur_manual_and_notes.png   (--manual-updates --show-archived-updates: Add/Delete/Modify,
//                                     orange Mariner & yellow Manufacturer notes, [Archived] in panel
//                                     excluded from chart; clear diff vs scene 2)
//       4. ur_night_review.png       (--palette Night --update-review ...; Night panel luma < 60)

#include <QCoreApplication>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStringList>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void CHECK(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    ++g_failures;
  }
}

fs::path src_root() {
#ifdef S100_SOURCE_DIR
  return fs::path(S100_SOURCE_DIR);
#else
  return fs::current_path();
#endif
}

void write_file(const fs::path& p, const std::string& content) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary);
  out << content;
}

struct RunResult {
  int exit_code{-1};
  std::string stdout_str;
  std::string stderr_str;
};

RunResult run_viewer(const QString& viewer_bin, const QStringList& args) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  env.insert("QT_OPENGL", "software");
  proc.setProcessEnvironment(env);
  proc.start(viewer_bin, args);
  if (!proc.waitForFinished(60000)) {
    proc.kill();
    return {-1, "", "timeout"};
  }
  return {proc.exitCode(),
          proc.readAllStandardOutput().toStdString(),
          proc.readAllStandardError().toStdString()};
}

std::size_t diff_pixels_in_rect(const QImage& a, const QImage& b, int x0, int y0, int x1, int y1) {
  if (a.isNull() || b.isNull() || a.size() != b.size() || x1 > a.width() || y1 > a.height()) return 0;
  std::size_t diff = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const QRgb ca = a.pixel(x, y);
      const QRgb cb = b.pixel(x, y);
      if (std::abs(qRed(ca) - qRed(cb)) + std::abs(qGreen(ca) - qGreen(cb)) +
              std::abs(qBlue(ca) - qBlue(cb)) > 12) {
        ++diff;
      }
    }
  }
  return diff;
}

double mean_luma_in_rect(const QImage& img, int x0, int y0, int x1, int y1) {
  if (img.isNull() || x1 > img.width() || y1 > img.height()) return 255.0;
  double sum = 0.0;
  std::size_t cnt = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const QRgb c = img.pixel(x, y);
      sum += 0.2126 * qRed(c) + 0.7152 * qGreen(c) + 0.0722 * qBlue(c);
      ++cnt;
    }
  }
  return cnt ? (sum / static_cast<double>(cnt)) : 255.0;
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <s100_viewer_path>\n", argv[0]);
    return 2;
  }
  const QString viewer_bin = QString::fromLocal8Bit(argv[1]);
  const fs::path root = src_root();
  const fs::path cell_updated = root / "testdata/s101/101AA00DS0003.000";
  const fs::path cell_base = root / "testdata/s101/101AA00DS0004.000";
  CHECK(fs::exists(cell_updated), "updated S-101 cell exists");
  CHECK(fs::exists(cell_base), "base S-101 cell exists");

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path tmp = fs::temp_directory_path() / ("s100_viewer_ur_" + std::to_string(stamp));
  fs::remove_all(tmp);
  fs::create_directories(tmp);

  // Manual updates & Mariner/Manufacturer notes inside 101AA00DS0003.000 bbox (lon 61.86..61.96, lat -32.60..-32.51)
  const fs::path manual_file = tmp / "manual_updates.txt";
  write_file(manual_file,
             "# Manual updates & Mariner/Manufacturer notes for viewer_update_review\n"
             "[MANUAL_UPDATE]\n"
             "id=MU-ADD-01\n"
             "action=Add\n"
             "geometry=Point\n"
             "coords=61.900,-32.540\n"
             "feature_code=Wreck\n"
             "source=NtM 2026-14/312\n"
             "entered_by=2nd Officer\n"
             "entered_utc=2026-03-20T08:30:00Z\n"
             "description=New wreck reported\n"
             "archived=false\n"
             "is_non_official=false\n\n"
             "[MANUAL_UPDATE]\n"
             "id=MU-DEL-02\n"
             "action=Delete\n"
             "geometry=Point\n"
             "coords=61.925,-32.545\n"
             "feature_code=BuoyLateral\n"
             "target_feature_id=101\n"
             "source=NtM 2026-14/313\n"
             "entered_by=Master\n"
             "entered_utc=2026-03-20T08:35:00Z\n"
             "description=Buoy temporarily removed\n"
             "archived=false\n"
             "is_non_official=false\n\n"
             "[MANUAL_UPDATE]\n"
             "id=MU-MOD-03\n"
             "action=Modify\n"
             "geometry=Curve\n"
             "coords=61.885,-32.565;61.935,-32.565\n"
             "feature_code=Fairway\n"
             "source=NtM 2026-14/314\n"
             "entered_by=Chief Mate\n"
             "entered_utc=2026-03-20T08:40:00Z\n"
             "description=Channel limit shifted\n"
             "archived=false\n"
             "is_non_official=false\n\n"
             "[MANUAL_UPDATE]\n"
             "id=NO-04\n"
             "action=Add\n"
             "geometry=Point\n"
             "coords=61.915,-32.575\n"
             "feature_code=FishingZone\n"
             "source=Port Circular\n"
             "entered_by=2nd Officer\n"
             "entered_utc=2026-03-20T09:00:00Z\n"
             "description=Local fishing area\n"
             "archived=false\n"
             "is_non_official=true\n\n"
             "[MANUAL_UPDATE]\n"
             "id=MU-ARCH-05\n"
             "action=Delete\n"
             "geometry=Point\n"
             "coords=61.905,-32.555\n"
             "feature_code=Obstruction\n"
             "source=NtM 2026-09/101\n"
             "entered_by=Master\n"
             "entered_utc=2026-02-15T10:00:00Z\n"
             "description=Superseded by official update\n"
             "archived=true\n"
             "is_non_official=false\n\n"
             "[MARINER_NOTE]\n"
             "id=MN-01\n"
             "kind=CautionNote\n"
             "origin=Mariner\n"
             "lon=61.895\n"
             "lat=-32.525\n"
             "text=Strong cross-current near shoal\n"
             "entered_utc=2026-03-20T09:10:00Z\n"
             "archived=false\n\n"
             "[MARINER_NOTE]\n"
             "id=MF-02\n"
             "kind=InformationNote\n"
             "origin=Manufacturer\n"
             "lon=61.930\n"
             "lat=-32.525\n"
             "text=Survey datum advisory\n"
             "entered_utc=2026-03-20T09:15:00Z\n"
             "archived=false\n");

  const fs::path bad_manual = tmp / "bad_manual.txt";
  write_file(bad_manual, "[MANUAL_UPDATE]\nid=BAD\naction=InvalidAction\ncoords=61.9,-32.5\n");

  const QString q_upd = QString::fromStdString(cell_updated.string());
  const QString q_base = QString::fromStdString(cell_base.string());
  const QString q_man = QString::fromStdString(manual_file.string());

  // 1. Strict CLI validation (exit code 2 + stderr)
  {
    auto r = run_viewer(viewer_bin, {q_upd, "--update-base", QString::fromStdString((tmp / "nope.000").string())});
    CHECK(r.exit_code == 2 && !r.stderr_str.empty(), "missing --update-base exits 2 with stderr");

    r = run_viewer(viewer_bin, {q_upd, "--update-base"});
    CHECK(r.exit_code == 2 && !r.stderr_str.empty(), "--update-base without value exits 2");

    r = run_viewer(viewer_bin, {q_upd, "--manual-updates", QString::fromStdString((tmp / "nope.txt").string())});
    CHECK(r.exit_code == 2 && !r.stderr_str.empty(), "missing --manual-updates exits 2 with stderr");

    r = run_viewer(viewer_bin, {q_upd, "--manual-updates", QString::fromStdString(bad_manual.string())});
    CHECK(r.exit_code == 2 && !r.stderr_str.empty(), "malformed --manual-updates exits 2 with stderr");

    r = run_viewer(viewer_bin, {q_upd, "--manual-updates"});
    CHECK(r.exit_code == 2 && !r.stderr_str.empty(), "--manual-updates without value exits 2");
  }

  // 2. --dump-update-review prints deterministic summary to stdout and exits 0
  {
    auto r = run_viewer(viewer_bin, {q_upd, "--update-review", "--update-base", q_base,
                                     "--manual-updates", q_man, "--dump-update-review"});
    CHECK(r.exit_code == 0, "--dump-update-review exits 0");
    CHECK(r.stdout_str.find("=== Update Review (S-98") != std::string::npos, "dump header present");
    CHECK(r.stdout_str.find("Automatic Update Review:") != std::string::npos, "auto diff section present");
    CHECK(r.stdout_str.find("MU-ADD-01") != std::string::npos &&
              r.stdout_str.find("[Non-Official] NO-04") != std::string::npos,
          "active manual + non-official present in dump");
    CHECK(r.stdout_str.find("MU-ARCH-05") == std::string::npos,
          "archived item omitted without --show-archived-updates");
    CHECK(r.stdout_str.find("Mariner [Orange]") != std::string::npos &&
              r.stdout_str.find("Manufacturer [Yellow]") != std::string::npos,
          "Mariner Orange & Manufacturer Yellow notes present in dump");

    auto r_arch = run_viewer(viewer_bin, {q_upd, "--manual-updates", q_man,
                                          "--show-archived-updates", "--dump-update-review"});
    CHECK(r_arch.exit_code == 0 && r_arch.stdout_str.find("[Archived] [Manual] MU-ARCH-05") != std::string::npos,
          "--show-archived-updates includes [Archived] item in dump");
  }

  // 3. Export 4 required 1280x800 scenes
  fs::path out_dir = tmp / "shots";
  if (const char* env_dir = std::getenv("S100_VIEWER_UPDATE_REVIEW_OUT_DIR");
      env_dir && env_dir[0] != '\0') {
    out_dir = fs::path(env_dir);
  }
  fs::create_directories(out_dir);

  const fs::path p1 = out_dir / "ur_default_off.png";
  const fs::path p2 = out_dir / "ur_auto_highlight.png";
  const fs::path p3 = out_dir / "ur_manual_and_notes.png";
  const fs::path p4 = out_dir / "ur_night_review.png";

  auto s1 = run_viewer(viewer_bin, {q_upd, "--snapshot", QString::fromStdString(p1.string())});
  CHECK(s1.exit_code == 0, "scene 1 default off exits 0");

  auto s2 = run_viewer(viewer_bin, {q_upd, "--update-review", "--update-base", q_base,
                                    "--snapshot", QString::fromStdString(p2.string())});
  CHECK(s2.exit_code == 0, "scene 2 auto highlight exits 0");

  auto s3 = run_viewer(viewer_bin, {q_upd, "--manual-updates", q_man, "--show-archived-updates",
                                    "--snapshot", QString::fromStdString(p3.string())});
  CHECK(s3.exit_code == 0, "scene 3 manual and notes exits 0");

  auto s4 = run_viewer(viewer_bin, {q_upd, "--palette", "Night", "--update-review",
                                    "--update-base", q_base, "--manual-updates", q_man,
                                    "--show-archived-updates",
                                    "--snapshot", QString::fromStdString(p4.string())});
  CHECK(s4.exit_code == 0, "scene 4 night review exits 0");

  const QImage img1(QString::fromStdString(p1.string()));
  const QImage img2(QString::fromStdString(p2.string()));
  const QImage img3(QString::fromStdString(p3.string()));
  const QImage img4(QString::fromStdString(p4.string()));

  CHECK(!img1.isNull() && img1.width() == 1280 && img1.height() == 800, "scene 1 is 1280x800");
  CHECK(!img2.isNull() && img2.width() == 1280 && img2.height() == 800, "scene 2 is 1280x800");
  CHECK(!img3.isNull() && img3.width() == 1280 && img3.height() == 800, "scene 3 is 1280x800");
  CHECK(!img4.isNull() && img4.width() == 1280 && img4.height() == 800, "scene 4 is 1280x800");

  const std::size_t diff12_panel = diff_pixels_in_rect(img1, img2, 960, 40, 1275, 760);
  const std::size_t diff12_chart = diff_pixels_in_rect(img1, img2, 260, 50, 950, 740);
  const std::size_t diff23_panel = diff_pixels_in_rect(img2, img3, 960, 40, 1275, 760);
  const std::size_t diff23_chart = diff_pixels_in_rect(img2, img3, 260, 50, 950, 740);
  const double night_panel_luma = mean_luma_in_rect(img4, 965, 45, 1275, 755);

  CHECK(diff12_panel > 5000 && diff12_chart > 200, "scene 2 differs clearly from scene 1 (panel + chart)");
  CHECK(diff23_panel > 2000 && diff23_chart > 200, "scene 3 differs clearly from scene 2 (panel + chart)");
  CHECK(night_panel_luma < 60.0, "scene 4 Night panel mean luma < 60");

  std::fprintf(stdout,
               "viewer_update_review: diff12_panel=%zu diff12_chart=%zu diff23_panel=%zu diff23_chart=%zu night_panel_luma=%.2f\n",
               diff12_panel, diff12_chart, diff23_panel, diff23_chart, night_panel_luma);

  std::error_code ec;
  fs::remove_all(tmp, ec);

  if (g_failures > 0) {
    std::fprintf(stderr, "viewer_update_review: %d failure(s)\n", g_failures);
    return 1;
  }
  std::fprintf(stdout, "viewer_update_review: ALL CHECKS PASSED\n");
  return 0;
}
