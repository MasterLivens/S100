#include "s100/mode_orientation_bars.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

bool has_issue(const s100::ModeOrientationBarsReport& r,
               s100::MobIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  using namespace s100;

  // 1. Direct helper tests
  check(resolve_expected_mob_bar(25000) == MobBarKind::ScaleBar, "1:25k -> ScaleBar");
  check(resolve_expected_mob_bar(80000) == MobBarKind::ScaleBar, "1:80k default -> ScaleBar");
  check(resolve_expected_mob_bar(300000) == MobBarKind::LatitudeBar, "1:300k -> LatitudeBar");

  // 2. Builtin S-164 §4.1-§4.3 reference suite (7 + 1 cases)
  {
    const MobScenario sc = builtin_s164_mode_orientation_bars_scenario();
    check(sc.cases.size() == 8, "builtin suite has 8 cases");
    const auto rep = evaluate_mode_orientation_bars(sc);
    check(rep.verdict == MobVerdict::Warning, "builtin suite verdict is Warning");
    check(rep.invalid_count == 0, "builtin suite has 0 invalids");
    check(rep.warning_count == 3, "builtin suite has 3 frozen warnings");
    check(rep.scale_bar_count == 6, "builtin suite scale_bar_count == 6");
    check(rep.latitude_bar_count == 2, "builtin suite latitude_bar_count == 2");
    check(rep.no_enc_case_count == 1, "builtin suite no_enc_case_count == 1");
    check(rep.non_north_up_count == 2, "builtin suite non_north_up_count == 2");
    check(has_issue(rep, MobIssueSeverity::Warning, "NoEncCoverageWarning"), "NoEncCoverageWarning");
    check(has_issue(rep, MobIssueSeverity::Warning, "NonNorthUpPresentationActive"), "NonNorthUpPresentationActive");
    check(has_issue(rep, MobIssueSeverity::Warning, "ScaleThresholdBoundary80k"), "ScaleThresholdBoundary80k");

    const std::string text = format_mode_orientation_bars_summary(rep);
    check(text.find("S-164 Mode, Orientation & Bars Report") != std::string::npos, "summary title");
  }

  // 3. Clean Valid scenario (NorthUp, TrueMotion, ENC available, 1:25k ScaleBar, 3.0mm)
  {
    MobScenario sc;
    sc.scenario_name = "Clean Valid";
    MobCase c;
    c.case_id = "C_OK";
    c.display_scale_den = 25000;
    c.observed_bar = MobBarKind::ScaleBar;
    c.bar_left_margin_mm = 3.0;
    sc.cases.push_back(c);
    const auto rep = evaluate_mode_orientation_bars(sc);
    check(rep.verdict == MobVerdict::Valid, "clean scenario verdict is Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "clean scenario has 0 issues");
  }

  // 4. Negative: all hard Invalid rules
  {
    MobScenario empty;
    const auto rep = evaluate_mode_orientation_bars(empty);
    check(rep.verdict == MobVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep, MobIssueSeverity::Invalid, "InvalidScenarioConfig"), "InvalidScenarioConfig");
  }
  {
    MobScenario sc;
    {
      MobCase c;
      c.case_id = "BAD_ALL";
      c.orientation = MobOrientation::HeadUp;
      c.motion_mode = MobMotionMode::TrueMotion;
      c.display_scale_den = 25000;
      c.enc_available = false;
      c.no_enc_indication_shown = false;
      c.north_arrow_top_left = false;
      c.north_arrow_overlaps_bar = true;
      c.north_arrow_realigned_true_north = false;
      c.true_motion_auto_reset_supported = false;
      c.manual_area_adjust_supported = false;
      c.turn_rate_deg_s = 15.0;
      c.reorient_hz = 3.5;
      c.text_legible = false;
      c.observed_bar = MobBarKind::LatitudeBar;
      c.bar_left_margin_mm = 5.5;
      sc.cases.push_back(c);
    }
    {
      MobCase c;
      c.case_id = "BAD_CFG";
      c.display_scale_den = -100;
      c.own_lat_deg = 120.0;
      sc.cases.push_back(c);
    }
    const auto rep = evaluate_mode_orientation_bars(sc);
    check(rep.verdict == MobVerdict::Invalid, "negative verdict Invalid");
    check(has_issue(rep, MobIssueSeverity::Invalid, "NorthArrowMissingOrOverlap"), "NorthArrowMissingOrOverlap");
    check(has_issue(rep, MobIssueSeverity::Invalid, "NorthArrowNotRealigned"), "NorthArrowNotRealigned");
    check(has_issue(rep, MobIssueSeverity::Invalid, "TrueMotionResetUnsupported"), "TrueMotionResetUnsupported");
    check(has_issue(rep, MobIssueSeverity::Invalid, "ManualAreaAdjustUnsupported"), "ManualAreaAdjustUnsupported");
    check(has_issue(rep, MobIssueSeverity::Invalid, "MissingNoEncIndication"), "MissingNoEncIndication");
    check(has_issue(rep, MobIssueSeverity::Invalid, "NonNorthUpRateExceeded"), "NonNorthUpRateExceeded");
    check(has_issue(rep, MobIssueSeverity::Invalid, "NonNorthUpTextIllegible"), "NonNorthUpTextIllegible");
    check(has_issue(rep, MobIssueSeverity::Invalid, "WrongBarForScale"), "WrongBarForScale");
    check(has_issue(rep, MobIssueSeverity::Invalid, "BarMarginOutOfRange"), "BarMarginOutOfRange");
    check(has_issue(rep, MobIssueSeverity::Invalid, "InvalidScenarioConfig"), "InvalidScenarioConfig");
  }

  // 5. UTF-8 BOM INI round-trip via std::filesystem::temp_directory_path()
  {
    const std::string ini_bom =
        "\xEF\xBB\xBF"
        "# S-164 §4.1-§4.3 INI\n"
        "[scenario]\n"
        "scenario_name = MOB INI Roundtrip\n"
        "\n[case]\n"
        "case_id = C_80K\n"
        "case_name = ScaleBoundary80k\n"
        "orientation = HeadUp\n"
        "motion_mode = TrueMotion\n"
        "display_scale_den = 80000\n"
        "own_lat_deg = -32.4647\n"
        "own_lon_deg = 61.3443\n"
        "enc_available = false\n"
        "no_enc_indication_shown = true\n"
        "turn_rate_deg_s = 12.0\n"
        "reorient_hz = 1.8\n"
        "observed_bar = LatitudeBar\n"
        "bar_left_margin_mm = 3.2\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s164_mob_unit_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      check(static_cast<bool>(ofs), "open temp INI for write");
      ofs << ini_bom;
    }

    MobScenario loaded;
    std::string err;
    check(load_mode_orientation_bars_file(tmp_path.string(), loaded, err), "load UTF-8 BOM INI succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_mode_orientation_bars(loaded);
    check(rep.verdict == MobVerdict::Warning, "INI scenario verdict is Warning");
    check(rep.invalid_count == 0, "INI scenario has 0 invalids");
    check(rep.warning_count == 3, "INI scenario has 3 frozen warnings");

    MobScenario bad;
    std::string bad_err;
    check(!parse_mode_orientation_bars_ini("[unknown]\nx = 1\n", bad, bad_err), "unknown section rejected");
    check(!bad_err.empty(), "unknown section populates error");
    check(!parse_mode_orientation_bars_ini("[case]\norientation = Sideways\n", bad, bad_err), "invalid orientation rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_mode_orientation_bars: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_mode_orientation_bars: ALL CHECKS PASSED\n";
  return 0;
}
