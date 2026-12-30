#include "s100/polar_regions.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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

bool has_issue(const s100::PolarRegionsReport& r, s100::PlIssueSeverity sev,
               const std::string& code) {
  for (const auto& iss : r.issues) {
    if (iss.severity == sev && iss.code == code) return true;
  }
  return false;
}

void test_polar_stereographic_and_mercator_math() {
  std::string err;
  s100::PlXY xy;
  s100::PlLatLon ll;

  // North pole exact (0, 0) and inverse -> (90, cm)
  CHECK(s100::polar_stereographic_forward(90.0, 25.0, true, 15.0, xy, err));
  CHECK(std::fabs(xy.x_m) < 1e-12 && std::fabs(xy.y_m) < 1e-12);
  CHECK(s100::polar_stereographic_inverse(0.0, 0.0, true, 15.0, ll, err));
  CHECK(std::fabs(ll.lat_deg - 90.0) < 1e-12 && std::fabs(ll.lon_deg - 15.0) < 1e-12);

  // South pole exact (0, 0) and inverse -> (-90, cm)
  CHECK(s100::polar_stereographic_forward(-90.0, -40.0, false, -30.0, xy, err));
  CHECK(std::fabs(xy.x_m) < 1e-12 && std::fabs(xy.y_m) < 1e-12);
  CHECK(s100::polar_stereographic_inverse(0.0, 0.0, false, -30.0, ll, err));
  CHECK(std::fabs(ll.lat_deg + 90.0) < 1e-12 && std::fabs(ll.lon_deg + 30.0) < 1e-12);

  // Extreme high-lat round-trip north & south (89°22'N 90°E, 85°N 25°E, -88.5°S -120°W)
  const double pts[3][3] = {
      {89.0 + 22.0 / 60.0, 90.0, 1.0},
      {85.0, 25.0, 1.0},
      {-88.5, -120.0, 0.0},
  };
  for (const auto& p : pts) {
    const bool north = (p[2] > 0.5);
    CHECK(s100::polar_stereographic_forward(p[0], p[1], north, 0.0, xy, err));
    CHECK(s100::polar_stereographic_inverse(xy.x_m, xy.y_m, north, 0.0, ll, err));
    CHECK(std::fabs(ll.lat_deg - p[0]) < 1e-7);
    CHECK(std::fabs(ll.lon_deg - p[1]) < 1e-7);
  }

  // Mercator <= 85° allowed; > 85° rejected
  CHECK(s100::mercator_forward(85.0, 25.0, 0.0, xy, err));
  CHECK(s100::mercator_inverse(xy.x_m, xy.y_m, 0.0, ll, err));
  CHECK(std::fabs(ll.lat_deg - 85.0) < 1e-7 && std::fabs(ll.lon_deg - 25.0) < 1e-7);
  CHECK(!s100::mercator_forward(85.1, 25.0, 0.0, xy, err));
  CHECK(!s100::mercator_forward(-85.01, 0.0, 0.0, xy, err));

  // Meridian convergence
  CHECK(std::fabs(s100::polar_meridian_convergence_deg(
                      s100::PlProjection::PolarStereographicNorth, 90.0, 10.0) - 80.0) < 1e-9);
  CHECK(std::fabs(s100::polar_meridian_convergence_deg(
                      s100::PlProjection::PolarStereographicSouth, 90.0, 10.0) + 80.0) < 1e-9);
  CHECK(std::fabs(s100::polar_meridian_convergence_deg(
                      s100::PlProjection::Mercator, 90.0, 10.0)) < 1e-9);
}

void test_builtin_polar_suite() {
  const auto suite = s100::builtin_s164_polar_regions_suite();
  const auto r = s100::evaluate_polar_regions(suite);
  CHECK(r.verdict == s100::PlVerdict::Warning);
  CHECK(r.invalid_count == 0);
  CHECK(r.warning_count > 0);
  CHECK(r.total_cases == 5);
  CHECK(r.polar_capable_cases == 3);
  CHECK(r.suppressed_cases == 1);
  CHECK(r.overscale_cases == 2);

  CHECK(has_issue(r, s100::PlIssueSeverity::Warning, "PolarBoundaryClipped"));
  CHECK(has_issue(r, s100::PlIssueSeverity::Warning, "PolarOverscaleActive"));
  CHECK(has_issue(r, s100::PlIssueSeverity::Warning, "ExtremeHighLatitudeConvergence"));

  for (const auto& ev : r.evaluations) {
    CHECK(ev.round_trip_error_m <= s100::kPolarRoundTripTolMeters);
  }

  const std::string s = s100::format_polar_regions_summary(r);
  CHECK(s.find("verdict=Warning") != std::string::npos);
  CHECK(s.find("PolarData2_NorthPole") != std::string::npos);
}

void test_invalid_hard_rules_and_clean_valid() {
  // Clean Valid case (polar-capable at 86°N, 1:3M viewing 1:3M)
  {
    s100::PlSuite s;
    s.suite_name = "CleanPolar";
    s.cases.push_back(s100::PlViewportCase{
        "CLEAN-1", "101AA00NPOL3.000", true,
        s100::PlProjection::PolarStereographicNorth, 0.0, 86.0, 20.0,
        80.0, 90.0, 3000000, 3000000, true});
    const auto r = s100::evaluate_polar_regions(s);
    CHECK(r.verdict == s100::PlVerdict::Valid);
    CHECK(r.invalid_count == 0 && r.warning_count == 0);
  }

  // Empty suite -> InvalidSuite
  {
    s100::PlSuite empty;
    const auto r = s100::evaluate_polar_regions(empty);
    CHECK(r.verdict == s100::PlVerdict::Invalid);
    CHECK(has_issue(r, s100::PlIssueSeverity::Invalid, "InvalidSuite"));
  }

  // MercatorAbove85Violation, UnapprovedPolarDisplayViolation, ProjectionHemisphereMismatch, InvalidInput
  {
    s100::PlSuite s;
    s.suite_name = "Violations";
    // Non-polar ECDIS with suppresses_above_85=false at 87°N Mercator -> both MercatorAbove85 + UnapprovedPolarDisplay
    s.cases.push_back(s100::PlViewportCase{
        "V1", "101AA00NPOL3.000", false,
        s100::PlProjection::Mercator, 0.0, 87.0, 20.0,
        80.0, 90.0, 3000000, 3000000, false});
    // Hemisphere mismatch: North stereo on southern viewport
    s.cases.push_back(s100::PlViewportCase{
        "V2", "101AA00SPOL3.000", true,
        s100::PlProjection::PolarStereographicNorth, 0.0, -86.0, 10.0,
        -90.0, -80.0, 3000000, 3000000, true});
    // InvalidInput: bad scales
    s.cases.push_back(s100::PlViewportCase{
        "V3", "101AA00NPOL3.000", true,
        s100::PlProjection::PolarStereographicNorth, 0.0, 86.0, 10.0,
        90.0, 80.0, 0, 0, true});

    const auto r = s100::evaluate_polar_regions(s);
    CHECK(r.verdict == s100::PlVerdict::Invalid);
    CHECK(has_issue(r, s100::PlIssueSeverity::Invalid, "MercatorAbove85Violation"));
    CHECK(has_issue(r, s100::PlIssueSeverity::Invalid, "UnapprovedPolarDisplayViolation"));
    CHECK(has_issue(r, s100::PlIssueSeverity::Invalid, "ProjectionHemisphereMismatch"));
    CHECK(has_issue(r, s100::PlIssueSeverity::Invalid, "InvalidInput"));
  }
}

void test_ini_parse_and_file_io() {
  const std::string ini =
      "\xEF\xBB\xBF"
      "# S-164 §3.11 INI\n"
      "[suite]\n"
      "name = Custom Polar INI\n"
      "[case]\n"
      "id = Polar1\n"
      "cell_id = 101AA00NPOL3.000\n"
      "polar_capability = false\n"
      "projection = Mercator\n"
      "central_meridian_deg = 0.0\n"
      "center_lat = 85.0\n"
      "center_lon = 25.0\n"
      "cell_min_lat = 80.0\n"
      "cell_max_lat = 90.0\n"
      "cell_max_display_scale = 3000000\n"
      "display_scale = 500000\n"
      "suppresses_above_85 = true\n"
      "[case]\n"
      "id = Polar2\n"
      "cell_id = 101AA00NPOL3.000\n"
      "polar_capability = true\n"
      "projection = PolarStereographicNorth\n"
      "central_meridian_deg = 0.0\n"
      "center_lat = 89.366667\n"
      "center_lon = 90.0\n"
      "cell_min_lat = 80.0\n"
      "cell_max_lat = 90.0\n"
      "cell_max_display_scale = 3000000\n"
      "display_scale = 3000000\n";

  s100::PlSuite s;
  std::string err;
  CHECK(s100::parse_polar_regions_ini(ini, s, err));
  CHECK(s.cases.size() == 2);
  const auto r = s100::evaluate_polar_regions(s);
  CHECK(r.verdict == s100::PlVerdict::Warning);
  CHECK(r.invalid_count == 0);

  // Portable temp file via std::filesystem::temp_directory_path()
  const auto tmp_file =
      std::filesystem::temp_directory_path() / "test_s164_polar_regions_unit.ini";
  {
    std::ofstream ofs(tmp_file, std::ios::binary | std::ios::trunc);
    CHECK(ofs.is_open());
    ofs << ini;
  }
  s100::PlSuite s_file;
  CHECK(s100::load_polar_regions_file(tmp_file.string(), s_file, err));
  CHECK(s_file.cases.size() == 2);
  std::error_code rm_ec;
  std::filesystem::remove(tmp_file, rm_ec);

  // Error cases
  s100::PlSuite bad;
  CHECK(!s100::parse_polar_regions_ini("[bogus]\nk=v\n", bad, err));
  CHECK(!s100::parse_polar_regions_ini("[case]\nprojection=Transverse\n", bad, err));
  CHECK(!s100::parse_polar_regions_ini("[case]\ncenter_lat=nan\n", bad, err));
  CHECK(!s100::load_polar_regions_file(
      (std::filesystem::temp_directory_path() / "nonexistent_s164_pl_99999.ini").string(),
      bad, err));
}

} // namespace

int main() {
  test_polar_stereographic_and_mercator_math();
  test_builtin_polar_suite();
  test_invalid_hard_rules_and_clean_valid();
  test_ini_parse_and_file_io();
  std::printf("s164_polar_regions: ALL CHECKS PASSED\n");
  return 0;
}
