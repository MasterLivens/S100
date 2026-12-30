#include "s100/safety_contour_wla.hpp"

#include <cmath>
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

bool has_issue(const SafetyContourWlaReport& rep, const std::string& code,
               ScwIssueSeverity sev) {
  for (const auto& iss : rep.issues) {
    if (iss.code == code && iss.severity == sev) return true;
  }
  return false;
}

bool has_alert(const SafetyContourWlaReport& rep, const std::string& sample_id) {
  for (const auto& a : rep.alerts) {
    if (a.sample_id == sample_id) return true;
  }
  return false;
}

const ScwZoneEvaluation* find_zone(const SafetyContourWlaReport& rep, const std::string& id) {
  for (const auto& z : rep.zone_evaluations) {
    if (z.zone_id == id) return &z;
  }
  return nullptr;
}

}  // namespace

int main() {
  check(is_valid_scw_iso_date("2022-11-14"), "valid ISO date accepted");
  check(is_valid_scw_iso_date("2024-02-29"), "leap year Feb 29 accepted");
  check(!is_valid_scw_iso_date("2022-02-29"), "non-leap Feb 29 rejected");
  check(!is_valid_scw_iso_date("20221114"), "compact date rejected");
  check(!is_valid_scw_iso_date("2022-13-01"), "month 13 rejected");

  check(std::fabs(resolve_s101_discrete_safety_contour({5, 10, 15, 20}, 11.4) - 15.0) < 1e-9,
        "11.4 m resolves to next deeper S-101 contour 15 m");
  check(std::fabs(resolve_s101_discrete_safety_contour({5, 10, 15, 20}, 10.0) - 10.0) < 1e-9,
        "exact discrete contour is kept");
  check(std::fabs(resolve_s101_discrete_safety_contour({5, 10}, 11.4) - 10.0) < 1e-9,
        "no deeper contour falls back to deepest available");

  {
    const ScwScenario sc = builtin_s164_safety_contour_wla_scenario();
    const SafetyContourWlaReport rep = evaluate_safety_contour_wla(sc);
    check(rep.verdict == ScwVerdict::Warning, "builtin suite verdict is Warning");
    check(rep.invalid_count == 0, "builtin suite invalid_count == 0");
    check(rep.zone_count == 3, "builtin suite has 3 coverage zones");
    check(rep.active_wla_zone_count == 1, "one active WLA zone");
    check(rep.fallback_zone_count == 2, "two fallback zones");
    check(rep.negative_wl_zone_count == 1, "one negative water-level zone");
    check(rep.evaluated_leg_count == 2, "two route legs evaluated");

    const auto* z1 = find_zone(rep, "ZONE_S101_ONLY");
    const auto* z2 = find_zone(rep, "ZONE_S101_S102");
    const auto* z3 = find_zone(rep, "ZONE_S101_S102_S104");
    check(z1 && z1->effective_regime == ScwCoverageRegime::S101Only && !z1->wla_applied &&
              std::fabs(z1->effective_threshold_m - 15.0) < 1e-9,
          "S101Only uses next deeper discrete contour 15 m");
    check(z2 && z2->effective_regime == ScwCoverageRegime::S101PlusS102Only && !z2->wla_applied &&
              std::fabs(z2->effective_threshold_m - 11.4) < 1e-9,
          "S101PlusS102Only compares against exact 11.4 m");
    check(z3 && z3->effective_regime == ScwCoverageRegime::S101PlusS102PlusS104 && z3->wla_applied &&
              z3->s104_window_valid && std::fabs(z3->applied_water_level_m + 0.8) < 1e-9,
          "S101PlusS102PlusS104 applies S-104 water level inside validity window");

    check(has_alert(rep, "SMP_S101"), "S-101 sample 12.0 m crosses next-deeper 15 m contour");
    check(!has_alert(rep, "SMP_S102_DEEP"), "S-102 sample 12.0 m is deeper than exact 11.4 m");
    check(has_alert(rep, "SMP_S102_SHALLOW"), "S-102 sample 11.0 m crosses exact 11.4 m");
    check(has_alert(rep, "SMP_S104_SHOAL"), "negative water level shoals 12.0 m sample below 11.4 m");
    check(!has_alert(rep, "SMP_S104_DEEP"), "13.0 m sample stays safe after -0.8 m water level");
    check(rep.alert_count == 3, "builtin suite raises 3 crossing alerts");

    check(has_issue(rep, "WlaActivePermanentIndication", ScwIssueSeverity::Warning),
          "WlaActivePermanentIndication warning emitted");
    check(has_issue(rep, "PartialWlaCoverageFallback", ScwIssueSeverity::Warning),
          "PartialWlaCoverageFallback warning emitted");
    check(has_issue(rep, "NegativeWaterLevelShoaling", ScwIssueSeverity::Warning),
          "NegativeWaterLevelShoaling warning emitted");

    const std::string txt = format_safety_contour_wla_summary(rep);
    check(txt.find("S-164 Safety Contour WLA Report") != std::string::npos,
          "summary header present");
  }

  {
    ScwScenario sc = builtin_s164_safety_contour_wla_scenario();
    sc.wla_enabled = false;
    const auto rep = evaluate_safety_contour_wla(sc);
    const auto* z3 = find_zone(rep, "ZONE_S101_S102_S104");
    check(z3 && !z3->wla_applied &&
              z3->effective_regime == ScwCoverageRegime::S101PlusS102Only,
          "wla_enabled=false suppresses water-level adjustment");
    check(!has_alert(rep, "SMP_S104_SHOAL"),
          "without WLA, 12.0 m charted depth is not a crossing of 11.4 m");
    check(rep.active_wla_zone_count == 0, "no active WLA zone when disabled");
  }

  {
    ScwScenario sc = builtin_s164_safety_contour_wla_scenario();
    sc.permanent_wla_indication_shown = false;
    const auto rep = evaluate_safety_contour_wla(sc);
    check(rep.verdict == ScwVerdict::Invalid, "missing permanent indication yields Invalid");
    check(has_issue(rep, "WlaIndicationMissingViolation", ScwIssueSeverity::Invalid),
          "WlaIndicationMissingViolation emitted");
  }
  {
    ScwScenario sc = builtin_s164_safety_contour_wla_scenario();
    sc.wla_area_delimited = false;
    const auto rep = evaluate_safety_contour_wla(sc);
    check(has_issue(rep, "WlaIndicationMissingViolation", ScwIssueSeverity::Invalid),
          "missing WLA area delimitation emits WlaIndicationMissingViolation");
  }

  {
    ScwScenario sc = builtin_s164_safety_contour_wla_scenario();
    sc.system_date = "2022-11-20";
    sc.force_expired_s104 = true;
    const auto rep = evaluate_safety_contour_wla(sc);
    check(rep.verdict == ScwVerdict::Invalid, "forced expired S-104 yields Invalid");
    check(has_issue(rep, "S104TimestampExpiredViolation", ScwIssueSeverity::Invalid),
          "S104TimestampExpiredViolation emitted");
  }
  {
    ScwScenario sc = builtin_s164_safety_contour_wla_scenario();
    sc.system_date = "2022-11-20";
    sc.force_expired_s104 = false;
    const auto rep = evaluate_safety_contour_wla(sc);
    const auto* z3 = find_zone(rep, "ZONE_S101_S102_S104");
    check(rep.invalid_count == 0, "expired S-104 without force is not Invalid");
    check(z3 && !z3->wla_applied &&
              z3->effective_regime == ScwCoverageRegime::S101PlusS102Only,
          "expired S-104 safely falls back to S-102-only");
  }

  {
    ScwScenario sc;
    sc.user_safety_contour_m = -1.0;
    const auto rep = evaluate_safety_contour_wla(sc);
    check(rep.verdict == ScwVerdict::Invalid, "empty zones / negative contour yields Invalid");
    check(has_issue(rep, "InvalidScenarioConfig", ScwIssueSeverity::Invalid),
          "InvalidScenarioConfig emitted");
  }
  {
    ScwScenario sc = builtin_s164_safety_contour_wla_scenario();
    sc.zones[0].zone_id = sc.zones[1].zone_id;
    sc.samples[0].lat_deg = 95.0;
    const auto rep = evaluate_safety_contour_wla(sc);
    check(has_issue(rep, "InvalidZoneDefinition", ScwIssueSeverity::Invalid),
          "duplicate zone id emits InvalidZoneDefinition");
    check(has_issue(rep, "InvalidSampleDefinition", ScwIssueSeverity::Invalid),
          "invalid sample latitude emits InvalidSampleDefinition");
  }

  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "# S-164 §7.2.1 Safety Contour WLA INI\n"
        "[scenario]\n"
        "scenario_name = INI Safety Contour WLA\n"
        "user_safety_contour_m = 11.4\n"
        "detection_distance_nm = 0.1\n"
        "wla_enabled = true\n"
        "wla_area_delimited = true\n"
        "permanent_wla_indication_shown = true\n"
        "system_date = 2022-11-14\n"
        "\n[zone]\n"
        "zone_id = ZONE_S101_ONLY\nregime = S101Only\n"
        "min_lat = 1.20\nmax_lat = 1.40\nmin_lon = 103.80\nmax_lon = 103.90\n"
        "s101_contours = 5,10,15,20\n"
        "\n[zone]\n"
        "zone_id = ZONE_S101_S102\nregime = S101PlusS102Only\n"
        "min_lat = 1.20\nmax_lat = 1.40\nmin_lon = 103.90\nmax_lon = 104.00\n"
        "\n[zone]\n"
        "zone_id = ZONE_S101_S102_S104\nregime = S101PlusS102PlusS104\n"
        "min_lat = 1.20\nmax_lat = 1.40\nmin_lon = 104.00\nmax_lon = 104.10\n"
        "s104_water_level_m = -0.8\ns104_valid_from = 2022-11-13\ns104_valid_to = 2022-11-15\n"
        "\n[sample]\n"
        "sample_id = SMP_S101\nzone_id = ZONE_S101_ONLY\nlat = 1.30\nlon = 103.85\ncharted_depth_m = 12.0\n"
        "\n[sample]\n"
        "sample_id = SMP_S104_SHOAL\nzone_id = ZONE_S101_S102_S104\nlat = 1.30\nlon = 104.04\ncharted_depth_m = 12.0\n"
        "\n[waypoint]\nname = WP1\nlat = 1.30\nlon = 103.82\n"
        "\n[waypoint]\nname = WP2\nlat = 1.30\nlon = 104.08\n";

    const auto tmp_path =
        std::filesystem::temp_directory_path() / "s164_safety_contour_wla_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini;
    }
    ScwScenario loaded;
    std::string err;
    check(load_safety_contour_wla_file(tmp_path.string(), loaded, err),
          "load_safety_contour_wla_file succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_safety_contour_wla(loaded);
    check(rep.verdict == ScwVerdict::Warning, "loaded INI yields Warning");
    check(rep.zone_count == 3, "loaded INI has 3 zones");
    check(has_alert(rep, "SMP_S101") && has_alert(rep, "SMP_S104_SHOAL"),
          "loaded INI raises S-101 fallback and WLA shoaling alerts");

    ScwScenario bad;
    std::string bad_err;
    check(!parse_safety_contour_wla_ini("[bogus]\na=1\n", bad, bad_err) && !bad_err.empty(),
          "unknown INI section rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_safety_contour_wla: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_safety_contour_wla: ALL CHECKS PASSED\n";
  return 0;
}
