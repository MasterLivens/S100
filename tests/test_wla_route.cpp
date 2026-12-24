#include "s100/wla_route.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int g_failures = 0;

#define CHECK(cond, msg)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "FAIL [line %d]: %s\n", __LINE__, msg);             \
      ++g_failures;                                                            \
    }                                                                          \
  } while (0)

} // namespace

int main() {
  // 1. Mutual exclusion rejection (Planned + Monitored simultaneously)
  {
    s100::WlaRouteScenario sc;
    sc.config.simultaneous_planned_and_monitored = true;
    sc.config.base_utc_iso = "2026-12-24T08:00Z";
    sc.config.check_area_half_width = 5.0;
    sc.config.time_marker_interval_minutes = 30.0;
    sc.waypoints = {{"W1", 0, 0, 0}, {"W2", 100, 0, 60}};
    const auto rep = s100::evaluate_wla_route(sc);
    CHECK(!rep.valid && rep.mutual_exclusion_violated, "simultaneous Planned+Monitored rejected");
  }

  // 2. Monitored PlannedSchedule off-schedule caution vs OwnShipAdjusted shift
  {
    s100::WlaRouteScenario sc;
    sc.config.route_mode = s100::WlaRouteMode::Monitored;
    sc.config.monitored_schedule = s100::MonitoredScheduleMode::PlannedSchedule;
    sc.config.own_ship_schedule_delta_minutes = 15.0;
    sc.config.off_schedule_tolerance_minutes = 5.0;
    sc.config.base_utc_iso = "2026-12-24T08:00Z";
    sc.config.check_area_half_width = 10.0;
    sc.config.time_marker_interval_minutes = 30.0;
    sc.waypoints = {{"W1", 0, 0, 0}, {"W2", 100, 0, 60}};
    const auto rep_caut = s100::evaluate_wla_route(sc);
    CHECK(rep_caut.valid && rep_caut.off_schedule_caution, "off-schedule caution triggered");
    CHECK(rep_caut.permanent_wla_indication == "WLA from 08:00 24 Dec 2026 to 09:00 24 Dec 2026",
          "PlannedSchedule keeps base window");

    sc.config.monitored_schedule = s100::MonitoredScheduleMode::OwnShipAdjusted;
    const auto rep_shift = s100::evaluate_wla_route(sc);
    CHECK(rep_shift.valid && !rep_shift.off_schedule_caution, "OwnShipAdjusted suppresses caution");
    CHECK(rep_shift.permanent_wla_indication == "WLA from 08:15 24 Dec 2026 to 09:15 24 Dec 2026",
          "OwnShipAdjusted shifts window by +15 min");
  }

  // 3. Corridor [ti-tu/2, ti+tu/2] & overlap shoaler-wins rule + DEPWL
  {
    s100::WlaRouteScenario sc;
    sc.config.route_mode = s100::WlaRouteMode::Planned;
    sc.config.base_utc_iso = "2026-12-24T08:00Z";
    sc.config.check_area_half_width = 10.0;
    sc.config.time_marker_interval_minutes = 30.0;
    sc.config.s101_vertical_datum = "LAT";
    sc.config.s102_vertical_datum = "LAT";
    sc.config.s104_vertical_datum = "LAT";
    sc.waypoints = {{"W1", 0, 0, 0}, {"W2", 60, 0, 60}};

    // Cell straddles x=15 (covered by both t0=0 corridor [0..15] and t1=30 corridor [15..45])
    sc.s102_cells.push_back({"C_OVLP", {10, -2, 20, 2}, 10.0, "LAT"});
    // Cell outside WLA route (x=200), covered by S-102 only
    sc.s102_cells.push_back({"C_S102_ONLY", {190, -5, 210, 5}, 12.3, "LAT"});

    // S-104 records: at t=5 wl=+1.2m; at t=25 wl=+0.4m (shoaler!)
    sc.s104_records.push_back({"WL_T0", {0, -20, 60, 20}, 5.0, 1.2, "LAT"});
    sc.s104_records.push_back({"WL_T1", {0, -20, 60, 20}, 25.0, 0.4, "LAT"});
    sc.s104_records.push_back({"WL_HIGH", {0, -20, 60, 20}, 45.0, 2.5, "LAT"});

    // 4. S-101 depth replacements (Point S-102 only, Curve WLA, Surface partial outside min protection)
    sc.s101_features.push_back({"F_SND_102", "Sounding East", s100::S101FeaturePrimitive::Point,
                                {200, 0, 200, 0}, s100::S101AdjustedAttrKind::ValueOfSounding,
                                14.0, "LAT", false, false});
    sc.s101_features.push_back({"F_DEP_WLA", "Fairway Depth", s100::S101FeaturePrimitive::Curve,
                                {12, 0, 18, 0}, s100::S101AdjustedAttrKind::DepthRangeMinimumValue,
                                11.0, "LAT", false, false});
    sc.s101_features.push_back({"F_SURF_PART", "Shoal Patch", s100::S101FeaturePrimitive::Surface,
                                {12, -1, 18, 1}, s100::S101AdjustedAttrKind::DepthRangeMinimumValue,
                                9.5, "LAT", true, true});

    // 5. S-101 Height / VerticalClearanceValue (max WL = 2.5 -> 20 - 2.5 = 17.5; + incompatible datum)
    sc.s101_features.push_back({"F_BRIDGE", "Main Bridge", s100::S101FeaturePrimitive::Curve,
                                {15, -5, 15, 5}, s100::S101AdjustedAttrKind::VerticalClearanceValue,
                                20.0, "LAT", false, false});
    sc.s101_features.push_back({"F_BAD_DATUM", "Old Pier Light", s100::S101FeaturePrimitive::Point,
                                {15, 0, 15, 0}, s100::S101AdjustedAttrKind::Height,
                                15.0, "MHHW", false, false});

    const auto rep = s100::evaluate_wla_route(sc);
    CHECK(rep.valid, "scenario valid");
    CHECK(rep.depwl_color_token == "DEPWL", "DEPWL color token");
    CHECK(rep.depwl_cells.size() == 1, "1 cell inside route WLA corridor");
    CHECK(rep.depwl_cells[0].overlap_shoaler_applied && rep.overlap_resolved_count == 1,
          "overlap shoaler applied");
    CHECK(std::abs(rep.depwl_cells[0].adjusted_depth_m - 10.4) < 1e-6,
          "shoaler overlap depth == 10.0 + 0.4 = 10.4");

    // Verify S-101 adjustments
    CHECK(rep.s101_adjustments[0].used_s102_only &&
              std::abs(rep.s101_adjustments[0].adjusted_value_m - 12.3) < 1e-6 &&
              rep.s101_adjustments[0].pick_provenance.find("[S-102]") != std::string::npos,
          "S-102 only sounding replacement + [S-102] provenance");
    CHECK(rep.s101_adjustments[1].used_wla &&
              std::abs(rep.s101_adjustments[1].adjusted_value_m - 10.4) < 1e-6 &&
              rep.s101_adjustments[1].pick_provenance.find("[WLA from ") != std::string::npos,
          "WLA depth replacement + [WLA from ...] provenance");
    CHECK(rep.s101_adjustments[2].used_wla &&
              std::abs(rep.s101_adjustments[2].adjusted_value_m - 9.5) < 1e-6,
          "partial outside min(original=9.5, wla=10.4) == 9.5");
    CHECK(rep.s101_adjustments[3].used_wla &&
              std::abs(rep.s101_adjustments[3].adjusted_value_m - 17.5) < 1e-6 &&
              rep.s101_adjustments[3].pick_provenance.find("LAT [WLA from ") != std::string::npos,
          "clearance uses max(s104_wl)=2.5 -> 17.5 m + datum provenance");
    CHECK(rep.s101_adjustments[4].datum_incompatible && !rep.s101_adjustments[4].adjusted,
          "incompatible datum skips height adjustment");
    CHECK(rep.incompatible_vertical_datums_notified &&
              rep.incompatible_vertical_datums_text == "Incompatible vertical datums",
          "Incompatible vertical datums permanent notification");

    // 6. Legend datum collapse vs enumerate
    CHECK(rep.legend_datums_collapsed, "identical S-101/S-102/S-104 datums collapsed");
    sc.config.s104_vertical_datum = "MSL";
    const auto rep_enum = s100::evaluate_wla_route(sc);
    CHECK(!rep_enum.legend_datums_collapsed &&
              rep_enum.legend_vertical_datum_summary.find("S-104=MSL") != std::string::npos,
          "different datums enumerated");
  }

  // 7. INI valid/invalid parsing + deterministic text formatting
  {
    const std::string ini =
        "[route]\n"
        "mode = monitored\n"
        "monitored_schedule = planned\n"
        "own_ship_delta_min = 12\n"
        "off_schedule_tolerance_min = 5\n"
        "base_utc = 2026-12-24T08:00Z\n"
        "half_width = 10\n"
        "time_step_min = 30\n"
        "s101_datum = LAT\n"
        "s102_datum = LAT\n"
        "s104_datum = LAT\n"
        "\n"
        "[waypoint]\n"
        "id = WP1\n"
        "x = 0\n"
        "y = 0\n"
        "eta_min = 0\n"
        "\n"
        "[waypoint]\n"
        "id = WP2\n"
        "x = 60\n"
        "y = 0\n"
        "eta_min = 60\n"
        "\n"
        "[s102_cell]\n"
        "id = C1\n"
        "min_x = 10\n"
        "min_y = -2\n"
        "max_x = 20\n"
        "max_y = 2\n"
        "depth_m = 10.0\n"
        "\n"
        "[s104_record]\n"
        "id = R1\n"
        "min_x = 0\n"
        "min_y = -20\n"
        "max_x = 60\n"
        "max_y = 20\n"
        "time_min = 10\n"
        "water_level_m = 1.5\n"
        "\n"
        "[s101_feature]\n"
        "id = F1\n"
        "name = Bridge A\n"
        "primitive = curve\n"
        "min_x = 15\n"
        "min_y = -5\n"
        "max_x = 15\n"
        "max_y = 5\n"
        "attr = clearance\n"
        "value_m = 20.0\n"
        "datum = LAT\n";

    s100::WlaRouteScenario sc;
    std::string err;
    CHECK(s100::parse_wla_route_spec_text(ini, &sc, &err), "valid INI parses");
    const auto rep = s100::evaluate_wla_route(sc);
    const std::string t1 = s100::format_wla_route_text(rep);
    const std::string t2 = s100::format_wla_route_text(rep);
    CHECK(t1 == t2, "format_wla_route_text deterministic");
    CHECK(t1.find("WLA from 08:00 24 Dec 2026 to 09:00 24 Dec 2026") != std::string::npos, "text has WLA window");
    CHECK(t1.find("Off-Schedule Caution: ACTIVE") != std::string::npos, "text has caution");

    s100::WlaRouteScenario bad;
    CHECK(!s100::parse_wla_route_spec_text("[route]\nmode=planned\nbase_utc=bad\nhalf_width=5\ntime_step_min=10\n", &bad, &err),
          "bad base_utc rejected");
    CHECK(!s100::parse_wla_route_spec_text("[route]\nmode=planned\nbase_utc=2026-12-24T08:00Z\nhalf_width=5\ntime_step_min=10\n[waypoint]\nid=W1\nx=0\ny=0\neta_min=0\n", &bad, &err),
          "fewer than 2 waypoints rejected");
    CHECK(!s100::parse_wla_route_spec_text("[bogus]\nx=1\n", &bad, &err), "unknown section rejected");
  }

  if (g_failures > 0) {
    std::fprintf(stderr, "Total failures: %d\n", g_failures);
    return 1;
  }
  std::printf("s100_wla_route: ALL CHECKS PASSED\n");
  return 0;
}
