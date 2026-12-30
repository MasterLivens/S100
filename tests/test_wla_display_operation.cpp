#include "s100/wla_display_operation.hpp"

#include <cmath>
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

bool has_issue(const s100::WlaDisplayOperationReport& r,
               s100::WdoIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

}  // namespace

int main() {
  using namespace s100;

  // 1. Direct helper tests: depth (+wl) vs vertical clearance (-wl)
  check(std::fabs(compute_wla_adjusted_value(false, 10.6, 1.2) - 11.8) < 1e-6, "depth raw + wl");
  check(std::fabs(compute_wla_adjusted_value(true, 25.0, 1.4) - 23.6) < 1e-6, "clearance raw - wl");

  // 2. Builtin S-164 §3.10 reference suite
  {
    const WdoScenario sc = builtin_s164_wla_display_operation_scenario();
    const auto rep = evaluate_wla_display_operation(sc);
    check(rep.verdict == WdoVerdict::Warning, "builtin suite verdict is Warning");
    check(rep.invalid_count == 0, "builtin suite has 0 invalids");
    check(rep.warning_count == 3, "builtin suite has 3 frozen warnings");
    check(rep.enable_check_count == 1, "enable_check_count == 1");
    check(rep.adjustment_count == 4, "adjustment_count == 4");
    check(rep.time_period_count == 1, "time_period_count == 1");
    check(rep.accepted_datum_count == 1, "accepted_datum_count == 1 (SE)");
    check(rep.rejected_datum_count == 3, "rejected_datum_count == 3 (NW)");
    check(rep.route_plan_count == 2, "route_plan_count == 2");
    check(rep.route_shoal_warning_count == 1, "route_shoal_warning_count == 1 (low water)");
    check(rep.time_period_results.size() == 1 &&
              std::fabs(rep.time_period_results[0].conservative_wl_m - 0.3) < 1e-6,
          "conservative min WL == 0.3m");
    check(has_issue(rep, WdoIssueSeverity::Warning, "WlaActivePermanentNotice"),
          "WlaActivePermanentNotice warning");
    check(has_issue(rep, WdoIssueSeverity::Warning, "IncompatibleDatasetsRejected"),
          "IncompatibleDatasetsRejected warning");
    check(has_issue(rep, WdoIssueSeverity::Warning, "RouteShoalUnderWla"),
          "RouteShoalUnderWla warning");

    const std::string text = format_wla_display_operation_summary(rep);
    check(text.find("S-164 WLA Display & Operation Report") != std::string::npos, "summary title");
    check(text.find("102AA005X01SE.H5") != std::string::npos, "summary mentions SE dataset");
  }

  // 3. Clean Valid scenario (no warnings, no invalids)
  {
    WdoScenario sc;
    sc.scenario_name = "Clean Valid";
    sc.enable_checks.push_back(WdoEnableCheck{"EN_OFF", false, 2, 11.4, 100.0, false, false, "", ""});
    sc.adjustments.push_back(WdoAdjustmentItem{"A1", false, 12.0, 0.5, WdoPickSource::S104AndS102, true, 12.5});
    sc.datum_datasets.push_back(WdoDatumDataset{"102AA005X01SE.H5", "LAT", "LAT", true, true});
    sc.route_plans.push_back(WdoRoutePlanCheck{"RP_OK", "101AA00X01NW.000", "2021-11-08T12:00:00Z",
                                               11.0, 11.4, 12.0, 0.5, true, false});
    const auto rep = evaluate_wla_display_operation(sc);
    check(rep.verdict == WdoVerdict::Valid, "clean scenario verdict is Valid");
    check(rep.invalid_count == 0 && rep.warning_count == 0, "clean scenario has 0 issues");
  }

  // 4. Negative: all hard Invalid rules
  {
    WdoScenario empty;
    const auto rep = evaluate_wla_display_operation(empty);
    check(rep.verdict == WdoVerdict::Invalid, "empty scenario Invalid");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "InvalidScenarioConfig"), "InvalidScenarioConfig");
  }
  {
    WdoScenario sc;
    sc.enable_checks.push_back(WdoEnableCheck{"EN_BAD", true, 2, 11.4, 100.0, false, false, "", ""});
    sc.adjustments.push_back(WdoAdjustmentItem{"ADJ_BAD", true, 25.0, 1.4, WdoPickSource::None, true, 26.4});
    sc.time_periods.push_back(WdoTimePeriodCheck{
        "TP_BAD", "2021-11-08T14:00:00Z", "2021-11-08T12:30:00Z", {}, 11.0, 11.4, false, false, 0.0});
    sc.datum_datasets.push_back(WdoDatumDataset{"NW_BAD.H5", "LAT", "MSL", true, true});
    sc.datum_datasets.push_back(WdoDatumDataset{"SE_BAD.H5", "LAT", "LAT", true, false});
    sc.route_plans.push_back(WdoRoutePlanCheck{
        "RP_BAD", "101AA00X01NW.000", "2021-11-08T06:00:00Z", 11.0, 11.4, 10.9, 0.2, true, false});
    sc.route_plans.push_back(WdoRoutePlanCheck{
        "RP_BAD_CFG", "", "2021-11-08T06:00:00Z", -5.0, -1.0, 10.0, 0.0, false, false});

    const auto rep = evaluate_wla_display_operation(sc);
    check(rep.verdict == WdoVerdict::Invalid, "all-negative verdict is Invalid");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "MissingWlaPermanentIndication"), "MissingWlaPermanentIndication");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "MissingWlaBoundary"), "MissingWlaBoundary");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "MissingLegendVerticalDatum"), "MissingLegendVerticalDatum");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "MissingPickReportSource"), "MissingPickReportSource");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "AdjustedDepthMismatch"), "AdjustedDepthMismatch");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "InvalidTimePeriod"), "InvalidTimePeriod");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "IncompatibleDatumAccepted"), "IncompatibleDatumAccepted");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "CompatibleDatumRejected"), "CompatibleDatumRejected");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "RouteWlaCheckMismatch"), "RouteWlaCheckMismatch");
    check(has_issue(rep, WdoIssueSeverity::Invalid, "InvalidScenarioConfig"), "InvalidScenarioConfig");
  }

  // 5. UTF-8 BOM INI round-trip via std::filesystem::temp_directory_path() + invalid INI rejection
  {
    const std::string ini_bom =
        "\xEF\xBB\xBF"
        "# S-164 §3.10 INI\n"
        "[scenario]\n"
        "scenario_name = WLA INI Roundtrip\n"
        "\n[enable]\n"
        "check_id = EN1\n"
        "wla_enabled = true\n"
        "interop_level = 2\n"
        "safety_contour_m = 11.4\n"
        "wla_boundary_m = 100.0\n"
        "permanent_indication_shown = true\n"
        "wla_boundary_shown = true\n"
        "s102_legend_datum = LAT\n"
        "s104_legend_datum = LAT\n"
        "\n[adjustment]\n"
        "item_id = ADJ1\n"
        "is_vertical_clearance = false\n"
        "raw_value_m = 10.6\n"
        "water_level_m = 1.2\n"
        "pick_source = S104AndS102\n"
        "observed_adjusted_m = 11.8\n"
        "\n[time_period]\n"
        "check_id = TP1\n"
        "start_utc = 2021-11-08T12:30:00Z\n"
        "end_utc = 2021-11-08T14:00:00Z\n"
        "window_water_levels_m = 0.8, 0.3, 0.6\n"
        "raw_depth_m = 11.0\n"
        "safety_contour_m = 11.4\n"
        "permanent_time_period_indication = true\n"
        "observed_conservative_wl_m = 0.3\n"
        "\n[datum]\n"
        "dataset_id = 104AA005X01NW.H5\n"
        "reference_vertical_datum = LAT\n"
        "dataset_vertical_datum = MSL\n"
        "observed_accepted = false\n"
        "\n[route_plan]\n"
        "plan_id = RP_LOW\n"
        "cell_id = 101AA00X01NW.000\n"
        "departure_utc = 2021-11-08T06:00:00Z\n"
        "speed_kn = 11.0\n"
        "safety_contour_m = 11.4\n"
        "min_leg_raw_depth_m = 10.9\n"
        "water_level_at_eta_m = 0.2\n"
        "observed_shoal_warning = true\n";

    const auto tmp_path = std::filesystem::temp_directory_path() / "s164_wdo_unit_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      check(static_cast<bool>(ofs), "open temp INI for write");
      ofs << ini_bom;
    }

    WdoScenario loaded;
    std::string err;
    check(load_wla_display_operation_file(tmp_path.string(), loaded, err), "load UTF-8 BOM INI succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_wla_display_operation(loaded);
    check(rep.verdict == WdoVerdict::Warning, "INI scenario verdict is Warning");
    check(rep.invalid_count == 0, "INI scenario has 0 invalids");
    check(rep.warning_count == 3, "INI scenario has 3 frozen warnings");

    WdoScenario bad;
    std::string bad_err;
    check(!parse_wla_display_operation_ini("[unknown]\na = 1\n", bad, bad_err), "unknown section rejected");
    check(!bad_err.empty(), "unknown section populates error");
    check(!parse_wla_display_operation_ini("[adjustment]\npick_source = BadSrc\n", bad, bad_err),
          "invalid pick_source rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_wla_display_operation: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_wla_display_operation: ALL CHECKS PASSED\n";
  return 0;
}
