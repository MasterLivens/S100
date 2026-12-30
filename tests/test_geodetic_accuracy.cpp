#include "s100/geodetic_accuracy.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#define CHECK(cond)                                                           \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, \
                   #cond);                                                    \
      std::exit(1);                                                           \
    }                                                                         \
  } while (0)

namespace {

bool has_issue(const s100::GeodeticAccuracyReport& r, const std::string& code,
               s100::GaIssueSeverity sev) {
  for (const auto& i : r.issues) {
    if (i.code == code && i.severity == sev) return true;
  }
  return false;
}

} // namespace

int main() {
  // Helpers
  CHECK(std::abs(s100::normalize_azimuth_deg(-10.0) - 350.0) < 1e-12);
  CHECK(std::abs(s100::normalize_azimuth_deg(360.0) - 0.0) < 1e-12);
  CHECK(std::abs(s100::normalize_lon_deg(190.0) - (-170.0)) < 1e-12);
  CHECK(std::abs(s100::normalize_lon_deg(-190.0) - 170.0) < 1e-12);
  CHECK(std::abs(s100::angular_diff_deg(359.5, 0.5) - 1.0) < 1e-12);
  CHECK(std::abs(s100::iec61174_distance_tolerance_m(1000.0) - 30.0) < 1e-12);
  CHECK(std::abs(s100::iec61174_distance_tolerance_m(50000.0) - 500.0) < 1e-12);
  CHECK(std::string(s100::ga_verdict_name(s100::GaVerdict::Valid)) == "Valid");
  CHECK(std::string(s100::ga_case_kind_name(s100::GaCaseKind::RhumbDirect)) == "RhumbDirect");

  // 1. Built-in S-164 §4.6.1-4.6.3 all 9 official vectors (< 0.5 m and < 0.01 deg)
  {
    const auto suite = s100::builtin_s164_accuracy_suite();
    CHECK(suite.cases.size() == 9);
    const auto rep = s100::validate_geodetic_accuracy(suite);
    CHECK(rep.verdict == s100::GaVerdict::Valid);
    CHECK(rep.invalid_count == 0 && rep.warning_count == 0);
    CHECK(rep.passed_cases == 9 && rep.total_cases == 9);
    for (const auto& ev : rep.evaluations) {
      if (ev.distance_error_m >= 0.5 || ev.bearing_error_deg >= 0.01) {
        std::fprintf(stderr, "Case %s exceeded tight accuracy: err_m=%.4f brg_err=%.4f\n",
                     ev.case_id.c_str(), ev.distance_error_m, ev.bearing_error_deg);
        return 1;
      }
    }
  }

  // 2. Coincident points, antimeridian crossing, equator crossing, rhumb direct round-trip
  {
    std::string err;
    s100::GaInverseResult inv{};
    CHECK(s100::solve_geodesic_inverse({10.0, 20.0}, {10.0, 20.0}, inv, err));
    CHECK(inv.distance_m == 0.0 && inv.forward_azimuth_deg == 0.0 && !inv.near_antipodal);
    CHECK(s100::solve_rhumb_inverse({10.0, 20.0}, {10.0, 20.0}, inv, err));
    CHECK(inv.distance_m == 0.0 && inv.forward_azimuth_deg == 0.0);

    // Antimeridian crossing (179E -> 179W along equator)
    CHECK(s100::solve_geodesic_inverse({0.0, 179.0}, {0.0, -179.0}, inv, err));
    CHECK(inv.distance_m > 220000.0 && inv.distance_m < 225000.0);
    CHECK(std::abs(inv.forward_azimuth_deg - 90.0) < 1e-6);

    CHECK(s100::solve_rhumb_inverse({0.0, 179.0}, {0.0, -179.0}, inv, err));
    CHECK(inv.distance_m > 220000.0 && inv.distance_m < 225000.0);
    CHECK(std::abs(inv.forward_azimuth_deg - 90.0) < 1e-6);

    // Equator crossing + Rhumb Direct round-trip
    const s100::GaPoint p1{-1.0, 10.0}, p2{1.0, 12.0};
    CHECK(s100::solve_rhumb_inverse(p1, p2, inv, err));
    s100::GaDirectResult dir{};
    CHECK(s100::solve_rhumb_direct(p1, inv.distance_m, inv.forward_azimuth_deg, dir, err));
    s100::GaInverseResult check_diff{};
    CHECK(s100::solve_geodesic_inverse(dir.end_point, p2, check_diff, err));
    CHECK(check_diff.distance_m < 0.01);
  }

  // 3. Invalid rules: InvalidSuite, InvalidCoordinates, DistanceToleranceExceeded,
  //    BearingToleranceExceeded, DirectPositionToleranceExceeded
  {
    s100::GaAccuracySuite empty;
    const auto r_empty = s100::validate_geodetic_accuracy(empty);
    CHECK(r_empty.verdict == s100::GaVerdict::Invalid);
    CHECK(has_issue(r_empty, "InvalidSuite", s100::GaIssueSeverity::Invalid));

    s100::GaAccuracySuite bad;
    bad.suite_name = "Negative cases";
    s100::GaAccuracyCase c1;
    c1.case_id = "BadCoords";
    c1.kind = s100::GaCaseKind::GeodesicInverse;
    c1.start = {95.0, 0.0};
    c1.end = {0.0, 0.0};
    bad.cases.push_back(c1);

    s100::GaAccuracyCase c2;
    c2.case_id = "BadDistBrg";
    c2.kind = s100::GaCaseKind::GeodesicInverse;
    c2.start = {0.0, 0.0};
    c2.end = {0.0, 1.0};
    c2.has_expected_distance = true;
    c2.expected_distance_m = 50000.0; // way off from ~111319 m
    c2.has_expected_forward_azimuth = true;
    c2.expected_forward_azimuth_deg = 95.0; // > 1 deg off from 90 deg
    bad.cases.push_back(c2);

    s100::GaAccuracyCase c3;
    c3.case_id = "BadDirect";
    c3.kind = s100::GaCaseKind::GeodesicDirect;
    c3.start = {0.0, 0.0};
    c3.end = {1.0, 1.0};
    c3.input_distance_m = 1000.0;
    c3.input_azimuth_deg = 90.0;
    bad.cases.push_back(c3);

    const auto rep = s100::validate_geodetic_accuracy(bad);
    CHECK(rep.verdict == s100::GaVerdict::Invalid);
    CHECK(has_issue(rep, "InvalidCoordinates", s100::GaIssueSeverity::Invalid));
    CHECK(has_issue(rep, "DistanceToleranceExceeded", s100::GaIssueSeverity::Invalid));
    CHECK(has_issue(rep, "BearingToleranceExceeded", s100::GaIssueSeverity::Invalid));
    CHECK(has_issue(rep, "DirectPositionToleranceExceeded", s100::GaIssueSeverity::Invalid));
  }

  // 4. Frozen Warnings: HighLatitudeRhumbSensitivity & NearAntipodalGeodesic
  {
    s100::GaAccuracySuite wsuite;
    wsuite.suite_name = "Warning cases";
    s100::GaAccuracyCase w1;
    w1.case_id = "HighLatRhumb";
    w1.kind = s100::GaCaseKind::RhumbInverse;
    w1.start = {86.0, 10.0};
    w1.end = {86.5, 12.0};
    wsuite.cases.push_back(w1);

    s100::GaAccuracyCase w2;
    w2.case_id = "AntipodalGeo";
    w2.kind = s100::GaCaseKind::GeodesicInverse;
    w2.start = {0.0, 0.0};
    w2.end = {0.1, 179.8};
    wsuite.cases.push_back(w2);

    const auto rep = s100::validate_geodetic_accuracy(wsuite);
    CHECK(rep.verdict == s100::GaVerdict::Warning);
    CHECK(rep.invalid_count == 0 && rep.warning_count == 2);
    CHECK(has_issue(rep, "HighLatitudeRhumbSensitivity", s100::GaIssueSeverity::Warning));
    CHECK(has_issue(rep, "NearAntipodalGeodesic", s100::GaIssueSeverity::Warning));
  }

  // 5. INI parser + deterministic summary + negative cases
  {
    const std::string ini =
        "\xEF\xBB\xBF# S-164 §4.6 custom suite\n"
        "[suite]\n"
        "name=Custom S-164 Suite\n"
        "[case]\n"
        "id=EqEast\n"
        "description=Equatorial geodesic\n"
        "kind=GeodesicInverse\n"
        "lat1=0.0\n"
        "lon1=0.0\n"
        "lat2=0.0\n"
        "lon2=1.0\n"
        "expected_distance_m=111319.491\n"
        "expected_forward_azimuth_deg=90.0\n"
        "expected_back_azimuth_deg=270.0\n";
    s100::GaAccuracySuite parsed;
    std::string err;
    CHECK(s100::parse_geodetic_accuracy_ini(ini, parsed, err));
    const auto rep = s100::validate_geodetic_accuracy(parsed);
    CHECK(rep.verdict == s100::GaVerdict::Valid);
    const std::string t1 = s100::format_geodetic_accuracy_summary(rep);
    const std::string t2 = s100::format_geodetic_accuracy_summary(rep);
    CHECK(t1 == t2);
    CHECK(t1.find("verdict=Valid") != std::string::npos);

    s100::GaAccuracySuite bad;
    CHECK(!s100::parse_geodetic_accuracy_ini("[bogus]\na=b\n", bad, err));
    CHECK(!err.empty());
    CHECK(!s100::parse_geodetic_accuracy_ini("[case]\nkind=InvalidKind\n", bad, err));
    CHECK(!s100::load_geodetic_accuracy_file("/nonexistent/ga.ini", bad, err));
  }

  std::printf("s164_geodetic_accuracy: ALL CHECKS PASSED\n");
  return 0;
}
