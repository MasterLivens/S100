#include "s100/check_area_extension.hpp"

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
  // 1. Accuracy switch OFF -> 0 m extension
  {
    s100::CheckAreaExtensionScenario sc;
    sc.config.take_accuracy_into_account = false;
    sc.config.base_distance_m = 100.0;
    sc.waypoints = {{"W1", 0, 0}, {"W2", 500, 0}};
    sc.s101_zones.push_back({"Z_A2", {0, -200, 500, 200}, s100::CatzocCategory::A2, std::nullopt});
    const auto rep = s100::evaluate_check_area_extension(sc);
    CHECK(rep.segments.size() == 1, "1 segment when accuracy OFF");
    CHECK(rep.segments[0].source == s100::ExtensionSource::Disabled, "source Disabled");
    CHECK(std::abs(rep.segments[0].total_extension_m) < 1e-9, "0 m extension");
    CHECK(std::abs(rep.segments[0].effective_distance_m - 100.0) < 1e-9, "eff == 100 m");
  }

  // 2. S-101 Table 3 all defaults (A1=5, A2=20, B=50, C/D/U=500, S-98 100+20=120m) & explicit HPU
  {
    CHECK(s100::catzoc_table3_extension_m(s100::CatzocCategory::A1) == 5.0, "A1=5");
    CHECK(s100::catzoc_table3_extension_m(s100::CatzocCategory::A2) == 20.0, "A2=20");
    CHECK(s100::catzoc_table3_extension_m(s100::CatzocCategory::B) == 50.0, "B=50");
    CHECK(s100::catzoc_table3_extension_m(s100::CatzocCategory::C) == 500.0, "C=500");
    CHECK(s100::catzoc_table3_extension_m(s100::CatzocCategory::D) == 500.0, "D=500");
    CHECK(s100::catzoc_table3_extension_m(s100::CatzocCategory::U) == 500.0, "U=500");

    s100::CheckAreaExtensionScenario sc;
    sc.config.depth_data_mode = s100::DepthDataMode::S101Only;
    sc.config.base_distance_m = 100.0;
    sc.waypoints = {{"W1", 0, 0}, {"W2", 600, 0}};
    sc.s101_zones.push_back({"Z_A2", {0, -200, 300, 200}, s100::CatzocCategory::A2, std::nullopt});
    sc.s101_zones.push_back({"Z_HPU", {300, -200, 600, 200}, s100::CatzocCategory::B, 12.0});
    const auto rep = s100::evaluate_check_area_extension(sc);
    CHECK(rep.segments.size() == 2 && rep.boundary_transition_count == 1, "2 segments, 1 transition");
    CHECK(std::abs(rep.segments[0].effective_distance_m - 120.0) < 1e-9, "100 + A2(20) = 120 m");
    CHECK(rep.segments[1].source == s100::ExtensionSource::S101ExplicitHpu &&
              std::abs(rep.segments[1].effective_distance_m - 112.0) < 1e-9,
          "explicit HPU overrides Table 3 -> 112 m");
  }

  // 3-5. S-102 QBC substitution + S-101 fallback + S-104 additive + Fig 10 segmentation + Fig 9 hazards
  {
    s100::CheckAreaExtensionScenario sc;
    sc.config.mode = s100::CheckAreaMode::RoutePlan;
    sc.config.depth_data_mode = s100::DepthDataMode::S102AndS104Adjusted;
    sc.config.base_distance_m = 100.0;
    sc.waypoints = {{"W1", 0, 0}, {"W2", 900, 0}};

    sc.s101_zones.push_back({"Z1_A2", {0, -300, 600, 300}, s100::CatzocCategory::A2, std::nullopt});
    sc.s101_zones.push_back({"Z2_B", {600, -300, 900, 300}, s100::CatzocCategory::B, std::nullopt});
    // S-102 QBC covers [0..300] with 8m; [300..600] has no uncertainty_fixed -> fallback to S-101 A2 (20m)
    sc.s102_zones.push_back({"QBC_1", {0, -300, 300, 300}, 8.0});
    sc.s102_zones.push_back({"QBC_EMPTY", {300, -300, 600, 300}, std::nullopt});
    // S-104 covers [0..600] with +15m additive
    sc.s104_zones.push_back({"S104_1", {0, -300, 600, 300}, 15.0});

    // Hazards: BaseHit (y=80), ExtendedOnly (x=450, y=130 -> base=100, eff=100+20+15=135), Clear (y=400)
    sc.hazards.push_back({"H_BASE", "Rock Inner", 150, 80});
    sc.hazards.push_back({"H_EXT", "Wreck Margin", 450, 130});
    sc.hazards.push_back({"H_CLR", "Far Buoy", 750, 400});

    const auto rep = s100::evaluate_check_area_extension(sc);
    CHECK(rep.segments.size() == 3, "3 exact Fig 10 segments");
    CHECK(rep.boundary_transition_count == 2, "2 boundary transitions");
    CHECK(rep.segments[0].source == s100::ExtensionSource::S102QbcPlusS104 &&
              std::abs(rep.segments[0].effective_distance_m - 123.0) < 1e-9,
          "seg 0: 100 + 8(S-102) + 15(S-104) = 123 m");
    CHECK(rep.segments[1].source == s100::ExtensionSource::S101FallbackPlusS104 &&
              std::abs(rep.segments[1].effective_distance_m - 135.0) < 1e-9,
          "seg 1: 100 + 20(S-101 fallback) + 15(S-104) = 135 m");
    CHECK(rep.segments[2].source == s100::ExtensionSource::S101FallbackFromS102 &&
              std::abs(rep.segments[2].effective_distance_m - 150.0) < 1e-9,
          "seg 2: 100 + 50(S-101 B fallback) = 150 m");
    CHECK(rep.s101_fallback_segment_count == 2, "2 S-101 fallback segments");
    CHECK(rep.s104_additive_segment_count == 2, "2 S-104 additive segments");
    CHECK(rep.base_hit_count == 1 && rep.extended_only_hit_count == 1, "1 BaseHit + 1 ExtendedOnly");
    CHECK(rep.hazards[0].status == s100::HazardCheckStatus::BaseHit, "H_BASE is BaseHit");
    CHECK(rep.hazards[1].status == s100::HazardCheckStatus::ExtendedOnly && rep.hazards[1].extended_only,
          "H_EXT is ExtendedOnly");
    CHECK(rep.hazards[2].status == s100::HazardCheckStatus::Clear, "H_CLR is Clear");
  }

  // RouteMonitor mode with speed * time
  {
    s100::CheckAreaExtensionScenario sc;
    sc.config.mode = s100::CheckAreaMode::RouteMonitor;
    sc.config.depth_data_mode = s100::DepthDataMode::S102Substituted;
    sc.config.base_distance_m = 100.0;
    sc.own_ship = {0.0, 0.0, 90.0, 0.0, 10.0, 50.0}; // 500 m East
    sc.s102_zones.push_back({"QBC_E", {0, -100, 500, 100}, 6.0});
    const auto rep = s100::evaluate_check_area_extension(sc);
    CHECK(rep.segments.size() == 1 &&
              rep.segments[0].source == s100::ExtensionSource::S102Qbc &&
              std::abs(rep.segments[0].effective_distance_m - 106.0) < 1e-9,
          "RouteMonitor speed*time lookahead + S102 QBC");
  }

  // 6. INI valid & invalid + deterministic text formatting
  {
    const std::string ini =
        "[check_area]\n"
        "mode = route_plan\n"
        "depth_mode = s102_s104_adjusted\n"
        "take_accuracy = true\n"
        "base_distance_m = 100\n"
        "[waypoint]\nid = W1\nx_m = 0\ny_m = 0\n"
        "[waypoint]\nid = W2\nx_m = 600\ny_m = 0\n"
        "[s101_zoc]\nid = Z1\nmin_x = 0\nmin_y = -200\nmax_x = 600\nmax_y = 200\ncatzoc = A2\n"
        "[s102_qbc]\nid = Q1\nmin_x = 0\nmin_y = -200\nmax_x = 300\nmax_y = 200\nuncertainty_fixed_m = 8\n"
        "[s104_unc]\nid = U1\nmin_x = 0\nmin_y = -200\nmax_x = 600\nmax_y = 200\nuncertainty_fixed_m = 15\n"
        "[hazard]\nid = H1\nname = Wreck\nx_m = 450\ny_m = 130\n";

    s100::CheckAreaExtensionScenario sc;
    std::string err;
    CHECK(s100::parse_check_area_extension_spec_text(ini, &sc, &err), "valid INI parses");
    const auto rep = s100::evaluate_check_area_extension(sc);
    const std::string t1 = s100::format_check_area_extension_text(rep);
    const std::string t2 = s100::format_check_area_extension_text(rep);
    CHECK(t1 == t2, "format_check_area_extension_text deterministic");
    CHECK(t1.find("EXTENDED_ONLY") != std::string::npos, "text contains EXTENDED_ONLY");

    s100::CheckAreaExtensionScenario bad;
    CHECK(!s100::parse_check_area_extension_spec_text("[check_area]\nbase_distance_m=-10\n", &bad, &err),
          "negative base_distance_m rejected");
    CHECK(!s100::parse_check_area_extension_spec_text("[check_area]\nmode=route_plan\nbase_distance_m=100\n[s102_qbc]\nid=Q\nmin_x=0\nmin_y=0\nmax_x=10\nmax_y=10\nuncertainty_fixed_m=-1\n", &bad, &err),
          "negative uncertainty rejected");
    CHECK(!s100::parse_check_area_extension_spec_text("[bogus]\nx=1\n", &bad, &err),
          "unknown section rejected");
  }

  if (g_failures > 0) {
    std::fprintf(stderr, "Total failures: %d\n", g_failures);
    return 1;
  }
  std::printf("s100_check_area_extension: ALL CHECKS PASSED\n");
  return 0;
}
