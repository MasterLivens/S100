#include "s100/special_conditions.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace s100;

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << "\n";
    ++g_failures;
  }
}

bool has_issue(const SpecialConditionsReport& rep, const std::string& code,
               ScIssueSeverity sev) {
  for (const auto& iss : rep.issues) {
    if (iss.code == code && iss.severity == sev) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. All 12 S-164 §6.1 categories roundtrip + bitmask uniqueness
  std::uint32_t combined = 0u;
  for (int i = 0; i < 12; ++i) {
    const auto cat = static_cast<ScAreaCategory>(i);
    const char* name = sc_area_category_name(cat);
    ScAreaCategory parsed{};
    check(parse_sc_area_category(name, parsed) && parsed == cat,
          "all 12 category names roundtrip");
    combined |= sc_category_bit(cat);
  }
  check(combined == kScAllCategoriesMask, "12 category bits match kScAllCategoriesMask");

  // 2. Built-in RoutePlanning scenario (S-164 §6.1 / §6.2)
  {
    const ScScenario sc = builtin_s164_special_conditions_scenario(ScEvalMode::RoutePlanning);
    check(sc.areas.size() == 13, "builtin scenario has 12 ARSPC areas + 1 superseded overview area");
    const SpecialConditionsReport rep = evaluate_special_conditions(sc);
    check(rep.verdict == ScVerdict::Warning, "builtin RoutePlanning verdict is Warning");
    check(rep.invalid_count == 0, "builtin RoutePlanning invalid_count == 0");
    check(rep.indication_count == 5, "builtin RoutePlanning detects 5 crossed areas");
    check(rep.largest_scale_override_count == 5, "all 5 indications override display scale");
    check(rep.superseded_overview_area_count == 1, "overview area superseded by ARSPC");
    check(has_issue(rep, "LargestScaleOverridesDisplayCell", ScIssueSeverity::Warning),
          "LargestScaleOverridesDisplayCell warning emitted");
    for (const auto& ind : rep.indications) {
      check(ind.source_cell_id == "101AA00ARSPC.000", "indication comes from largest-scale cell");
      check(ind.distance_nm == 0.0, "crossed areas report 0.0 NM distance");
    }
    const std::string summary = format_special_conditions_summary(rep);
    check(summary.find("S-164 Special Conditions Report") != std::string::npos,
          "summary header present");
    check(summary.find("LargestScaleOverridesDisplayCell") != std::string::npos,
          "summary includes diagnostic");
  }

  // 3. Built-in RouteMonitoring scenario (S-164 §6.3 / §6.4)
  {
    const ScScenario sc = builtin_s164_special_conditions_scenario(ScEvalMode::RouteMonitoring);
    const SpecialConditionsReport rep = evaluate_special_conditions(sc);
    check(rep.verdict == ScVerdict::Warning, "builtin RouteMonitoring verdict is Warning");
    check(rep.invalid_count == 0, "builtin RouteMonitoring invalid_count == 0");
    check(rep.evaluated_leg_count == 1, "RouteMonitoring evaluates 1 lookahead corridor");
    check(rep.indication_count >= 2, "RouteMonitoring detects areas along lookahead");
    check(rep.superseded_overview_area_count == 1, "RouteMonitoring supersedes overview area");
  }

  // 4. Per-category Mariner toggle suppression (SpecialConditionCategoryDisabled)
  {
    ScScenario sc = builtin_s164_special_conditions_scenario(ScEvalMode::RoutePlanning);
    sc.enabled_categories_mask &= ~sc_category_bit(ScAreaCategory::RestrictedArea);
    const SpecialConditionsReport rep = evaluate_special_conditions(sc);
    check(rep.verdict == ScVerdict::Warning, "category toggle keeps Warning verdict");
    check(rep.indication_count == 4, "disabling RestrictedArea suppresses 1 indication");
    check(rep.suppressed_by_filter_count == 1, "suppressed_by_filter_count == 1");
    check(has_issue(rep, "SpecialConditionCategoryDisabled", ScIssueSeverity::Warning),
          "SpecialConditionCategoryDisabled warning emitted");
  }

  // 5. Distance threshold check: 0.05 NM inside 0.1 NM vs 0.25 NM outside 0.1 NM
  {
    ScScenario sc;
    sc.scenario_name = "Threshold Check";
    sc.mode = ScEvalMode::RoutePlanning;
    sc.displayed_cell_id = "CELL1";
    sc.display_scale = 45000;
    sc.threshold_nm = 0.1;
    sc.cells = {{"CELL1", 50.0, 51.0, 10.0, 11.0, 45000}};
    // 0.05 NM = 0.05 / 60 deg lat = 0.0008333 deg; polygon south edge at 50.5008333
    sc.areas = {
        {"NEAR_PSSA", "CELL1", ScAreaCategory::PSSA, "Near PSSA",
         {{50.5008333, 10.4}, {50.5008333, 10.6}, {50.52, 10.6}, {50.52, 10.4}}},
        {"FAR_ACH", "CELL1", ScAreaCategory::AnchorageArea, "Far Anchorage",
         {{50.5042, 10.4}, {50.5042, 10.6}, {50.52, 10.6}, {50.52, 10.4}}},
    };
    sc.waypoints = {{"W1", 50.50, 10.35}, {"W2", 50.50, 10.65}};
    const SpecialConditionsReport rep = evaluate_special_conditions(sc);
    check(rep.verdict == ScVerdict::Valid, "same-scale detection without warnings is Valid");
    check(rep.indication_count == 1, "only area within 0.1 NM detected");
    check(rep.indications[0].area_id == "NEAR_PSSA", "NEAR_PSSA detected");
    check(rep.indications[0].distance_nm > 0.03 && rep.indications[0].distance_nm < 0.07,
          "distance ~0.05 NM");
  }

  // 6. DisplayScaleFallbackViolation (restrict_to_display_cell == true)
  {
    ScScenario sc = builtin_s164_special_conditions_scenario(ScEvalMode::RoutePlanning);
    sc.restrict_to_display_cell = true;
    const SpecialConditionsReport rep = evaluate_special_conditions(sc);
    check(rep.verdict == ScVerdict::Invalid, "restrict_to_display_cell triggers Invalid");
    check(has_issue(rep, "DisplayScaleFallbackViolation", ScIssueSeverity::Invalid),
          "DisplayScaleFallbackViolation emitted");
  }

  // 7. NoEncCoverageOnSegment warning
  {
    ScScenario sc = builtin_s164_special_conditions_scenario(ScEvalMode::RoutePlanning);
    sc.waypoints.push_back({"WP_OUT", 56.5, 13.5});
    const SpecialConditionsReport rep = evaluate_special_conditions(sc);
    check(has_issue(rep, "NoEncCoverageOnSegment", ScIssueSeverity::Warning),
          "NoEncCoverageOnSegment emitted when waypoint outside ENC");
  }

  // 8. Invalid config / cell / area / coordinates negative cases
  {
    ScScenario sc;
    sc.display_scale = 0;
    sc.threshold_nm = -1.0;
    const SpecialConditionsReport rep = evaluate_special_conditions(sc);
    check(rep.verdict == ScVerdict::Invalid, "invalid config yields Invalid");
    check(has_issue(rep, "InvalidScenarioConfig", ScIssueSeverity::Invalid),
          "InvalidScenarioConfig emitted");
  }
  {
    ScScenario sc = builtin_s164_special_conditions_scenario(ScEvalMode::RoutePlanning);
    sc.cells[0].min_lat_deg = 60.0;
    sc.cells[0].max_lat_deg = 50.0;
    sc.areas[0].vertices.resize(2);
    sc.waypoints[0].lat_deg = 95.0;
    const SpecialConditionsReport rep = evaluate_special_conditions(sc);
    check(has_issue(rep, "InvalidCellDefinition", ScIssueSeverity::Invalid),
          "InvalidCellDefinition emitted");
    check(has_issue(rep, "InvalidAreaDefinition", ScIssueSeverity::Invalid),
          "InvalidAreaDefinition emitted");
    check(has_issue(rep, "InvalidCoordinates", ScIssueSeverity::Invalid),
          "InvalidCoordinates emitted");
  }

  // 9. UTF-8 INI parse & file load using std::filesystem::temp_directory_path()
  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "# S-164 Special Conditions INI\n"
        "[scenario]\n"
        "scenario_name = INI Test\n"
        "mode = RoutePlanning\n"
        "displayed_cell_id = OVR\n"
        "display_scale = 350000\n"
        "threshold_nm = 0.1\n"
        "enabled_categories = RestrictedArea, PSSA\n"
        "\n"
        "[cell]\n"
        "cell_id = OVR\n"
        "min_lat = 54.0\n"
        "max_lat = 55.0\n"
        "min_lon = 10.0\n"
        "max_lon = 11.0\n"
        "max_display_scale = 350000\n"
        "\n"
        "[cell]\n"
        "cell_id = DET\n"
        "min_lat = 54.4\n"
        "max_lat = 54.8\n"
        "min_lon = 10.4\n"
        "max_lon = 10.8\n"
        "max_display_scale = 45000\n"
        "\n"
        "[area]\n"
        "area_id = A1\n"
        "cell_id = DET\n"
        "category = PSSA\n"
        "name = Test PSSA\n"
        "bbox = 54.58, 10.55, 54.62, 10.65\n"
        "\n"
        "[waypoint]\n"
        "name = W1\n"
        "lat = 54.60\n"
        "lon = 10.50\n"
        "\n"
        "[waypoint]\n"
        "name = W2\n"
        "lat = 54.60\n"
        "lon = 10.70\n";

    const auto tmp_path =
        std::filesystem::temp_directory_path() / "s164_special_conditions_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini;
    }
    ScScenario loaded;
    std::string err;
    check(load_special_conditions_file(tmp_path.string(), loaded, err),
          "load_special_conditions_file succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const SpecialConditionsReport rep = evaluate_special_conditions(loaded);
    check(rep.verdict == ScVerdict::Warning, "loaded INI evaluates to Warning (override)");
    check(rep.indication_count == 1 && rep.indications[0].area_id == "A1",
          "loaded INI detects A1");

    // Invalid INI rejected
    ScScenario bad;
    std::string bad_err;
    check(!parse_special_conditions_ini("[bogus]\nx=1\n", bad, bad_err) && !bad_err.empty(),
          "unknown INI section rejected with error");
  }

  if (g_failures > 0) {
    std::cerr << "s164_special_conditions: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_special_conditions: ALL CHECKS PASSED\n";
  return 0;
}
