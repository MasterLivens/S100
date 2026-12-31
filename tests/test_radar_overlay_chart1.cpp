#include "s100/radar_overlay_chart1.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

bool has_issue(const s100::RadarOverlayChart1Report& r,
               s100::RocIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. Builtin reference suite: 0 invalid, HighRadarEchoNoiseScenario + 3 ChartOnePlotOverrideActive
  {
    const auto sc = s100::builtin_s164_radar_overlay_chart1_scenario();
    const auto rep = s100::evaluate_radar_overlay_chart1(sc);
    check(rep.verdict == s100::RocVerdict::Warning, "builtin verdict Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 4, "builtin warning_count == 4");
    check(rep.radar_check_count == 8, "builtin radar_check_count == 8");
    check(rep.plot_check_count == 4, "builtin plot_check_count == 4");
    check(rep.interrogation_count == 3, "builtin interrogation_count == 3");
    check(rep.plot_override_count == 3, "builtin plot_override_count == 3");
    check(has_issue(rep, s100::RocIssueSeverity::Warning, "HighRadarEchoNoiseScenario"),
          "builtin HighRadarEchoNoiseScenario");
    check(has_issue(rep, s100::RocIssueSeverity::Warning, "ChartOnePlotOverrideActive"),
          "builtin ChartOnePlotOverrideActive");
    const std::string txt = s100::format_radar_overlay_chart1_summary(rep);
    check(txt.find("Verdict: Warning") != std::string::npos, "summary has Verdict: Warning");
    check(txt.find("HighRadarEchoNoiseScenario") != std::string::npos,
          "summary has HighRadarEchoNoiseScenario");
  }

  // 2. Pure Valid & RadarOverlayDisabled warning
  {
    s100::RocScenario sc;
    sc.scenario_name = "Pure Valid";
    sc.radar_image_overlay_enabled = true;
    sc.high_radar_echo_noise = false;
    sc.validate_chart_one = true;
    sc.radar_checks.push_back({"R1", "OwnShip", "Day", "Other", 3.0,
                               s100::RocRadarPriority::OverRadar,
                               s100::RocRadarPriority::OverRadar, false});
    sc.plot_checks.push_back({"P1", 1, 60000, false, false});
    sc.interrogations.push_back({"Q1", "S1", "Desc 1"});
    sc.interrogations.push_back({"Q2", "S2", "Desc 2"});
    sc.interrogations.push_back({"Q3", "S3", "Desc 3"});
    const auto rep = s100::evaluate_radar_overlay_chart1(sc);
    check(rep.verdict == s100::RocVerdict::Valid, "pure valid verdict");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");

    sc.radar_image_overlay_enabled = false;
    const auto rep_off = s100::evaluate_radar_overlay_chart1(sc);
    check(rep_off.verdict == s100::RocVerdict::Warning, "radar disabled verdict Warning");
    check(has_issue(rep_off, s100::RocIssueSeverity::Warning, "RadarOverlayDisabled"),
          "RadarOverlayDisabled warning");
  }

  // 3. All 7 Invalid rules covered
  {
    // Empty scenario -> InvalidScenarioConfig
    s100::RocScenario empty_sc;
    const auto rep_e = s100::evaluate_radar_overlay_chart1(empty_sc);
    check(rep_e.verdict == s100::RocVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep_e, s100::RocIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty InvalidScenarioConfig");

    // Combined negative scenario triggering remaining 6 Invalid rules
    s100::RocScenario sc;
    sc.scenario_name = "All Negatives";
    sc.radar_image_overlay_enabled = true;
    sc.validate_chart_one = true;
    sc.chart_one_setup.safety_contour_m = 12.0;  // ChartOneSetupMismatch
    sc.chart_one_setup.four_shades = false;
    sc.radar_checks.push_back({"R_BAD", "AisTarget", "Day", "Other", 3.0,
                               s100::RocRadarPriority::OverRadar,
                               s100::RocRadarPriority::UnderRadar, true});  // RadarPriorityViolation
    sc.plot_checks.push_back({"P_SCALE_BAD", 1, 14000, true, false});       // ChartOnePlotScaleMismatch + ChartOnePlotSelectorMismatch
    sc.plot_checks.push_back({"P_SEL_BAD", 6, 14000, false, false});        // ChartOnePlotSelectorMismatch
    sc.interrogations.push_back({"Q_EMPTY", "ISODGR01", ""});               // ChartOneInterrogationInsufficient + ChartOneMissingPreslibDescription

    const auto rep = s100::evaluate_radar_overlay_chart1(sc);
    check(rep.verdict == s100::RocVerdict::Invalid, "all negatives verdict Invalid");
    check(has_issue(rep, s100::RocIssueSeverity::Invalid, "RadarPriorityViolation"),
          "RadarPriorityViolation");
    check(has_issue(rep, s100::RocIssueSeverity::Invalid, "ChartOneSetupMismatch"),
          "ChartOneSetupMismatch");
    check(has_issue(rep, s100::RocIssueSeverity::Invalid, "ChartOnePlotScaleMismatch"),
          "ChartOnePlotScaleMismatch");
    check(has_issue(rep, s100::RocIssueSeverity::Invalid, "ChartOnePlotSelectorMismatch"),
          "ChartOnePlotSelectorMismatch");
    check(has_issue(rep, s100::RocIssueSeverity::Invalid, "ChartOneInterrogationInsufficient"),
          "ChartOneInterrogationInsufficient");
    check(has_issue(rep, s100::RocIssueSeverity::Invalid, "ChartOneMissingPreslibDescription"),
          "ChartOneMissingPreslibDescription");

    // NaN depth -> InvalidScenarioConfig
    s100::RocScenario nan_sc;
    nan_sc.chart_one_setup.safety_depth_m = std::numeric_limits<double>::quiet_NaN();
    nan_sc.radar_checks.push_back({"RN", "OwnShip", "Day", "Other", 3.0,
                                   s100::RocRadarPriority::OverRadar,
                                   s100::RocRadarPriority::OverRadar, false});
    const auto rep_n = s100::evaluate_radar_overlay_chart1(nan_sc);
    check(has_issue(rep_n, s100::RocIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "NaN depth InvalidScenarioConfig");
  }

  // 4. UTF-8 BOM INI roundtrip via std::filesystem::temp_directory_path() + error handling
  {
    const auto tmp_dir = std::filesystem::temp_directory_path();
    const auto ini_path = tmp_dir / "s164_roc_unit_test.ini";
    {
      std::ofstream out(ini_path, std::ios::binary);
      out << "\xEF\xBB\xBF"
          << "# S-164 §4.5 & §4.9.1 INI test\n"
          << "[scenario]\n"
          << "scenario_name = INI ROC Suite\n"
          << "radar_image_overlay_enabled = true\n"
          << "high_radar_echo_noise = true\n"
          << "validate_chart_one = true\n\n"
          << "[chart_one_setup]\n"
          << "safety_contour_m = 10.0\n"
          << "shallow_contour_m = 5.0\n"
          << "deep_contour_m = 30.0\n"
          << "safety_depth_m = 8.0\n"
          << "display_category = Other\n"
          << "all_text_groups = true\n"
          << "symbolized_boundaries = true\n"
          << "contour_labels = true\n"
          << "four_shades = true\n"
          << "unknown_objects = true\n\n"
          << "[radar_check]\n"
          << "check_id = R1\n"
          << "feature_name = OwnShip\n"
          << "palette = Day\n"
          << "profile = DisplayBase+Lights\n"
          << "range_scale_nm = 3.0\n"
          << "expected_priority = OverRadar\n"
          << "observed_priority = OverRadar\n"
          << "is_tracked_or_ais_target = false\n\n"
          << "[plot_check]\n"
          << "check_id = P11\n"
          << "plot_number = 11\n"
          << "compilation_scale_den = 14000\n"
          << "simplified_point_symbols = true\n"
          << "accuracy_selected = false\n\n"
          << "[interrogation]\n"
          << "check_id = Q1\n"
          << "symbol_name = ISODGR01\n"
          << "preslib_description = Isolated danger\n\n"
          << "[interrogation]\n"
          << "check_id = Q2\n"
          << "symbol_name = BOYLAT14\n"
          << "preslib_description = Port lateral buoy\n\n"
          << "[interrogation]\n"
          << "check_id = Q3\n"
          << "symbol_name = LIGHTS11\n"
          << "preslib_description = Light flare\n";
    }
    s100::RocScenario parsed;
    std::string err;
    const bool loaded = s100::load_radar_overlay_chart1_file(ini_path.string(), parsed, err);
    check(loaded, "load_radar_overlay_chart1_file succeeded");
    check(err.empty(), "load error empty");
    const auto rep = s100::evaluate_radar_overlay_chart1(parsed);
    check(rep.verdict == s100::RocVerdict::Warning, "INI roundtrip verdict Warning");
    check(rep.warning_count == 2, "INI roundtrip 2 warnings");
    std::error_code ec;
    std::filesystem::remove(ini_path, ec);

    // Error cases
    s100::RocScenario bad;
    const bool ok_sec = s100::parse_radar_overlay_chart1_ini("[bogus]\nk=1\n", bad, err);
    check(!ok_sec && !err.empty(), "unknown section rejected");
    const bool ok_pri = s100::parse_radar_overlay_chart1_ini("[radar_check]\nobserved_priority=Sideways\n", bad, err);
    check(!ok_pri && !err.empty(), "invalid priority rejected");
  }

  if (g_failures != 0) {
    std::cerr << "s164_radar_overlay_chart1: " << g_failures << " CHECK(S) FAILED\n";
    return 1;
  }
  std::printf("s164_radar_overlay_chart1: ALL CHECKS PASSED\n");
  return 0;
}
