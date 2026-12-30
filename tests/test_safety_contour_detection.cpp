#include "s100/safety_contour_detection.hpp"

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

bool has_issue(const SafetyContourDetectionReport& rep, const std::string& code,
               ScdIssueSeverity sev) {
  for (const auto& iss : rep.issues) {
    if (iss.code == code && iss.severity == sev) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. Built-in §7.2 RoutePlanning (SafetyContourLS: 11 m, 0.5 NM, WP11/WP24/WP25/WP26)
  {
    const ScdScenario sc = builtin_s164_safety_contour_scenario(ScdEvalMode::RoutePlanning);
    const SafetyContourDetectionReport rep = evaluate_safety_contour_detection(sc);
    check(rep.verdict == ScdVerdict::Warning, "builtin §7.2 verdict is Warning (override)");
    check(rep.invalid_count == 0, "builtin §7.2 invalid_count == 0");
    check(rep.notification_count == 2, "builtin §7.2 detects both 11m contours on ARSPC");
    check(rep.crossing_count == 2, "both 11m contours are crossed");
    check(rep.largest_scale_override_count == 2, "both notifications override display scale");
    check(rep.superseded_overview_contour_count == 1, "overview 11m contour superseded");
    check(has_issue(rep, "LargestScaleOverridesDisplayCell", ScdIssueSeverity::Warning),
          "LargestScaleOverridesDisplayCell emitted");
    for (const auto& n : rep.notifications) {
      check(n.kind == ScdNotificationKind::Indication, "RoutePlanning emits Indication");
      check(n.source_cell_id == "101AA00ARSPC.000", "source cell is ARSPC");
      check(n.crossed && n.distance_nm == 0.0, "crossed contour reports 0.0 NM");
    }
    const std::string txt = format_safety_contour_detection_summary(rep);
    check(txt.find("S-164 Safety Contour Detection Report") != std::string::npos,
          "summary header present");
  }

  // 2. Built-in §7.3 RouteMonitoring (SafetyContourMonLS -> Alarm)
  {
    const ScdScenario sc = builtin_s164_safety_contour_scenario(ScdEvalMode::RouteMonitoring);
    const SafetyContourDetectionReport rep = evaluate_safety_contour_detection(sc);
    check(rep.verdict == ScdVerdict::Warning, "builtin §7.3 verdict is Warning");
    check(rep.invalid_count == 0, "builtin §7.3 invalid_count == 0");
    check(rep.notification_count == 1, "builtin §7.3 detects SAF_11M along lookahead");
    check(rep.notifications[0].kind == ScdNotificationKind::Alarm, "RouteMonitoring emits Alarm");
    check(rep.notifications[0].source_cell_id == "101AA00SAFCO.000", "Alarm comes from SAFCO");
    check(rep.superseded_overview_contour_count == 1, "overview contour superseded in §7.3");
  }

  // 3. §7.1 Multi-step safety contour settings (0 / 6 / 11 / 13 / 43 m) + next-deeper fallback
  {
    ScdScenario sc = builtin_s164_safety_contour_scenario(ScdEvalMode::RoutePlanning);
    sc.display_scale = 45000;
    sc.displayed_cell_id = "101AA00ARSPC.000";
    sc.waypoints = {{"WP1", 54.60, 10.50}, {"WP2", 54.60, 11.05}};
    sc.detection_distance_nm = 0.1;

    const double exact_levels[] = {0.0, 6.0, 11.0, 13.0, 43.0};
    for (double lv : exact_levels) {
      sc.safety_contour_m = lv;
      const auto rep = evaluate_safety_contour_detection(sc);
      check(rep.verdict == ScdVerdict::Valid, "exact depth level on display scale is Valid");
      check(rep.notification_count >= 1, "exact depth level detects crossing");
      check(std::fabs(rep.notifications[0].effective_contour_m - lv) < 1e-6,
            "effective contour matches selected depth");
    }

    // Non-existent 8.0 m -> resolves to next deeper 11.0 m with SafetyContourValueNotInDataset
    sc.safety_contour_m = 8.0;
    const auto rep8 = evaluate_safety_contour_detection(sc);
    check(rep8.verdict == ScdVerdict::Warning, "8m fallback triggers Warning");
    check(has_issue(rep8, "SafetyContourValueNotInDataset", ScdIssueSeverity::Warning),
          "SafetyContourValueNotInDataset emitted for 8m");
    check(rep8.notification_count == 2 && std::fabs(rep8.notifications[0].effective_contour_m - 11.0) < 1e-6,
          "8m resolves to next deeper 11m contour");

    // Deeper than deepest (60 m) -> falls back to deepest available 43 m
    sc.safety_contour_m = 60.0;
    const auto rep60 = evaluate_safety_contour_detection(sc);
    check(has_issue(rep60, "SafetyContourValueNotInDataset", ScdIssueSeverity::Warning),
          "SafetyContourValueNotInDataset emitted for 60m");
    check(rep60.notification_count == 1 && std::fabs(rep60.notifications[0].effective_contour_m - 43.0) < 1e-6,
          "60m resolves to deepest available 43m contour");
  }

  // 4. DisplayScaleFallbackViolation negative case
  {
    ScdScenario sc = builtin_s164_safety_contour_scenario(ScdEvalMode::RoutePlanning);
    sc.restrict_to_display_cell = true;
    const auto rep = evaluate_safety_contour_detection(sc);
    check(rep.verdict == ScdVerdict::Invalid, "restrict_to_display_cell yields Invalid");
    check(has_issue(rep, "DisplayScaleFallbackViolation", ScdIssueSeverity::Invalid),
          "DisplayScaleFallbackViolation emitted");
  }

  // 5. NoEncCoverageOnSegment warning
  {
    ScdScenario sc = builtin_s164_safety_contour_scenario(ScdEvalMode::RoutePlanning);
    sc.waypoints.push_back({"WP_OUT", 56.5, 13.5});
    const auto rep = evaluate_safety_contour_detection(sc);
    check(has_issue(rep, "NoEncCoverageOnSegment", ScdIssueSeverity::Warning),
          "NoEncCoverageOnSegment emitted");
  }

  // 6. Invalid config / cell / contour / coordinates
  {
    ScdScenario sc;
    sc.display_scale = 0;
    sc.safety_contour_m = -2.0;
    sc.detection_distance_nm = -0.1;
    const auto rep = evaluate_safety_contour_detection(sc);
    check(rep.verdict == ScdVerdict::Invalid, "bad scenario yields Invalid");
    check(has_issue(rep, "InvalidScenarioConfig", ScdIssueSeverity::Invalid),
          "InvalidScenarioConfig emitted");
  }
  {
    ScdScenario sc = builtin_s164_safety_contour_scenario(ScdEvalMode::RoutePlanning);
    sc.cells[0].min_lat_deg = 60.0;
    sc.cells[0].max_lat_deg = 50.0;
    sc.contours[0].points.resize(1);
    sc.waypoints[0].lat_deg = 95.0;
    const auto rep = evaluate_safety_contour_detection(sc);
    check(has_issue(rep, "InvalidCellDefinition", ScdIssueSeverity::Invalid),
          "InvalidCellDefinition emitted");
    check(has_issue(rep, "InvalidContourDefinition", ScdIssueSeverity::Invalid),
          "InvalidContourDefinition emitted");
    check(has_issue(rep, "InvalidCoordinates", ScdIssueSeverity::Invalid),
          "InvalidCoordinates emitted");
  }

  // 7. UTF-8 INI parse & file load using std::filesystem::temp_directory_path()
  {
    const std::string ini =
        "\xEF\xBB\xBF"
        "# S-164 §7 Safety Contour INI\n"
        "[scenario]\n"
        "scenario_name = INI Contour Test\n"
        "mode = RoutePlanning\n"
        "displayed_cell_id = OVR\n"
        "display_scale = 350000\n"
        "safety_contour_m = 8.0\n"
        "detection_distance_nm = 0.5\n"
        "\n[cell]\n"
        "cell_id = OVR\nmin_lat = 54.0\nmax_lat = 55.0\nmin_lon = 10.0\nmax_lon = 11.0\nmax_display_scale = 350000\n"
        "\n[cell]\n"
        "cell_id = DET\nmin_lat = 54.4\nmax_lat = 54.8\nmin_lon = 10.4\nmax_lon = 10.8\nmax_display_scale = 45000\n"
        "\n[contour]\n"
        "contour_id = C11\ncell_id = DET\ndepth_m = 11.0\npoints = 54.50,10.60;54.70,10.60\n"
        "\n[waypoint]\nname = W1\nlat = 54.60\nlon = 10.50\n"
        "\n[waypoint]\nname = W2\nlat = 54.60\nlon = 10.70\n";

    const auto tmp_path =
        std::filesystem::temp_directory_path() / "s164_safety_contour_detect_test.ini";
    {
      std::ofstream ofs(tmp_path, std::ios::binary);
      ofs << ini;
    }
    ScdScenario loaded;
    std::string err;
    check(load_safety_contour_detection_file(tmp_path.string(), loaded, err),
          "load_safety_contour_detection_file succeeds");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);

    const auto rep = evaluate_safety_contour_detection(loaded);
    check(rep.verdict == ScdVerdict::Warning, "loaded INI yields Warning");
    check(rep.notification_count == 1 && rep.notifications[0].contour_id == "C11",
          "loaded INI detects C11 via 8m->11m fallback");
    check(has_issue(rep, "SafetyContourValueNotInDataset", ScdIssueSeverity::Warning),
          "loaded INI emits SafetyContourValueNotInDataset");

    ScdScenario bad;
    std::string bad_err;
    check(!parse_safety_contour_detection_ini("[bogus]\na=1\n", bad, bad_err) && !bad_err.empty(),
          "unknown INI section rejected");
  }

  if (g_failures > 0) {
    std::cerr << "s164_safety_contour_detection: " << g_failures << " FAILED\n";
    return 1;
  }
  std::cout << "s164_safety_contour_detection: ALL CHECKS PASSED\n";
  return 0;
}
