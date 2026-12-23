#include <QDir>
#include <QImage>
#include <QPainter>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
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

void write_text(const fs::path& p, const std::string& txt) {
  fs::create_directories(p.parent_path());
  std::ofstream ofs(p, std::ios::binary);
  ofs.write(txt.data(), static_cast<std::streamsize>(txt.size()));
}

struct RunResult {
  int exit_code = -1;
  QString stdout_text;
  QString stderr_text;
  bool finished = false;
};

RunResult run_viewer(const QString& viewer_exe, const QStringList& args) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("QT_QPA_PLATFORM", "offscreen");
  env.insert("QT_OPENGL", "software");
  proc.setProcessEnvironment(env);
  proc.start(viewer_exe, args);
  RunResult res;
  if (!proc.waitForStarted(15000)) return res;
  res.finished = proc.waitForFinished(60000);
  if (res.finished) {
    res.exit_code = proc.exitCode();
    res.stdout_text = QString::fromUtf8(proc.readAllStandardOutput());
    res.stderr_text = QString::fromUtf8(proc.readAllStandardError());
  }
  return res;
}

long long count_diff_pixels(const QImage& a, const QImage& b, int x0, int x1) {
  if (a.size() != b.size()) return -1;
  const int w = a.width();
  const int h = a.height();
  const int xs = std::max(0, x0);
  const int xe = std::min(w, x1);
  long long diff = 0;
  for (int y = 0; y < h; ++y) {
    for (int x = xs; x < xe; ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++diff;
    }
  }
  return diff;
}

double mean_luma_region(const QImage& img, int x0, int y0, int x1, int y1) {
  const int xs = std::max(0, x0);
  const int ys = std::max(0, y0);
  const int xe = std::min(img.width(), x1);
  const int ye = std::min(img.height(), y1);
  double sum = 0.0;
  long long cnt = 0;
  for (int y = ys; y < ye; ++y) {
    for (int x = xs; x < xe; ++x) {
      const QRgb px = img.pixel(x, y);
      sum += 0.2126 * qRed(px) + 0.7152 * qGreen(px) + 0.0722 * qBlue(px);
      ++cnt;
    }
  }
  return cnt > 0 ? sum / static_cast<double>(cnt) : 255.0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "usage: s100_viewer_support_files_tests <viewer_exe>\n";
    return 2;
  }
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);
  const QString cell =
      QString::fromStdString((src_root() / "testdata/s101/101AA00DS0008.000").string());
  const QString pc =
      QString::fromStdString((src_root() / "catalogues/S-101/PC_2.0.0").string());

  // Build offline synthetic minimal exchange set with CATALOG.XML, TXT_UTF-8,
  // and a bright white-background diagram graphic.
  QTemporaryDir ex_tmp;
  const fs::path ex_dir(ex_tmp.path().toStdString());
  write_text(ex_dir / "SupportFiles/PILOT_NOTES.TXT",
             "S-101 Harbour Pilotage Notice\n"
             "Berth 4 vertical clearance: 30.0 m.\n"
             "Report to VTS on VHF Ch 12 prior to transit.\n");

  // High-brightness white-background diagram (300x180)
  {
    fs::create_directories(ex_dir / "SupportFiles");
    QImage diag(300, 180, QImage::Format_ARGB32);
    diag.fill(QColor(255, 255, 255));
    QPainter p(&diag);
    p.setPen(QPen(QColor(20, 40, 120), 4));
    p.drawRect(12, 12, 276, 156);
    p.setBrush(QColor(245, 248, 255));
    p.drawRect(30, 50, 240, 90);
    p.setPen(QPen(QColor(180, 20, 20), 3));
    p.drawLine(30, 140, 270, 50);
    p.end();
    const QString png_path =
        QString::fromStdString((ex_dir / "SupportFiles/BRIDGE_DIAGRAM.PNG").string());
    check(diag.save(png_path, "PNG"), "save synthetic bright diagram PNG");
  }

  write_text(ex_dir / "CATALOG.XML", R"(<?xml version="1.0" encoding="UTF-8"?>
<S100XC:S100_ExchangeCatalogue xmlns:S100XC="http://www.iho.int/s100/xc/5.2">
  <S100XC:supportFiles>
    <S100XC:S100_SupportFileDiscoveryMetadata>
      <S100XC:fileName>SupportFiles/PILOT_NOTES.TXT</S100XC:fileName>
      <S100XC:revisionStatus>new</S100XC:revisionStatus>
      <S100XC:editionNumber>1</S100XC:editionNumber>
      <S100XC:issueDate>2026-12-23</S100XC:issueDate>
      <S100XC:dataType>TXT_UTF-8</S100XC:dataType>
      <S100XC:supportedResource>101AA00DS0008.000</S100XC:supportedResource>
    </S100XC:S100_SupportFileDiscoveryMetadata>
    <S100XC:S100_SupportFileDiscoveryMetadata>
      <S100XC:fileName>SupportFiles/BRIDGE_DIAGRAM.PNG</S100XC:fileName>
      <S100XC:revisionStatus>new</S100XC:revisionStatus>
      <S100XC:editionNumber>1</S100XC:editionNumber>
      <S100XC:issueDate>2026-12-23</S100XC:issueDate>
      <S100XC:dataType>other</S100XC:dataType>
      <S100XC:supportedResource>101AA00DS0008.000</S100XC:supportedResource>
    </S100XC:S100_SupportFileDiscoveryMetadata>
  </S100XC:supportFiles>
</S100XC:S100_ExchangeCatalogue>
)");

  const QString cat_arg = QString::fromStdString(ex_dir.string());

  // 1) Invalid/missing --support-catalog exits 2 with stderr.
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--support-catalog", "/nonexistent/path/xyz"});
    check(r.finished && r.exit_code == 2,
          "invalid --support-catalog exits 2 (got " + std::to_string(r.exit_code) + ")");
    check(!r.stderr_text.isEmpty(), "invalid --support-catalog writes stderr");
  }
  {
    const auto r = run_viewer(viewer_exe, {cell, "--pc", pc, "--support-catalog"});
    check(r.finished && r.exit_code == 2,
          "missing --support-catalog value exits 2 (got " + std::to_string(r.exit_code) + ")");
    check(!r.stderr_text.isEmpty(), "missing --support-catalog value writes stderr");
  }

  // 2) --dump-support-files prints deterministic summary to stdout and exits 0.
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--support-catalog", cat_arg,
                               "--dump-support-files"});
    check(r.finished && r.exit_code == 0,
          "--dump-support-files exits 0 (got " + std::to_string(r.exit_code) + ")");
    check(r.stdout_text.contains("Support Files (S-98"),
          "--dump-support-files header present");
    check(r.stdout_text.contains("PILOT_NOTES.TXT"),
          "--dump-support-files lists PILOT_NOTES.TXT");
    check(r.stdout_text.contains("BRIDGE_DIAGRAM.PNG"),
          "--dump-support-files lists BRIDGE_DIAGRAM.PNG");
  }

  // 3) 4-scene 1280x800 screenshot gate.
  QTemporaryDir out_tmp;
  QString out_dir = out_tmp.path();
  if (const char* env_dir = std::getenv("S100_VIEWER_SUPPORT_FILES_OUT_DIR")) {
    if (*env_dir) {
      out_dir = QString::fromLocal8Bit(env_dir);
      QDir().mkpath(out_dir);
    }
  }

  const QString p1 = out_dir + "/sf_default_off.png";
  const QString p2 = out_dir + "/sf_day_text.png";
  const QString p3 = out_dir + "/sf_dusk_graphic.png";
  const QString p4 = out_dir + "/sf_night_graphic.png";

  // Scene 1: default off
  {
    const auto r = run_viewer(viewer_exe, {cell, "--pc", pc, "--palette", "Day", "--snapshot", p1});
    check(r.finished && r.exit_code == 0, "scene 1 default off exits 0");
  }
  // Scene 2: Day text support file
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Day",
                               "--support-catalog", cat_arg,
                               "--support-file", "PILOT_NOTES.TXT",
                               "--snapshot", p2});
    check(r.finished && r.exit_code == 0, "scene 2 Day text exits 0");
  }
  // Scene 3: Dusk graphic support file
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Dusk",
                               "--support-catalog", cat_arg,
                               "--support-file", "BRIDGE_DIAGRAM.PNG",
                               "--snapshot", p3});
    check(r.finished && r.exit_code == 0, "scene 3 Dusk graphic exits 0");
  }
  // Scene 4: Night graphic support file
  {
    const auto r = run_viewer(viewer_exe,
                              {cell, "--pc", pc, "--palette", "Night",
                               "--support-catalog", cat_arg,
                               "--support-file", "BRIDGE_DIAGRAM.PNG",
                               "--snapshot", p4});
    check(r.finished && r.exit_code == 0, "scene 4 Night graphic exits 0");
  }

  const QImage img1(p1);
  const QImage img2(p2);
  const QImage img3(p3);
  const QImage img4(p4);
  check(!img1.isNull() && img1.width() == 1280 && img1.height() == 800,
        "sf_default_off.png is 1280x800");
  check(!img2.isNull() && img2.width() == 1280 && img2.height() == 800,
        "sf_day_text.png is 1280x800");
  check(!img3.isNull() && img3.width() == 1280 && img3.height() == 800,
        "sf_dusk_graphic.png is 1280x800");
  check(!img4.isNull() && img4.width() == 1280 && img4.height() == 800,
        "sf_night_graphic.png is 1280x800");

  if (!img1.isNull() && !img2.isNull() && !img3.isNull() && !img4.isNull()) {
    const long long diff12 = count_diff_pixels(img1, img2, 950, 1280);
    const long long diff23 = count_diff_pixels(img2, img3, 950, 1280);
    const long long diff34 = count_diff_pixels(img3, img4, 950, 1280);
    const double dusk_preview_luma = mean_luma_region(img3, 970, 80, 1270, 260);
    const double night_preview_luma = mean_luma_region(img4, 970, 80, 1270, 260);
    const double night_panel_luma = mean_luma_region(img4, 960, 50, 1275, 760);

    std::printf(
        "viewer_support_files: diff12=%lld diff23=%lld diff34=%lld "
        "dusk_preview_luma=%.2f night_preview_luma=%.2f night_panel_luma=%.2f\n",
        diff12, diff23, diff34, dusk_preview_luma, night_preview_luma, night_panel_luma);
    check(diff12 > 20000, "diff12 > 20000 (Day text panel differs from default off)");
    check(diff23 > 20000, "diff23 > 20000 (Dusk graphic differs from Day text)");
    check(diff34 > 20000, "diff34 > 20000 (Night graphic differs from Dusk graphic)");
    check(night_panel_luma < 60.0, "Night right-side panel mean luma < 60");
    check(night_preview_luma < dusk_preview_luma * 0.5,
          "Night graphic preview luma strictly attenuated below Dusk");
  }

  if (g_failures > 0) {
    std::cerr << "viewer_support_files: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "viewer_support_files: ALL CHECKS PASSED\n";
  return 0;
}
