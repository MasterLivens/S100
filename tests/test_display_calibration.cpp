#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <set>
#include <string>

#include "s100/display_calibration.hpp"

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

}  // namespace

int main() {
  const fs::path pc_root = src_root() / "catalogues/S-101/PC_2.0.0";
  const fs::path cp_xml = pc_root / "ColorProfiles/colorProfile.xml";

  // 1) Exact S-98 §19.6.2 20-square matrix verification.
  const auto& squares = s100::colour_differentiation_squares();
  check(squares.size() == 20, "exactly 20 colour differentiation squares");

  std::set<int> nums;
  std::map<std::string, int> bg_counts;
  std::map<std::string, int> fg_counts;
  for (std::size_t i = 0; i < squares.size(); ++i) {
    const auto& s = squares[i];
    check(s.number == static_cast<int>(i + 1), "sequential square numbering 1..20");
    check(s.row == static_cast<int>(i / 5), "5x4 row index");
    check(s.col == static_cast<int>(i % 5), "5x4 col index");
    nums.insert(s.number);
    bg_counts[s.bg_token]++;
    fg_counts[s.fg_token]++;
  }
  check(nums.size() == 20, "unique square numbers 1..20");
  check(bg_counts.size() == 4, "exactly 4 background tokens");
  check(bg_counts["DEPVS"] == 6, "DEPVS count == 6");
  check(bg_counts["DEPDW"] == 6, "DEPDW count == 6");
  check(bg_counts["LANDA"] == 3, "LANDA count == 3");
  check(bg_counts["NODTA"] == 5, "NODTA count == 5");
  check(fg_counts.size() == 6, "exactly 6 foreground tokens");
  check(fg_counts["DEPSC"] == 3, "DEPSC count == 3");
  check(fg_counts["NINFO"] == 4, "NINFO count == 4");
  check(fg_counts["ADINF"] == 3, "ADINF count == 3");
  check(fg_counts["TRFCD"] == 3, "TRFCD count == 3");
  check(fg_counts["RADLO"] == 4, "RADLO count == 4");
  check(fg_counts["RESBL"] == 3, "RESBL count == 3");

  // 2) Load official colorProfile.xml directly & via PC root.
  s100::ColorProfile cp_direct;
  s100::LoadError err;
  check(s100::load_color_profile(cp_xml, cp_direct, &err),
        "load_color_profile direct: " + err.message);
  check(cp_direct.palettes.count("Day") == 1, "Day palette present");
  check(cp_direct.palettes.count("Dusk") == 1, "Dusk palette present");
  check(cp_direct.palettes.count("Night") == 1, "Night palette present");

  s100::ColorProfile cp_pc;
  check(s100::load_color_profile_for_pc(pc_root, cp_pc, &err),
        "load_color_profile_for_pc: " + err.message);
  check(cp_pc.palettes.size() >= 3, "PC color profile has >= 3 palettes");

  // Check CIE xyL & distinct Day/Dusk/Night sRGBs.
  const auto* day_depvs = cp_pc.find_color("Day", "DEPVS");
  const auto* dusk_depvs = cp_pc.find_color("Dusk", "DEPVS");
  const auto* night_depvs = cp_pc.find_color("Night", "DEPVS");
  check(day_depvs && dusk_depvs && night_depvs, "DEPVS exists in Day/Dusk/Night");
  if (day_depvs && dusk_depvs && night_depvs) {
    check(day_depvs->cie.has_value(), "Day DEPVS has CIE xyL");
    check(dusk_depvs->cie.has_value(), "Dusk DEPVS has CIE xyL");
    check(night_depvs->cie.has_value(), "Night DEPVS has CIE xyL");
    check(day_depvs->srgb != dusk_depvs->srgb, "Day DEPVS != Dusk DEPVS");
    check(dusk_depvs->srgb != night_depvs->srgb, "Dusk DEPVS != Night DEPVS");
    check(day_depvs->srgb != night_depvs->srgb, "Day DEPVS != Night DEPVS");
  }

  // Missing palette returns error cleanly.
  s100::DisplayCalibrationReport bad_rep;
  check(!s100::build_display_calibration_report(pc_root, "BogusPalette", 96.0, bad_rep, &err),
        "invalid palette fails cleanly");

  // 3) Full calibration report across Day, Dusk, and Night.
  std::string day_text, dusk_text, night_text;
  for (const std::string& pal : {"Day", "Dusk", "Night"}) {
    s100::DisplayCalibrationReport rep;
    check(s100::build_display_calibration_report(pc_root, pal, 96.0, rep, &err),
          "build_display_calibration_report(" + pal + "): " + err.message);
    check(rep.product_id == "S-101", pal + " product_id == S-101");
    check(rep.pc_version == "2.0.0", pal + " pc_version == 2.0.0");
    check(rep.palette_name == pal, pal + " canonical palette name");
    check(rep.squares.size() == 20, pal + " has 20 squares");
    check(rep.distinguishable_count == 20, pal + " all 20 squares distinguishable");
    for (const auto& sq : rep.squares) {
      check(sq.bg_found && sq.fg_found, pal + " sq#" + std::to_string(sq.spec.number) + " tokens found");
      check(sq.srgb_distance > 0.0, pal + " sq#" + std::to_string(sq.spec.number) + " non-zero separation");
    }

    // BLKADJ01 & BKAJ1/BKAJ2 checks.
    check(rep.blkadj.svg_exists, pal + " BLKADJ01.svg exists");
    check(rep.blkadj.bkaj1_found && rep.blkadj.bkaj2_found, pal + " BKAJ1 & BKAJ2 found");
    check(rep.blkadj.contrast_ok, pal + " BKAJ2 vs BKAJ1 contrast OK");
    check(std::fabs(rep.blkadj.outer_px - (20.0 / 25.4) * 96.0) < 1e-6,
          pal + " BLKADJ01 outer 20mm @96dpi");
    check(std::fabs(rep.blkadj.inner_px - (12.0 / 25.4) * 96.0) < 1e-6,
          pal + " BLKADJ01 inner 12mm @96dpi");

    // CHKSYM01 checks.
    check(rep.chksym.svg_exists, pal + " CHKSYM01.svg exists");
    check(rep.chksym.chblk_found && rep.chksym.outlw_found, pal + " CHBLK & OUTLW found");
    check(std::fabs(rep.chksym.size_px - (5.0 / 25.4) * 96.0) < 1e-6,
          pal + " CHKSYM01 5mm @96dpi");
    check(rep.chksym.diagonal_px >= 2.0, pal + " diagonal min 2px floor");
    check(rep.all_checks_ok, pal + " all_checks_ok == true");

    const std::string txt = s100::format_display_calibration_text(rep);
    check(txt.find("Display Calibration (S-98") != std::string::npos, pal + " header present");
    check(txt.find("BLKADJ01") != std::string::npos, pal + " BLKADJ01 line present");
    check(txt.find("CHKSYM01") != std::string::npos, pal + " CHKSYM01 line present");
    check(txt.find("20/20 distinguishable") != std::string::npos, pal + " 20/20 summary present");
    check(txt == s100::format_display_calibration_text(rep), pal + " deterministic output");

    if (pal == "Day") day_text = txt;
    if (pal == "Dusk") dusk_text = txt;
    if (pal == "Night") night_text = txt;
  }

  check(day_text != dusk_text, "Day and Dusk calibration reports differ");
  check(dusk_text != night_text, "Dusk and Night calibration reports differ");

  // 4) Verify low-DPI diagonal 2px floor (at 50 DPI, 0.64mm = 1.26px -> clamped to 2.0px).
  s100::DisplayCalibrationReport low_dpi_rep;
  check(s100::build_display_calibration_report(pc_root, "Day", 50.0, low_dpi_rep, &err),
        "low DPI report");
  check(std::fabs(low_dpi_rep.chksym.diagonal_px - 2.0) < 1e-9,
        "0.64mm diagonal clamped to min 2.0px at 50 DPI");

  if (g_failures > 0) {
    std::cerr << "s100_display_calibration: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "s100_display_calibration: ALL CHECKS PASSED\n";
  return 0;
}
