#include "s100/data_limits.hpp"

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
  // 1. Full ENC coverage (overlapping union covers 100%) -> no NODATA03, no "No ENC Available"
  {
    s100::DataLimitsScenario sc;
    sc.viewport.bounds = {0.0, 0.0, 100.0, 100.0};
    sc.viewport.has_waters = true;
    sc.official_enc_regions.push_back({"ENC_W", {0.0, 0.0, 60.0, 100.0}});
    sc.official_enc_regions.push_back({"ENC_E", {40.0, 0.0, 100.0, 100.0}});
    const auto rep = s100::evaluate_data_limits(sc);
    CHECK(std::abs(rep.enc_coverage_ratio - 1.0) < 1e-9, "full ENC coverage ratio == 1.0");
    CHECK(!rep.has_enc_no_data, "no ENC no-data when fully covered");
    CHECK(!rep.nodata_fill_active, "NODATA03 inactive when fully covered");
    CHECK(!rep.indication_no_enc_available, "No ENC Available inactive when fully covered");
    CHECK(!rep.indication_refer_to_official, "Refer to official chart inactive");
  }

  // 2. Partial ENC coverage over waters -> NODATA03/NODTA + "No ENC Available"
  {
    s100::DataLimitsScenario sc;
    sc.viewport.bounds = {0.0, 0.0, 100.0, 100.0};
    sc.viewport.has_waters = true;
    sc.official_enc_regions.push_back({"ENC_1", {0.0, 0.0, 50.0, 100.0}});
    const auto rep = s100::evaluate_data_limits(sc);
    CHECK(std::abs(rep.enc_coverage_ratio - 0.5) < 1e-9, "partial ENC coverage ratio == 0.5");
    CHECK(rep.has_enc_no_data && rep.nodata_fill_active, "NODATA03 active on partial coverage");
    CHECK(rep.nodata_pattern == "NODATA03", "pattern == NODATA03");
    CHECK(rep.nodata_color_token == "NODTA", "color token == NODTA");
    CHECK(rep.indication_no_enc_available, "No ENC Available active over waters");

    // Non-waters viewport suppresses No ENC Available
    sc.viewport.has_waters = false;
    const auto rep_land = s100::evaluate_data_limits(sc);
    CHECK(rep_land.nodata_fill_active, "NODATA03 still active");
    CHECK(!rep_land.indication_no_enc_available, "No ENC Available suppressed when has_waters=false");
  }

  // 3. Non-official S-101 region visible -> NONHODAT + "Refer to official chart" + CCW auto-reversal
  {
    s100::DataLimitsScenario sc;
    sc.viewport.bounds = {0.0, 0.0, 100.0, 100.0};
    sc.official_enc_regions.push_back({"ENC_FULL", {0.0, 0.0, 100.0, 100.0}});
    sc.non_official_regions.push_back(
        {"NO_CW", {10.0, 10.0, 40.0, 40.0}, s100::BoundaryWinding::Clockwise});
    sc.non_official_regions.push_back(
        {"NO_CCW", {50.0, 50.0, 90.0, 90.0}, s100::BoundaryWinding::CounterClockwise});
    sc.non_official_regions.push_back(
        {"NO_OUTSIDE", {200.0, 200.0, 250.0, 250.0}, s100::BoundaryWinding::CounterClockwise});

    const auto rep = s100::evaluate_data_limits(sc);
    CHECK(rep.nonhodat_boundaries.size() == 2, "2 visible NONHODAT boundaries");
    CHECK(rep.reversed_boundary_count == 1, "1 CCW boundary auto-reversed");
    CHECK(rep.nonhodat_boundaries[0].line_style == "NONHODAT", "CW line style NONHODAT");
    CHECK(!rep.nonhodat_boundaries[0].orientation_reversed, "CW not reversed");
    CHECK(rep.nonhodat_boundaries[1].orientation_reversed, "CCW reversed");
    CHECK(rep.nonhodat_boundaries[1].normalized_winding == s100::BoundaryWinding::Clockwise,
          "CCW normalized to Clockwise");
    CHECK(rep.nonhodat_boundaries[1].stroke_on_non_official_side, "stroke on non-official side");
    CHECK(rep.indication_refer_to_official, "Refer to official chart active with NONHODAT");
  }

  // 4. Display consists solely of non-ENC S-100 data (zero official ENC) -> Refer to official chart
  {
    s100::DataLimitsScenario sc;
    sc.viewport.bounds = {0.0, 0.0, 100.0, 100.0};
    sc.viewport.has_waters = true;
    s100::NonEncProductLimitSpec s102;
    s102.product = "S-102";
    s102.is_gridded = true;
    s102.show_no_data = true;
    s102.has_coverage_rect = true;
    s102.coverage_bounds = {0.0, 0.0, 100.0, 100.0};
    sc.non_enc_products.push_back(s102);

    const auto rep = s100::evaluate_data_limits(sc);
    CHECK(rep.enc_coverage_ratio <= 1e-9, "zero official ENC coverage");
    CHECK(rep.indication_no_enc_available, "No ENC Available active");
    CHECK(rep.indication_refer_to_official, "Refer to official chart active for non-ENC-only display");
  }

  // 5. Non-ENC independent toggles, visual differentiation, gridded fill exemption, all-or-none
  {
    s100::DataLimitsScenario sc;
    sc.viewport.bounds = {0.0, 0.0, 100.0, 100.0};
    sc.official_enc_regions.push_back({"ENC_FULL", {0.0, 0.0, 100.0, 100.0}});

    s100::NonEncProductLimitSpec s102;
    s102.product = "S-102";
    s102.is_gridded = true;
    s102.show_no_data = true;
    s102.has_coverage_rect = true;
    s102.coverage_bounds = {0.0, 0.0, 80.0, 100.0};
    s102.interior_fill_cell_count = 42;
    sc.non_enc_products.push_back(s102);

    s100::NonEncProductLimitSpec s104;
    s104.product = "S-104";
    s104.is_gridded = true;
    s104.show_no_data = false;
    s104.has_coverage_rect = true;
    s104.coverage_bounds = {0.0, 0.0, 100.0, 100.0};
    s104.interior_fill_cell_count = 15;
    sc.non_enc_products.push_back(s104);

    s100::NonEncProductLimitSpec s111;
    s111.product = "S-111";
    s111.is_gridded = true;
    s111.show_no_data = true;
    s111.show_non_official_boundary = true;
    s111.has_non_official_data = true;
    s111.has_coverage_rect = true;
    s111.coverage_bounds = {0.0, 0.0, 100.0, 100.0};
    s111.interior_fill_cell_count = 8;
    sc.non_enc_products.push_back(s111);

    s100::NonEncProductLimitSpec s124;
    s124.product = "S-124";
    s124.is_gridded = false;
    s124.show_no_data = false;
    s124.show_non_official_boundary = true;
    s124.has_non_official_data = true;
    sc.non_enc_products.push_back(s124);

    s100::NonEncProductLimitSpec s129;
    s129.product = "S-129";
    s129.is_gridded = false;
    s129.show_no_data = true;
    sc.non_enc_products.push_back(s129);

    const auto rep = s100::evaluate_data_limits(sc);
    CHECK(rep.visual_style_collisions == 0, "zero visual style collisions across S-102/104/111/124/129");
    CHECK(rep.all_or_none_consistent, "all-or-none consistent when all enabled");
    CHECK(rep.non_enc_assessments[0].visual_style_token == "LIM_S102_BATHY_DASH", "S-102 token");
    CHECK(rep.non_enc_assessments[0].interior_fill_ignored, "S-102 gridded interior fill ignored");
    CHECK(rep.non_enc_assessments[0].emit_no_data_limit, "S-102 emits exterior no-data limit");
    CHECK(rep.non_enc_assessments[1].interior_fill_ignored, "S-104 gridded interior fill ignored");
    CHECK(!rep.non_enc_assessments[1].emit_no_data_limit, "S-104 no-data toggle OFF");
    CHECK(!rep.non_enc_assessments[2].emit_no_data_limit,
          "S-111 full extent with interior fill cells does NOT emit interior no-data limit");
    CHECK(rep.non_enc_assessments[2].emit_non_official_boundary, "S-111 non-official boundary emitted");
    CHECK(rep.non_enc_assessments[3].visual_style_token == "LIM_S124_NAVWARN_FRAME", "S-124 token");
    CHECK(rep.non_enc_assessments[4].visual_style_token == "LIM_S129_UKC_HATCH", "S-129 token");

    // All-or-none conflict branch
    sc.non_enc_products[1].limit_governance_enabled = false;
    const auto rep_conflict = s100::evaluate_data_limits(sc);
    CHECK(!rep_conflict.all_or_none_consistent, "all-or-none detects mixed enabled/disabled");
    CHECK(rep_conflict.consistency_detail.find("S-104") != std::string::npos,
          "consistency detail names conflicting product S-104");
  }

  // 6. INI valid & invalid parsing + deterministic text formatting
  {
    const std::string ini =
        "# Sample S-98 §12.5 spec\n"
        "[viewport]\n"
        "min_x = 0\n"
        "min_y = 0\n"
        "max_x = 100\n"
        "max_y = 100\n"
        "has_waters = true\n"
        "\n"
        "[enc_region]\n"
        "id = ENC_OFF_01\n"
        "min_x = 0\n"
        "min_y = 0\n"
        "max_x = 60\n"
        "max_y = 100\n"
        "\n"
        "[non_official_region]\n"
        "id = PRIV_01\n"
        "min_x = 60\n"
        "min_y = 0\n"
        "max_x = 100\n"
        "max_y = 100\n"
        "winding = ccw\n"
        "\n"
        "[product_limit]\n"
        "product = S-102\n"
        "gridded = true\n"
        "show_no_data = true\n"
        "min_x = 0\n"
        "min_y = 0\n"
        "max_x = 80\n"
        "max_y = 100\n"
        "interior_fill_cells = 12\n";

    s100::DataLimitsScenario sc;
    std::string err;
    CHECK(s100::parse_data_limits_spec_text(ini, &sc, &err), "valid INI parses");
    const auto rep = s100::evaluate_data_limits(sc);
    const std::string txt1 = s100::format_data_limits_text(rep);
    const std::string txt2 = s100::format_data_limits_text(rep);
    CHECK(txt1 == txt2, "format_data_limits_text deterministic");
    CHECK(txt1.find("ENC Coverage: 60.00%") != std::string::npos, "text has 60.00% coverage");
    CHECK(txt1.find("NODATA03/NODTA: ACTIVE") != std::string::npos, "text has NODATA03/NODTA ACTIVE");
    CHECK(txt1.find("Indication [No ENC Available]: ACTIVE") != std::string::npos, "text has No ENC Available");
    CHECK(txt1.find("Indication [Refer to official chart]: ACTIVE") != std::string::npos, "text has Refer to official chart");
    CHECK(txt1.find("Reversed Orientations: 1") != std::string::npos, "text has Reversed Orientations: 1");
    CHECK(txt1.find("LIM_S102_BATHY_DASH") != std::string::npos, "text has S-102 token");

    // Invalid INI checks
    s100::DataLimitsScenario bad;
    CHECK(!s100::parse_data_limits_spec_text("[enc_region]\nid=A\nmin_x=0\nmin_y=0\nmax_x=1\nmax_y=1\n", &bad, &err),
          "missing [viewport] rejected");
    CHECK(!s100::parse_data_limits_spec_text("[viewport]\nmin_x=10\nmin_y=0\nmax_x=5\nmax_y=10\n", &bad, &err),
          "inverted viewport bounds rejected");
    CHECK(!s100::parse_data_limits_spec_text("[viewport]\nmin_x=0\nmin_y=0\nmax_x=10\nmax_y=10\n[bogus]\nx=1\n", &bad, &err),
          "unknown section rejected");
    CHECK(!s100::parse_data_limits_spec_text("[viewport]\nmin_x=0\nmin_y=0\nmax_x=10\nmax_y=10\n[non_official_region]\nid=N1\nmin_x=0\nmin_y=0\nmax_x=5\nmax_y=5\nwinding=spiral\n", &bad, &err),
          "invalid winding enum rejected");
  }

  if (g_failures > 0) {
    std::fprintf(stderr, "Total failures: %d\n", g_failures);
    return 1;
  }
  std::printf("s100_data_limits: ALL CHECKS PASSED\n");
  return 0;
}
