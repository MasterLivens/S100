#include "s100/physical_display.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

#define CHECK(cond)                                                              \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::cerr << "CHECK failed at " << __FILE__ << ":" << __LINE__ << ": "     \
                << #cond << "\n";                                                \
      std::exit(1);                                                              \
    }                                                                            \
  } while (0)

namespace {

void test_chart_area_and_resolution() {
  // 270x270 mm @ 864x864 px -> s=270, L=3.20 lines/mm exact pass.
  {
    s100::PhysicalDisplayScenario sc;
    sc.display = {"MIN_ECDIS", 270.0, 270.0, 864, 864};
    s100::PhysicalDisplayReport rep;
    std::string err;
    CHECK(s100::evaluate_physical_display(sc, &rep, &err));
    CHECK(rep.size_ok);
    CHECK(rep.resolution_ok);
    CHECK(std::abs(rep.min_lines_per_mm - 3.20) < 1e-9);
    CHECK(rep.overall_pass);
  }

  // 863x864 px -> resolution fail.
  {
    s100::PhysicalDisplayScenario sc;
    sc.display = {"LOW_RES", 270.0, 270.0, 863, 864};
    s100::PhysicalDisplayReport rep;
    std::string err;
    CHECK(s100::evaluate_physical_display(sc, &rep, &err));
    CHECK(rep.size_ok);
    CHECK(!rep.resolution_ok);
    CHECK(!rep.overall_pass);
  }

  // < 270 mm -> size fail.
  {
    s100::PhysicalDisplayScenario sc;
    sc.display = {"SMALL", 269.5, 300.0, 1000, 1000};
    s100::PhysicalDisplayReport rep;
    std::string err;
    CHECK(s100::evaluate_physical_display(sc, &rep, &err));
    CHECK(!rep.size_ok);
    CHECK(!rep.overall_pass);
  }

  // Larger screen 400x300 mm -> s=300, L_min=2.88 lines/mm.
  {
    s100::PhysicalDisplayScenario sc;
    sc.display = {"LARGE", 400.0, 300.0, 1200, 864};
    s100::PhysicalDisplayReport rep;
    std::string err;
    CHECK(s100::evaluate_physical_display(sc, &rep, &err));
    CHECK(std::abs(rep.short_side_mm - 300.0) < 1e-9);
    CHECK(std::abs(rep.min_lines_per_mm - 2.88) < 1e-9);
    CHECK(rep.size_ok && rep.resolution_ok && rep.overall_pass);
  }
}

void test_symbol_pixel_floor_and_chksym01() {
  // pitch = 270 / 864 = 0.3125 mm/px
  s100::PhysicalDisplayScenario sc;
  sc.display = {"ECDIS_270", 270.0, 270.0, 864, 864};
  sc.chksym = {true, 5.0, 5.3125, 4.6875};  // exact +/- 1.0 px -> PASS
  sc.symbols.push_back({"CHKSYM01", 5.0, 16.0});  // 5.0 * 3.20 = 16.0 -> PASS
  sc.symbols.push_back({"BOYSPP", 4.0, 12.8});    // 4.0 * 3.20 = 12.8 -> PASS

  s100::PhysicalDisplayReport rep;
  std::string err;
  CHECK(s100::evaluate_physical_display(sc, &rep, &err));
  CHECK(rep.chksym_checked && rep.chksym_ok);
  CHECK(rep.symbol_pass_count == 2 && rep.symbol_fail_count == 0);
  CHECK(rep.overall_pass);

  // Exceed +/- 1 px on CHKSYM01 & symbol below 16.0 px -> FAIL.
  sc.chksym.measured_x_mm = 5.35;  // > 1.0 px
  sc.symbols[0].drawn_px = 15.5;   // < 16.0 px
  CHECK(s100::evaluate_physical_display(sc, &rep, &err));
  CHECK(!rep.chksym_ok);
  CHECK(rep.symbol_fail_count == 1);
  CHECK(!rep.overall_pass);
}

void test_zoom_size_preservation() {
  CHECK(std::abs(s100::compute_zoom_effective_size(5.0, 0.5, true) - 5.0) < 1e-9);
  CHECK(std::abs(s100::compute_zoom_effective_size(5.0, 0.5, false) - 5.0) < 1e-9);
  CHECK(std::abs(s100::compute_zoom_effective_size(5.0, 2.0, true) - 5.0) < 1e-9);
  CHECK(std::abs(s100::compute_zoom_effective_size(5.0, 2.0, false) - 10.0) < 1e-9);

  s100::PhysicalDisplayScenario sc;
  sc.display = {"ECDIS_Z", 360.0, 288.0, 1440, 1152};
  sc.zooms.push_back({"ZoomIn_2x", 2.0, true, 5.0, 5.0, 3.5, 3.5});
  sc.zooms.push_back({"ZoomOut_OK", 0.5, true, 5.0, 5.0, 3.5, 3.5});
  sc.zooms.push_back({"ZoomOut_Shrink", 0.5, true, 5.0, 4.2, 3.5, 3.5});

  s100::PhysicalDisplayReport rep;
  std::string err;
  CHECK(s100::evaluate_physical_display(sc, &rep, &err));
  CHECK(rep.zoom_pass_count == 2);
  CHECK(rep.zoom_fail_count == 1);
  CHECK(!rep.zoom_results[2].pass);
  CHECK(!rep.overall_pass);
}

void test_redraw_time_gate() {
  s100::PhysicalDisplayScenario sc;
  sc.display = {"ECDIS_R", 360.0, 288.0, 1440, 1152};
  sc.redraws.push_back({"RM_4999", s100::RedrawEventKind::RouteMonitoring, 4999.0, false, false});
  sc.redraws.push_back({"RM_5000", s100::RedrawEventKind::RouteMonitoring, 5000.0, true, true});
  sc.redraws.push_back({"MD_6500_OK", s100::RedrawEventKind::MarinerDemand, 6500.0, true, true});
  sc.redraws.push_back({"MD_6500_NO_INFO", s100::RedrawEventKind::MarinerDemand, 6500.0, false, true});
  sc.redraws.push_back({"MD_6500_NO_CONT", s100::RedrawEventKind::MarinerDemand, 6500.0, true, false});

  s100::PhysicalDisplayReport rep;
  std::string err;
  CHECK(s100::evaluate_physical_display(sc, &rep, &err));
  CHECK(rep.redraw_results[0].verdict == s100::RedrawVerdict::Pass);
  CHECK(rep.redraw_results[1].verdict == s100::RedrawVerdict::Fail);
  CHECK(rep.redraw_results[2].verdict == s100::RedrawVerdict::PassWithNotice);
  CHECK(rep.redraw_results[3].verdict == s100::RedrawVerdict::Fail);
  CHECK(rep.redraw_results[4].verdict == s100::RedrawVerdict::Fail);
  CHECK(rep.redraw_pass_count == 1);
  CHECK(rep.redraw_notice_count == 1);
  CHECK(rep.redraw_fail_count == 3);
  CHECK(!rep.overall_pass);
}

void test_ini_parse_and_determinism() {
  const std::string ini = R"(
[display]
display_id = BRIDGE_27_INCH
width_mm = 400.0
height_mm = 300.0
width_px = 1600
height_px = 1200

[chksym]
target_mm = 5.0
measured_x_mm = 5.10
measured_y_mm = 4.95

[symbol]
name = CHKSYM01
nominal_mm = 5.0
drawn_px = 20.0

[zoom]
label = ZoomOut_0.5x
zoom_factor = 0.5
hold_constant = true
nominal_symbol_mm = 5.0
observed_symbol_mm = 5.0
nominal_text_mm = 3.5
observed_text_mm = 3.5

[redraw]
label = RouteMon
kind = route_monitoring
elapsed_ms = 1200

[redraw]
label = HeavyDemand
kind = mariner_demand
elapsed_ms = 6200
mariner_informed = true
route_monitoring_continued = true
)";

  s100::PhysicalDisplayScenario sc;
  std::string err;
  CHECK(s100::parse_physical_display_spec_text(ini, &sc, &err));
  s100::PhysicalDisplayReport r1, r2;
  CHECK(s100::evaluate_physical_display(sc, &r1, &err));
  CHECK(s100::evaluate_physical_display(sc, &r2, &err));
  CHECK(r1.overall_pass);
  const std::string t1 = s100::format_physical_display_text(r1);
  const std::string t2 = s100::format_physical_display_text(r2);
  CHECK(t1 == t2);
  CHECK(t1.find("BRIDGE_27_INCH") != std::string::npos);
  CHECK(t1.find("PASS_NOTICE") != std::string::npos);

  // Malformed INI rejected.
  s100::PhysicalDisplayScenario bad;
  CHECK(!s100::parse_physical_display_spec_text("[unknown]\na=1\n", &bad, &err));
  CHECK(!s100::parse_physical_display_spec_text("[symbol]\nname=A\n", &bad, &err));
  CHECK(!s100::parse_physical_display_spec_text("[display]\nwidth_mm=abc\n", &bad, &err));
}

}  // namespace

int main() {
  test_chart_area_and_resolution();
  test_symbol_pixel_floor_and_chksym01();
  test_zoom_size_preservation();
  test_redraw_time_gate();
  test_ini_parse_and_determinism();
  std::cout << "s100_physical_display: ALL CHECKS PASSED\n";
  return 0;
}
