#include "s100/largest_scale_hazards.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

bool has_issue(const s100::LargestScaleHazardsReport& r, s100::LsIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

bool has_alert(const s100::LargestScaleHazardsReport& r, const std::string& id) {
  for (const auto& a : r.alerts) {
    if (a.hazard_id == id) return true;
  }
  return false;
}

void test_resolve_largest_scale_cell() {
  std::vector<s100::LsEncCell> cells = {
      {"101AA00OVRVU.000", -33.0, -32.0, 60.5, 61.8, 350000},
      {"101AA00NAVHZ.000", -32.7, -32.3, 60.9, 61.4, 45000},
      {"101AA00TIEB.000", -32.6, -32.4, 61.0, 61.2, 45000},
      {"101AA00TIEA.000", -32.6, -32.4, 61.0, 61.2, 45000},
  };
  // Inside overview only
  CHECK(s100::resolve_largest_scale_cell(cells, -32.9, 60.6) == 0);
  // Inside 1:45,000 NAVHZ only
  CHECK(s100::resolve_largest_scale_cell(cells, -32.65, 60.95) == 1);
  // Tie-break at 1:45,000: "101AA00NAVHZ.000" < "101AA00TIEA.000" < "101AA00TIEB.000"
  CHECK(s100::resolve_largest_scale_cell(cells, -32.5, 61.1) == 1);
  // Outside all footprints
  CHECK(s100::resolve_largest_scale_cell(cells, 10.0, 10.0) == -1);
}

void test_builtin_planning_and_monitoring() {
  // §5.2 Route Planning
  {
    const auto sc = s100::builtin_s164_largest_scale_scenario(s100::LsEvalMode::RoutePlanning);
    const auto r = s100::evaluate_largest_scale_hazards(sc);
    CHECK(r.verdict == s100::LsVerdict::Warning);
    CHECK(r.invalid_count == 0);
    CHECK(r.evaluated_leg_count == 7);
    CHECK(r.alert_count == 2);
    CHECK(r.largest_scale_override_count == 2);
    CHECK(r.superseded_overview_hazard_count == 1);
    CHECK(has_alert(r, "HZ-ROCK-1"));
    CHECK(has_alert(r, "HZ-WRECK-2"));
    CHECK(!has_alert(r, "HZ-DEEP-3"));
    CHECK(!has_alert(r, "HZ-OVRVU-OLD"));
    CHECK(has_issue(r, s100::LsIssueSeverity::Warning, "LargestScaleOverridesDisplayCell"));
    CHECK(has_issue(r, s100::LsIssueSeverity::Warning, "UnknownDepthHazard"));

    const std::string s = s100::format_largest_scale_hazards_summary(r);
    CHECK(s.find("verdict=Warning") != std::string::npos);
    CHECK(s.find("HZ-ROCK-1") != std::string::npos);
    CHECK(s.find("101AA00NAVHZ.000") != std::string::npos);
  }

  // §5.4 Route Monitoring
  {
    const auto sc = s100::builtin_s164_largest_scale_scenario(s100::LsEvalMode::RouteMonitoring);
    const auto r = s100::evaluate_largest_scale_hazards(sc);
    CHECK(r.verdict == s100::LsVerdict::Warning);
    CHECK(r.invalid_count == 0);
    CHECK(r.evaluated_leg_count == 1);
    CHECK(r.alert_count == 2);
    CHECK(r.largest_scale_override_count == 2);
    CHECK(r.superseded_overview_hazard_count == 1);
    CHECK(has_alert(r, "HZ-ROCK-1"));
    CHECK(has_alert(r, "HZ-WRECK-2"));
    CHECK(!has_alert(r, "HZ-OVRVU-OLD"));
  }
}

void test_display_scale_fallback_violation_and_warnings() {
  // Audit defect: restrict_to_display_cell == true triggers DisplayScaleFallbackViolation
  {
    auto sc = s100::builtin_s164_largest_scale_scenario(s100::LsEvalMode::RoutePlanning);
    sc.restrict_to_display_cell = true;
    const auto r = s100::evaluate_largest_scale_hazards(sc);
    CHECK(r.verdict == s100::LsVerdict::Invalid);
    CHECK(has_issue(r, s100::LsIssueSeverity::Invalid, "DisplayScaleFallbackViolation"));
  }

  // NoEncCoverageOnSegment warning
  {
    auto sc = s100::builtin_s164_largest_scale_scenario(s100::LsEvalMode::RoutePlanning);
    sc.waypoints.push_back({"WP9_OUT", -35.0, 65.0});
    const auto r = s100::evaluate_largest_scale_hazards(sc);
    CHECK(r.verdict == s100::LsVerdict::Warning);
    CHECK(has_issue(r, s100::LsIssueSeverity::Warning, "NoEncCoverageOnSegment"));
  }

  // Clean Valid scenario (display scale already matches largest scale, no hazards inside contour)
  {
    s100::LsScenario sc;
    sc.scenario_name = "CleanSafe";
    sc.mode = s100::LsEvalMode::RoutePlanning;
    sc.displayed_cell_id = "101AA00NAVHZ.000";
    sc.display_scale = 45000;
    sc.corridor_nm = 0.5;
    sc.safety_contour_m = 30.0;
    sc.safety_depth_m = 30.0;
    sc.cells.push_back({"101AA00NAVHZ.000", -32.7, -32.3, 60.9, 61.4, 45000});
    sc.hazards.push_back({"DEEP-1", "101AA00NAVHZ.000", "Sounding", -32.5, 61.1, true, 50.0});
    sc.waypoints = {{"WP1", -32.5, 61.0}, {"WP2", -32.5, 61.2}};
    const auto r = s100::evaluate_largest_scale_hazards(sc);
    CHECK(r.verdict == s100::LsVerdict::Valid);
    CHECK(r.invalid_count == 0);
    CHECK(r.warning_count == 0);
    CHECK(r.alert_count == 0);
  }
}

void test_invalid_hard_rules() {
  // Empty cells & < 2 waypoints
  {
    s100::LsScenario sc;
    sc.display_scale = -10;
    const auto r = s100::evaluate_largest_scale_hazards(sc);
    CHECK(r.verdict == s100::LsVerdict::Invalid);
    CHECK(has_issue(r, s100::LsIssueSeverity::Invalid, "InvalidScenarioConfig"));
  }

  // Invalid cell, invalid hazard, invalid coordinates
  {
    s100::LsScenario sc;
    sc.scenario_name = "BadDefs";
    sc.mode = s100::LsEvalMode::RoutePlanning;
    sc.cells.push_back({"C1", -32.0, -33.0, 60.0, 61.0, 45000}); // min_lat >= max_lat
    sc.hazards.push_back({"H1", "NO_SUCH_CELL", "Wreck", -32.5, 60.5, true, 10.0});
    sc.waypoints = {{"W1", 95.0, 60.0}, {"W2", -32.5, 60.5}};
    const auto r = s100::evaluate_largest_scale_hazards(sc);
    CHECK(r.verdict == s100::LsVerdict::Invalid);
    CHECK(has_issue(r, s100::LsIssueSeverity::Invalid, "InvalidCellDefinition"));
    CHECK(has_issue(r, s100::LsIssueSeverity::Invalid, "InvalidHazardDefinition"));
    CHECK(has_issue(r, s100::LsIssueSeverity::Invalid, "InvalidCoordinates"));
  }

  // Monitoring look-ahead <= 0
  {
    auto sc = s100::builtin_s164_largest_scale_scenario(s100::LsEvalMode::RouteMonitoring);
    sc.own_ship.sog_kn = 0.0;
    sc.own_ship.lookahead_min = 0.0;
    sc.own_ship.lookahead_nm = 0.0;
    const auto r = s100::evaluate_largest_scale_hazards(sc);
    CHECK(r.verdict == s100::LsVerdict::Invalid);
    CHECK(has_issue(r, s100::LsIssueSeverity::Invalid, "InvalidScenarioConfig"));
  }
}

void test_ini_parse_and_file_io() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §5.2/§5.4 INI\n"
      "[scenario]\n"
      "name = Custom Largest Scale INI\n"
      "mode = RouteMonitoring\n"
      "displayed_cell_id = 101AA00OVRVU.000\n"
      "display_scale = 350000\n"
      "corridor_nm = 0.5\n"
      "safety_contour_m = 30.0\n"
      "safety_depth_m = 30.0\n"
      "[own_ship]\n"
      "lat = -32.50\n"
      "lon = 61.02\n"
      "cog_deg = 90.0\n"
      "sog_kn = 12.0\n"
      "lookahead_min = 30.0\n"
      "lookahead_nm = 6.0\n"
      "[cell]\n"
      "cell_id = 101AA00OVRVU.000\n"
      "min_lat = -33.0\n"
      "max_lat = -32.0\n"
      "min_lon = 60.5\n"
      "max_lon = 61.8\n"
      "max_display_scale = 350000\n"
      "[cell]\n"
      "cell_id = 101AA00NAVHZ.000\n"
      "min_lat = -32.7\n"
      "max_lat = -32.3\n"
      "min_lon = 60.9\n"
      "max_lon = 61.4\n"
      "max_display_scale = 45000\n"
      "[hazard]\n"
      "hazard_id = HZ-1\n"
      "cell_id = 101AA00NAVHZ.000\n"
      "feature_class = UnderwaterRock\n"
      "lat = -32.50\n"
      "lon = 61.06\n"
      "depth_m = 12.4\n"
      "[hazard]\n"
      "hazard_id = HZ-UNK\n"
      "cell_id = 101AA00NAVHZ.000\n"
      "feature_class = Wreck\n"
      "lat = -32.50\n"
      "lon = 61.09\n"
      "depth_m = unknown\n";

  s100::LsScenario sc;
  std::string err;
  CHECK(s100::parse_largest_scale_hazards_ini(ini, sc, err));
  CHECK(sc.mode == s100::LsEvalMode::RouteMonitoring);
  CHECK(sc.cells.size() == 2);
  CHECK(sc.hazards.size() == 2);
  CHECK(!sc.hazards[1].has_depth);

  const auto r = s100::evaluate_largest_scale_hazards(sc);
  CHECK(r.verdict == s100::LsVerdict::Warning);
  CHECK(r.alert_count == 2);
  CHECK(r.largest_scale_override_count == 2);

  // Portable temp file test (std::filesystem::temp_directory_path)
  const auto tmp_file =
      std::filesystem::temp_directory_path() / "test_s164_largest_scale_hazards_unit.ini";
  {
    std::ofstream ofs(tmp_file, std::ios::binary | std::ios::trunc);
    CHECK(ofs.is_open());
    ofs << ini;
  }
  s100::LsScenario sc_file;
  CHECK(s100::load_largest_scale_hazards_file(tmp_file.string(), sc_file, err));
  CHECK(sc_file.hazards.size() == 2);
  std::error_code rm_ec;
  std::filesystem::remove(tmp_file, rm_ec);

  // Error cases
  s100::LsScenario bad;
  CHECK(!s100::parse_largest_scale_hazards_ini("[unknown_sec]\na=1\n", bad, err));
  CHECK(!err.empty());
  CHECK(!s100::parse_largest_scale_hazards_ini("[scenario]\nmode=InvalidMode\n", bad, err));
  CHECK(!s100::parse_largest_scale_hazards_ini("[cell]\nmax_display_scale=abc\n", bad, err));
  CHECK(!s100::load_largest_scale_hazards_file(
      (std::filesystem::temp_directory_path() / "nonexistent_s164_ls_99999.ini").string(),
      bad, err));
}

} // namespace

int main() {
  test_resolve_largest_scale_cell();
  test_builtin_planning_and_monitoring();
  test_display_scale_fallback_violation_and_warnings();
  test_invalid_hard_rules();
  test_ini_parse_and_file_io();
  std::printf("s164_largest_scale_hazards: ALL CHECKS PASSED\n");
  return 0;
}
