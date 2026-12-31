#include "s100/nav_hazards_basic.hpp"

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

bool has_issue(const s100::NavHazardsBasicReport& r,
               s100::NhbIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. Builtin reference suite: 0 invalid, all 3 frozen warnings present
  {
    const auto sc = s100::builtin_s164_nav_hazards_basic_scenario();
    const auto rep = s100::evaluate_nav_hazards_basic(sc);
    check(rep.verdict == s100::NhbVerdict::Warning, "builtin verdict Warning");
    check(rep.invalid_count == 0, "builtin invalid_count == 0");
    check(rep.warning_count == 3, "builtin warning_count == 3");
    check(rep.hazard_check_count == 6, "builtin hazard_check_count == 6");
    check(rep.route_plan_count == 4, "builtin route_plan_count == 4");
    check(rep.monitoring_count == 2, "builtin monitoring_count == 2");
    check(rep.sweep_step_count == 18, "builtin sweep_step_count == 18");
    check(rep.expected_indicated_count == 4, "builtin expected_indicated_count == 4");
    check(has_issue(rep, s100::NhbIssueSeverity::Warning, "UnknownDepthConservativeHazard"),
          "builtin UnknownDepthConservativeHazard");
    check(has_issue(rep, s100::NhbIssueSeverity::Warning, "Alternative2UnsafeWaterHighlight"),
          "builtin Alternative2UnsafeWaterHighlight");
    check(has_issue(rep, s100::NhbIssueSeverity::Warning, "ZeroSafetyContourBaseline"),
          "builtin ZeroSafetyContourBaseline");
    const std::string txt = s100::format_nav_hazards_basic_summary(rep);
    check(txt.find("Verdict: Warning") != std::string::npos, "summary has Verdict: Warning");
    check(txt.find("101AA00NAVHZ.000") != std::string::npos, "summary has dataset id");
  }

  // 2. Pure Valid scenario (no warnings, no errors)
  {
    s100::NhbScenario sc;
    sc.scenario_name = "Pure Valid";
    sc.presentation_alt = s100::NhbPresentationAlt::Alternative1;
    sc.hazard_checks.push_back({
        "V1", "UnderwaterRock", s100::NhbMode::RoutePlan,
        s100::NhbHazardClass::DepthDependent, 10.0, 8.0, false,
        0.05, 0.1, true, true, false, false,
    });
    sc.sweep_steps.push_back({"S1", s100::NhbMode::RoutePlan, 5.0, 3});
    sc.sweep_steps.push_back({"S2", s100::NhbMode::RoutePlan, 10.0, 6});
    const auto rep = s100::evaluate_nav_hazards_basic(sc);
    check(rep.verdict == s100::NhbVerdict::Valid, "pure valid verdict");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "pure valid zero issues");
  }

  // 3. All 5 Invalid rules covered
  {
    // Empty -> InvalidScenarioConfig
    s100::NhbScenario empty_sc;
    const auto rep_e = s100::evaluate_nav_hazards_basic(empty_sc);
    check(rep_e.verdict == s100::NhbVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep_e, s100::NhbIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "empty InvalidScenarioConfig");

    // Combined negative scenario triggering Missed, False, Monotonicity, Alt2Outside
    s100::NhbScenario sc;
    sc.scenario_name = "All Negatives";
    sc.presentation_alt = s100::NhbPresentationAlt::Alternative1;
    sc.hazard_checks.push_back({
        "MISS_1", "UnderwaterRock", s100::NhbMode::RoutePlan,
        s100::NhbHazardClass::DepthDependent, 10.0, 6.0, false,
        0.04, 0.1, true, false, true, true,  // MissedNavigationalHazard + Alt2HighlightOutsideUnsafeWater
    });
    sc.hazard_checks.push_back({
        "FALSE_1", "Wreck", s100::NhbMode::Monitoring,
        s100::NhbHazardClass::AlwaysHazardous, 10.0, 0.0, false,
        0.05, 0.1, false, true, false, false,  // FalseNavigationalHazard (outside lookahead)
    });
    sc.sweep_steps.push_back({"SW_A", s100::NhbMode::RoutePlan, 5.0, 10});
    sc.sweep_steps.push_back({"SW_B", s100::NhbMode::RoutePlan, 10.0, 8});  // MonotonicityViolation

    const auto rep = s100::evaluate_nav_hazards_basic(sc);
    check(rep.verdict == s100::NhbVerdict::Invalid, "all negatives verdict Invalid");
    check(has_issue(rep, s100::NhbIssueSeverity::Invalid, "MissedNavigationalHazard"),
          "MissedNavigationalHazard");
    check(has_issue(rep, s100::NhbIssueSeverity::Invalid, "FalseNavigationalHazard"),
          "FalseNavigationalHazard");
    check(has_issue(rep, s100::NhbIssueSeverity::Invalid, "MonotonicityViolation"),
          "MonotonicityViolation");
    check(has_issue(rep, s100::NhbIssueSeverity::Invalid, "Alt2HighlightOutsideUnsafeWater"),
          "Alt2HighlightOutsideUnsafeWater");

    // NaN threshold -> InvalidScenarioConfig
    s100::NhbScenario nan_sc;
    nan_sc.hazard_checks.push_back({
        "NAN_1", "Rock", s100::NhbMode::RoutePlan,
        s100::NhbHazardClass::DepthDependent, 10.0, 5.0, false,
        0.05, std::numeric_limits<double>::quiet_NaN(), true, true, false, false,
    });
    const auto rep_n = s100::evaluate_nav_hazards_basic(nan_sc);
    check(has_issue(rep_n, s100::NhbIssueSeverity::Invalid, "InvalidScenarioConfig"),
          "NaN threshold InvalidScenarioConfig");
  }

  // 4. UTF-8 BOM INI roundtrip via std::filesystem::temp_directory_path() + error handling
  {
    const auto tmp_dir = std::filesystem::temp_directory_path();
    const auto ini_path = tmp_dir / "s164_nhb_unit_test.ini";
    {
      std::ofstream out(ini_path, std::ios::binary);
      out << "\xEF\xBB\xBF"
          << "# S-164 §5.1 & §5.3 INI test\n"
          << "[scenario]\n"
          << "scenario_name = INI NHB Suite\n"
          << "dataset_id = 101AA00NAVHZ.000\n"
          << "presentation_alt = Alternative2\n\n"
          << "[hazard]\n"
          << "check_id = H1\n"
          << "feature_name = Wreck\n"
          << "mode = RoutePlan\n"
          << "hazard_class = DepthDependent\n"
          << "safety_contour_m = 0.0\n"
          << "depth_unknown = true\n"
          << "distance_nm = 0.05\n"
          << "user_threshold_nm = 0.1\n"
          << "observed_indicated = true\n"
          << "wholly_in_unsafe_water = true\n"
          << "alt2_isolated_danger_highlight = true\n\n"
          << "[sweep]\n"
          << "step_id = SW0\n"
          << "mode = RoutePlan\n"
          << "safety_contour_m = 0.0\n"
          << "depth_hazard_count = 2\n\n"
          << "[sweep]\n"
          << "step_id = SW10\n"
          << "mode = RoutePlan\n"
          << "safety_contour_m = 10.0\n"
          << "depth_hazard_count = 11\n";
    }
    s100::NhbScenario parsed;
    std::string err;
    const bool loaded = s100::load_nav_hazards_basic_file(ini_path.string(), parsed, err);
    check(loaded, "load_nav_hazards_basic_file succeeded");
    check(err.empty(), "load error empty");
    const auto rep = s100::evaluate_nav_hazards_basic(parsed);
    check(rep.verdict == s100::NhbVerdict::Warning, "INI roundtrip verdict Warning");
    check(rep.warning_count == 3, "INI roundtrip all 3 frozen warnings present");
    std::error_code ec;
    std::filesystem::remove(ini_path, ec);

    // Error cases
    s100::NhbScenario bad;
    const bool ok_sec = s100::parse_nav_hazards_basic_ini("[bogus]\nk=1\n", bad, err);
    check(!ok_sec && !err.empty(), "unknown section rejected");
    const bool ok_mode = s100::parse_nav_hazards_basic_ini("[hazard]\nmode=Autopilot\n", bad, err);
    check(!ok_mode && !err.empty(), "invalid mode rejected");
  }

  if (g_failures != 0) {
    std::cerr << "s164_nav_hazards_basic: " << g_failures << " CHECK(S) FAILED\n";
    return 1;
  }
  std::printf("s164_nav_hazards_basic: ALL CHECKS PASSED\n");
  return 0;
}
