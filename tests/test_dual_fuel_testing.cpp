#include "s100/dual_fuel_testing.hpp"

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

bool has_issue(const DualFuelTestingReport& rep, const std::string& code,
               DftIssueSeverity sev) {
  for (const auto& iss : rep.issues) {
    if (iss.code == code && iss.severity == sev) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. Date validator
  check(is_valid_dft_yyyymmdd("20210406"), "valid YYYYMMDD accepted");
  check(is_valid_dft_yyyymmdd("20240229"), "leap year Feb 29 accepted");
  check(!is_valid_dft_yyyymmdd("20210229"), "non-leap Feb 29 rejected");
  check(!is_valid_dft_yyyymmdd("20211301"), "month 13 rejected");

  // 2. Built-in S-164 §9.3 & §9.6-§9.8 suite
  {
    const DftScenario sc = builtin_s164_dual_fuel_scenario();
    const DualFuelTestingReport rep = evaluate_dual_fuel_testing(sc);
    check(rep.verdict == DftVerdict::Warning, "builtin suite verdict is Warning");
    check(rep.invalid_count == 0, "builtin suite invalid_count == 0");
    check(rep.active_s101_count == 2, "2 active S-101 cells");
    check(rep.active_s57_count == 1, "1 active S-57 cell");
    check(rep.superseded_s57_count == 1, "1 superseded S-57 cell");
    check(rep.updates_applied_count == 2, "2 mixed updates applied");
    check(rep.s101_alert_count == 1, "1 S-101 route alert");
    check(rep.s57_alert_count == 2, "2 S-57 route alerts");
    check(rep.suppressed_s57_alert_count == 1, "1 superseded S-57 alert suppressed");
    check(rep.seam_transition_count >= 1, "cross-format seam transition detected");
    check(has_issue(rep, "S57SupersededByS101", DftIssueSeverity::Warning),
          "S57SupersededByS101 warning emitted");
    check(has_issue(rep, "CrossFormatSeamTransition", DftIssueSeverity::Warning),
          "CrossFormatSeamTransition warning emitted");
    check(has_issue(rep, "UnupdatedCellInMixedSet", DftIssueSeverity::Warning),
          "UnupdatedCellInMixedSet warning emitted for 101AA00X0000.000");

    const std::string txt = format_dual_fuel_testing_summary(rep);
    check(txt.find("S-164 Dual-Fuel Testing Report") != std::string::npos,
          "summary header present");
  }

  // 3. §9.3.3 S101PreferenceViolation when prefer_s101 == false on shared slot
  {
    DftScenario sc = builtin_s164_dual_fuel_scenario();
    sc.prefer_s101 = false;
    const auto rep = evaluate_dual_fuel_testing(sc);
    check(rep.verdict == DftVerdict::Invalid, "prefer_s101=false yields Invalid");
    check(has_issue(rep, "S101PreferenceViolation", DftIssueSeverity::Invalid),
          "S101PreferenceViolation emitted");
  }

  // 4. §9.3.2 UpdateSequenceViolation and OrphanUpdateViolation
  {
    DftScenario sc = builtin_s164_dual_fuel_scenario();
    sc.updates.push_back({"101AA00X01NE.000", DftEncFormat::S101, 1, 3, "20210601", "20210601"}); // gap 1->3
    sc.updates.push_back({"UNKNOWN_CELL.000", DftEncFormat::S57, 1, 1, "20210601", "20210601"});
    const auto rep = evaluate_dual_fuel_testing(sc);
    check(rep.verdict == DftVerdict::Invalid, "bad updates yield Invalid");
    check(has_issue(rep, "UpdateSequenceViolation", DftIssueSeverity::Invalid),
          "UpdateSequenceViolation emitted for skipped UPDN");
    check(has_issue(rep, "OrphanUpdateViolation", DftIssueSeverity::Invalid),
          "OrphanUpdateViolation emitted for unknown cell");
  }

  // 5. §9.6-§9.8 CrossFormatAlertDropViolation when ignore_s57_in_route_check == true
  {
    DftScenario sc = builtin_s164_dual_fuel_scenario();
    sc.ignore_s57_in_route_check = true;
    const auto rep = evaluate_dual_fuel_testing(sc);
    check(rep.verdict == DftVerdict::Invalid, "dropping S-57 alerts yields Invalid");
    check(has_issue(rep, "CrossFormatAlertDropViolation", DftIssueSeverity::Invalid),
          "CrossFormatAlertDropViolation emitted");
  }

  // 6. Invalid config / cell / feature negative cases
  {
    DftScenario sc;
    sc.route_check_distance_nm = -1.0;
    const auto rep = evaluate_dual_fuel_testing(sc);
    check(rep.verdict == DftVerdict::Invalid, "empty cells yields Invalid");
    check(has_issue(rep, "InvalidScenarioConfig", DftIssueSeverity::Invalid),
          "InvalidScenarioConfig emitted");
  }
  {
    DftScenario sc = builtin_s164_dual_fuel_scenario();
    sc.cells[0].uadt = "BADDATE";
    sc.features[0].lat_deg = 95.0;
    const auto rep = evaluate_dual_fuel_testing(sc);
    check(has_issue(rep, "InvalidCellDefinition", DftIssueSeverity::Invalid),
          "InvalidCellDefinition emitted");
    check(has_issue(rep, "InvalidRouteFeature", DftIssueSeverity::Invalid),
          "InvalidRouteFeature emitted");
  }

  // 7. UTF-8 INI parse & file load using std::filesystem::temp_directory_path()
  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "# S-164 §9 Dual-Fuel INI\n"
        "[scenario]\n"
        "scenario_name = INI Dual-Fuel\n"
        "prefer_s101 = true\n"
        "route_check_enabled = true\n"
        "route_check_distance_nm = 0.5\n"
        "\n[cell]\n"
        "cell_id = C_S101\nformat = S101\nslot = S1\nedtn = 1\nupdn = 0\nuadt = 20210406\nisdt = 20210406\n"
        "min_lat = 50.0\nmax_lat = 50.5\nmin_lon = 0.0\nmax_lon = 0.5\nmax_display_scale = 45000\n"
        "\n[cell]\n"
        "cell_id = C_S57\nformat = S57\nslot = S2\nedtn = 1\nupdn = 0\nuadt = 20210406\nisdt = 20210406\n"
        "min_lat = 50.0\nmax_lat = 50.5\nmin_lon = -0.5\nmax_lon = 0.0\nmax_display_scale = 45000\n"
        "\n[update]\n"
        "cell_id = C_S101\nformat = S101\nedtn = 1\nupdn = 1\nuadt = 20210501\nisdt = 20210501\n"
        "\n[update]\n"
        "cell_id = C_S57\nformat = S57\nedtn = 1\nupdn = 1\nuadt = 20210501\nisdt = 20210501\n"
        "\n[feature]\n"
        "feature_id = F1\ncell_id = C_S101\ncategory = NavigationalHazard\nlabel = Wreck\nlat = 50.25\nlon = 0.20\n"
        "\n[feature]\n"
        "feature_id = F2\ncell_id = C_S57\ncategory = SpecialConditionArea\nlabel = ResArea\nlat = 50.25\nlon = -0.20\n"
        "\n[waypoint]\nname = W1\nlat = 50.25\nlon = 0.35\n"
        "\n[waypoint]\nname = W2\nlat = 50.25\nlon = -0.35\n";

    const auto tmp_path =
        std::filesystem::temp_directory_path() / "s164_dual_fuel_testing_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini;
    }
    DftScenario loaded;
    std::string err;
    check(load_dual_fuel_testing_file(tmp_path.string(), loaded, err),
          "load_dual_fuel_testing_file succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_dual_fuel_testing(loaded);
    check(rep.verdict == DftVerdict::Warning, "loaded INI yields Warning (seam transition)");
    check(rep.s101_alert_count == 1 && rep.s57_alert_count == 1,
          "loaded INI alerts on both S-101 and S-57");

    DftScenario bad;
    std::string bad_err;
    check(!parse_dual_fuel_testing_ini("[bogus]\na=1\n", bad, bad_err) && !bad_err.empty(),
          "unknown INI section rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_dual_fuel_testing: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_dual_fuel_testing: ALL CHECKS PASSED\n";
  return 0;
}
