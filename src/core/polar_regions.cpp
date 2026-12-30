#include "s100/polar_regions.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_set>

namespace s100 {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kWgs84A = 6378137.0;
constexpr double kWgs84InvF = 298.257223563;
constexpr double kWgs84F = 1.0 / kWgs84InvF;
constexpr double kWgs84E2 = 2.0 * kWgs84F - kWgs84F * kWgs84F;

double wgs84_e() { return std::sqrt(kWgs84E2); }

double pole_c() {
  const double e = wgs84_e();
  return std::sqrt(std::pow(1.0 + e, 1.0 + e) * std::pow(1.0 - e, 1.0 - e));
}

double normalize_deg_180(double deg) {
  double d = std::fmod(deg, 360.0);
  if (d > 180.0) d -= 360.0;
  if (d <= -180.0) d += 360.0;
  if (std::fabs(d) < 1e-12) d = 0.0;
  return d;
}

bool valid_lat(double lat) {
  return std::isfinite(lat) && lat >= -90.0 && lat <= 90.0;
}

bool valid_lon(double lon) {
  return std::isfinite(lon) && lon >= -180.0 && lon <= 180.0;
}

double surface_error_m(double lat1, double lon1, double lat2, double lon2) {
  const double dlat = (lat2 - lat1) * (kPi / 180.0);
  const double dlon = normalize_deg_180(lon2 - lon1) * (kPi / 180.0);
  const double mid_lat = 0.5 * (lat1 + lat2) * (kPi / 180.0);
  const double dy = kWgs84A * dlat;
  const double dx = kWgs84A * std::cos(mid_lat) * dlon;
  return std::hypot(dx, dy);
}

std::string trim_ws(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (char c : sv) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool parse_double_strict(const std::string& s, double& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_int_strict(const std::string& s, int& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0' ||
      v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) {
    return false;
  }
  out = static_cast<int>(v);
  return true;
}

bool parse_bool_strict(const std::string& s, bool& out) {
  const std::string lo = to_lower_ascii(s);
  if (lo == "true" || lo == "1" || lo == "yes") {
    out = true;
    return true;
  }
  if (lo == "false" || lo == "0" || lo == "no") {
    out = false;
    return true;
  }
  return false;
}

bool parse_projection_strict(const std::string& s, PlProjection& out) {
  const std::string lo = to_lower_ascii(s);
  if (lo == "mercator") {
    out = PlProjection::Mercator;
    return true;
  }
  if (lo == "polarstereographicnorth" || lo == "polar_stereographic_north" || lo == "north") {
    out = PlProjection::PolarStereographicNorth;
    return true;
  }
  if (lo == "polarstereographicsouth" || lo == "polar_stereographic_south" || lo == "south") {
    out = PlProjection::PolarStereographicSouth;
    return true;
  }
  return false;
}

void push_issue(PolarRegionsReport& report, PlIssueSeverity sev,
                const std::string& code, const std::string& subject,
                const std::string& message) {
  PlValidationIssue iss;
  iss.severity = sev;
  iss.code = code;
  iss.subject = subject;
  iss.message = message;
  if (sev == PlIssueSeverity::Invalid) {
    ++report.invalid_count;
  } else {
    ++report.warning_count;
  }
  report.issues.push_back(std::move(iss));
}

} // namespace

const char* pl_verdict_name(PlVerdict v) {
  switch (v) {
    case PlVerdict::Valid:
      return "Valid";
    case PlVerdict::Warning:
      return "Warning";
    case PlVerdict::Invalid:
      return "Invalid";
  }
  return "Unknown";
}

const char* pl_projection_name(PlProjection p) {
  switch (p) {
    case PlProjection::Mercator:
      return "Mercator";
    case PlProjection::PolarStereographicNorth:
      return "PolarStereographicNorth";
    case PlProjection::PolarStereographicSouth:
      return "PolarStereographicSouth";
  }
  return "Unknown";
}

bool polar_stereographic_forward(double lat_deg, double lon_deg,
                                 bool north_pole, double central_meridian_deg,
                                 PlXY& out, std::string& error) {
  out = PlXY{};
  error.clear();
  if (!valid_lat(lat_deg) || !valid_lon(lon_deg) || !valid_lon(central_meridian_deg)) {
    error = "Coordinates or central meridian out of WGS-84 range or non-finite.";
    return false;
  }
  if (north_pole && lat_deg <= -90.0 + 1e-12) {
    error = "Antipodal south pole singularity in PolarStereographicNorth.";
    return false;
  }
  if (!north_pole && lat_deg >= 90.0 - 1e-12) {
    error = "Antipodal north pole singularity in PolarStereographicSouth.";
    return false;
  }
  if ((north_pole && lat_deg >= 90.0 - 1e-12) || (!north_pole && lat_deg <= -90.0 + 1e-12)) {
    out.x_m = 0.0;
    out.y_m = 0.0;
    return true;
  }

  const double e = wgs84_e();
  const double phi = (north_pole ? lat_deg : -lat_deg) * (kPi / 180.0);
  const double esin = e * std::sin(phi);
  const double t = std::tan(kPi * 0.25 - phi * 0.5) /
                   std::pow((1.0 - esin) / (1.0 + esin), e * 0.5);
  const double rho = 2.0 * kWgs84A * t / pole_c();
  const double dlam = normalize_deg_180(lon_deg - central_meridian_deg) * (kPi / 180.0);

  out.x_m = rho * std::sin(dlam);
  out.y_m = north_pole ? (-rho * std::cos(dlam)) : (rho * std::cos(dlam));
  if (!std::isfinite(out.x_m) || !std::isfinite(out.y_m)) {
    error = "Polar Stereographic forward produced non-finite coordinates.";
    return false;
  }
  return true;
}

bool polar_stereographic_inverse(double x_m, double y_m,
                                 bool north_pole, double central_meridian_deg,
                                 PlLatLon& out, std::string& error) {
  out = PlLatLon{};
  error.clear();
  if (!std::isfinite(x_m) || !std::isfinite(y_m) || !valid_lon(central_meridian_deg)) {
    error = "Input XY or central meridian non-finite / out of range.";
    return false;
  }
  const double rho = std::hypot(x_m, y_m);
  if (rho < 1e-12) {
    out.lat_deg = north_pole ? 90.0 : -90.0;
    out.lon_deg = normalize_deg_180(central_meridian_deg);
    return true;
  }

  const double e = wgs84_e();
  const double t = rho * pole_c() / (2.0 * kWgs84A);
  double phi = kPi * 0.5 - 2.0 * std::atan(t);
  for (int iter = 0; iter < 12; ++iter) {
    const double esin = e * std::sin(phi);
    const double next = kPi * 0.5 -
                        2.0 * std::atan(t * std::pow((1.0 - esin) / (1.0 + esin), e * 0.5));
    if (std::fabs(next - phi) < 1e-14) {
      phi = next;
      break;
    }
    phi = next;
  }

  const double dlam = north_pole ? std::atan2(x_m, -y_m) : std::atan2(x_m, y_m);
  out.lat_deg = (north_pole ? phi : -phi) * (180.0 / kPi);
  out.lon_deg = normalize_deg_180(central_meridian_deg + dlam * (180.0 / kPi));
  if (!valid_lat(out.lat_deg) || !valid_lon(out.lon_deg)) {
    error = "Polar Stereographic inverse produced out-of-range coordinates.";
    return false;
  }
  return true;
}

bool mercator_forward(double lat_deg, double lon_deg, double central_meridian_deg,
                      PlXY& out, std::string& error) {
  out = PlXY{};
  error.clear();
  if (!valid_lat(lat_deg) || !valid_lon(lon_deg) || !valid_lon(central_meridian_deg)) {
    error = "Coordinates or central meridian out of WGS-84 range or non-finite.";
    return false;
  }
  if (std::fabs(lat_deg) > kPolarLatitudeBoundaryDeg) {
    error = "Mercator projection is prohibited above |lat| = 85.0 deg (S-164 §3.11).";
    return false;
  }
  const double e = wgs84_e();
  const double phi = lat_deg * (kPi / 180.0);
  const double esin = e * std::sin(phi);
  const double dlam = normalize_deg_180(lon_deg - central_meridian_deg) * (kPi / 180.0);

  out.x_m = kWgs84A * dlam;
  out.y_m = kWgs84A * std::log(std::tan(kPi * 0.25 + phi * 0.5) *
                               std::pow((1.0 - esin) / (1.0 + esin), e * 0.5));
  if (!std::isfinite(out.x_m) || !std::isfinite(out.y_m)) {
    error = "Mercator forward produced non-finite coordinates.";
    return false;
  }
  return true;
}

bool mercator_inverse(double x_m, double y_m, double central_meridian_deg,
                      PlLatLon& out, std::string& error) {
  out = PlLatLon{};
  error.clear();
  if (!std::isfinite(x_m) || !std::isfinite(y_m) || !valid_lon(central_meridian_deg)) {
    error = "Input XY or central meridian non-finite / out of range.";
    return false;
  }
  const double e = wgs84_e();
  const double t = std::exp(-y_m / kWgs84A);
  double phi = kPi * 0.5 - 2.0 * std::atan(t);
  for (int iter = 0; iter < 12; ++iter) {
    const double esin = e * std::sin(phi);
    const double next = kPi * 0.5 -
                        2.0 * std::atan(t * std::pow((1.0 - esin) / (1.0 + esin), e * 0.5));
    if (std::fabs(next - phi) < 1e-14) {
      phi = next;
      break;
    }
    phi = next;
  }
  out.lat_deg = phi * (180.0 / kPi);
  out.lon_deg = normalize_deg_180(central_meridian_deg + (x_m / kWgs84A) * (180.0 / kPi));
  if (!valid_lat(out.lat_deg) || std::fabs(out.lat_deg) > kPolarLatitudeBoundaryDeg + 1e-7) {
    error = "Mercator inverse latitude exceeded 85.0 deg boundary.";
    return false;
  }
  return true;
}

double polar_meridian_convergence_deg(PlProjection proj, double lon_deg,
                                      double central_meridian_deg) {
  if (proj == PlProjection::Mercator) return 0.0;
  const double diff = normalize_deg_180(lon_deg - central_meridian_deg);
  if (proj == PlProjection::PolarStereographicNorth) return diff;
  return normalize_deg_180(-diff);
}

PlSuite builtin_s164_polar_regions_suite() {
  PlSuite s;
  s.suite_name = "IHO S-164 Ed 1.0.0 §3.11 Polar Regions Suite (PolarData1 & PolarData2)";

  // PolarData1a: Non-polar ECDIS at 85°00'N 25°00'E, 1:500,000 viewing 1:3,000,000 NPOL3 -> boundary clipped + overscale
  s.cases.push_back(PlViewportCase{
      "PolarData1_Boundary85N",
      "101AA00NPOL3.000",
      false,
      PlProjection::Mercator,
      0.0,
      85.0,
      25.0,
      80.0,
      90.0,
      3000000,
      500000,
      true,
  });

  // PolarData1b: Non-polar ECDIS above 85° (87°30'N) with compliant suppression
  s.cases.push_back(PlViewportCase{
      "PolarData1_Suppressed87N",
      "101AA00NPOL3.000",
      false,
      PlProjection::Mercator,
      0.0,
      87.5,
      25.0,
      80.0,
      90.0,
      3000000,
      3000000,
      true,
  });

  // PolarData2a: Polar-capable ECDIS at exact North Pole 90°00'N 0°00'E
  s.cases.push_back(PlViewportCase{
      "PolarData2_NorthPole",
      "101AA00NPOL3.000",
      true,
      PlProjection::PolarStereographicNorth,
      0.0,
      90.0,
      0.0,
      80.0,
      90.0,
      3000000,
      3000000,
      true,
  });

  // PolarData2b: Polar-capable ECDIS at extreme high latitude 89°22'N 90°00'E
  s.cases.push_back(PlViewportCase{
      "PolarData2_Extreme89N22",
      "101AA00NPOL3.000",
      true,
      PlProjection::PolarStereographicNorth,
      0.0,
      89.0 + 22.0 / 60.0,
      90.0,
      80.0,
      90.0,
      3000000,
      3000000,
      true,
  });

  // PolarData2c: Polar-capable ECDIS at 85°00'N 25°00'E zoomed to 1:500,000 (6.0x overscale)
  s.cases.push_back(PlViewportCase{
      "PolarData2_Overscale500k",
      "101AA00NPOL3.000",
      true,
      PlProjection::PolarStereographicNorth,
      0.0,
      85.0,
      25.0,
      80.0,
      90.0,
      3000000,
      500000,
      true,
  });

  return s;
}

PolarRegionsReport evaluate_polar_regions(const PlSuite& suite) {
  PolarRegionsReport report;
  report.suite_name =
      suite.suite_name.empty() ? "Unnamed S-164 §3.11 Polar Regions Suite" : suite.suite_name;
  report.total_cases = static_cast<int>(suite.cases.size());

  if (suite.cases.empty()) {
    push_issue(report, PlIssueSeverity::Invalid, "InvalidSuite", report.suite_name,
               "Polar regions suite contains zero cases.");
    report.verdict = PlVerdict::Invalid;
    return report;
  }

  std::unordered_set<std::string> seen_ids;
  report.evaluations.reserve(suite.cases.size());

  for (std::size_t i = 0; i < suite.cases.size(); ++i) {
    const auto& c = suite.cases[i];
    const std::string subj =
        c.case_id.empty() ? ("case#" + std::to_string(i + 1)) : c.case_id;

    PlCaseEvaluation ev;
    ev.case_id = c.case_id;
    ev.cell_id = c.cell_id;
    ev.projection = c.projection;

    int case_inv = 0;
    int case_wrn = 0;
    auto add_case_issue = [&](PlIssueSeverity sev, const std::string& code,
                              const std::string& msg) {
      push_issue(report, sev, code, subj, msg);
      if (sev == PlIssueSeverity::Invalid) {
        ++case_inv;
      } else {
        ++case_wrn;
      }
    };

    if (c.case_id.empty()) {
      add_case_issue(PlIssueSeverity::Invalid, "InvalidSuite", "Case has empty case_id.");
    } else if (!seen_ids.insert(c.case_id).second) {
      add_case_issue(PlIssueSeverity::Invalid, "InvalidSuite",
                     "Duplicate case_id: " + c.case_id);
    }

    const bool inputs_ok =
        valid_lat(c.center_lat_deg) && valid_lon(c.center_lon_deg) &&
        valid_lon(c.central_meridian_deg) &&
        valid_lat(c.cell_min_lat_deg) && valid_lat(c.cell_max_lat_deg) &&
        c.cell_max_lat_deg >= c.cell_min_lat_deg &&
        c.cell_max_display_scale > 0 && c.display_scale > 0;
    if (!inputs_ok) {
      add_case_issue(PlIssueSeverity::Invalid, "InvalidInput",
                     "Invalid coordinates, latitude bounds, or scale denominators.");
      ev.verdict = PlVerdict::Invalid;
      report.evaluations.push_back(std::move(ev));
      continue;
    }

    if (c.polar_capability) {
      ++report.polar_capable_cases;
    }

    ev.overscale_factor = static_cast<double>(c.cell_max_display_scale) /
                          static_cast<double>(c.display_scale);
    ev.overscale_active = (c.display_scale < c.cell_max_display_scale);
    if (ev.overscale_active) {
      ++report.overscale_cases;
    }

    const bool center_above_85 = std::fabs(c.center_lat_deg) > kPolarLatitudeBoundaryDeg;
    const bool cell_extends_above_85 =
        (std::fabs(c.cell_max_lat_deg) > kPolarLatitudeBoundaryDeg) ||
        (std::fabs(c.cell_min_lat_deg) > kPolarLatitudeBoundaryDeg);

    // Non-polar ECDIS >85° governance
    if (!c.polar_capability) {
      if (center_above_85 || cell_extends_above_85) {
        if (!c.suppresses_above_85) {
          add_case_issue(PlIssueSeverity::Invalid, "UnapprovedPolarDisplayViolation",
                         "Non-polar ECDIS failed to suppress ENC display above |lat| = 85°.");
        } else {
          ev.boundary_clipped = true;
          if (center_above_85) {
            ev.display_suppressed = true;
            ++report.suppressed_cases;
          }
          add_case_issue(PlIssueSeverity::Warning, "PolarBoundaryClipped",
                         "Non-polar ECDIS suppressed/clipped ENC coverage beyond |lat| = 85°.");
        }
      }
    }

    // Mercator >85° rule (when not already suppressed)
    if (c.projection == PlProjection::Mercator && !ev.display_suppressed && center_above_85) {
      add_case_issue(PlIssueSeverity::Invalid, "MercatorAbove85Violation",
                     "Mercator projection used for viewport center above |lat| = 85°.");
    }

    // Polar Stereographic hemisphere consistency
    if ((c.projection == PlProjection::PolarStereographicNorth && c.center_lat_deg < 0.0) ||
        (c.projection == PlProjection::PolarStereographicSouth && c.center_lat_deg > 0.0)) {
      add_case_issue(PlIssueSeverity::Invalid, "ProjectionHemisphereMismatch",
                     "Polar Stereographic hemisphere does not match viewport center latitude.");
    }

    // Projection forward/inverse round-trip (when display is active and no prior fatal projection error)
    if (!ev.display_suppressed && case_inv == 0) {
      PlXY xy;
      PlLatLon rt;
      std::string perr;
      bool ok = false;
      if (c.projection == PlProjection::Mercator) {
        ok = mercator_forward(c.center_lat_deg, c.center_lon_deg, c.central_meridian_deg, xy, perr) &&
             mercator_inverse(xy.x_m, xy.y_m, c.central_meridian_deg, rt, perr);
      } else {
        const bool north = (c.projection == PlProjection::PolarStereographicNorth);
        ok = polar_stereographic_forward(c.center_lat_deg, c.center_lon_deg, north,
                                         c.central_meridian_deg, xy, perr) &&
             polar_stereographic_inverse(xy.x_m, xy.y_m, north,
                                         c.central_meridian_deg, rt, perr);
      }
      if (!ok || !std::isfinite(xy.x_m) || !std::isfinite(xy.y_m)) {
        add_case_issue(PlIssueSeverity::Invalid, "ProjectionRoundTripFailure",
                       "Projection forward/inverse failed: " + perr);
      } else {
        ev.projected_center = xy;
        ev.round_trip_error_m =
            surface_error_m(c.center_lat_deg, c.center_lon_deg, rt.lat_deg, rt.lon_deg);
        if (!std::isfinite(ev.round_trip_error_m) ||
            ev.round_trip_error_m > kPolarRoundTripTolMeters) {
          add_case_issue(PlIssueSeverity::Invalid, "ProjectionRoundTripFailure",
                         "Projection round-trip error exceeded 0.5 m tolerance.");
        }
      }
    }

    ev.meridian_convergence_deg =
        polar_meridian_convergence_deg(c.projection, c.center_lon_deg, c.central_meridian_deg);

    if (ev.overscale_active) {
      add_case_issue(PlIssueSeverity::Warning, "PolarOverscaleActive",
                     "Polar viewport display scale exceeds cell max display scale.");
    }

    if (c.polar_capability && !ev.display_suppressed &&
        std::fabs(c.center_lat_deg) >= kExtremeConvergenceLatDeg) {
      add_case_issue(PlIssueSeverity::Warning, "ExtremeHighLatitudeConvergence",
                     "Polar viewport center >= 89° latitude; rapid meridian convergence.");
    }

    if (case_inv > 0) {
      ev.verdict = PlVerdict::Invalid;
    } else if (case_wrn > 0) {
      ev.verdict = PlVerdict::Warning;
    } else {
      ev.verdict = PlVerdict::Valid;
    }
    report.evaluations.push_back(std::move(ev));
  }

  if (report.invalid_count > 0) {
    report.verdict = PlVerdict::Invalid;
  } else if (report.warning_count > 0) {
    report.verdict = PlVerdict::Warning;
  } else {
    report.verdict = PlVerdict::Valid;
  }
  return report;
}

bool parse_polar_regions_ini(std::string_view text, PlSuite& out, std::string& error) {
  out = PlSuite{};
  error.clear();

  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  enum class Section { None, Suite, Case };
  Section sec = Section::None;
  PlViewportCase cur;
  bool has_case = false;

  auto flush = [&]() {
    if (sec == Section::Case && has_case) {
      out.cases.push_back(std::move(cur));
      cur = PlViewportCase{};
      has_case = false;
    }
  };

  std::size_t line_no = 0;
  std::size_t pos = 0;
  while (pos <= text.size()) {
    ++line_no;
    const std::size_t nl = text.find('\n', pos);
    std::string_view raw =
        (nl == std::string_view::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
    if (!raw.empty() && raw.back() == '\r') raw.remove_suffix(1);
    const std::string line = trim_ws(raw);

    if (!line.empty() && line[0] != '#' && line[0] != ';') {
      if (line.front() == '[' && line.back() == ']') {
        flush();
        const std::string name = to_lower_ascii(trim_ws(line.substr(1, line.size() - 2)));
        if (name == "suite") {
          sec = Section::Suite;
        } else if (name == "case") {
          sec = Section::Case;
          cur = PlViewportCase{};
          has_case = true;
        } else {
          error = "Line " + std::to_string(line_no) + ": unknown section '[" + name + "]'";
          return false;
        }
      } else {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
          error = "Line " + std::to_string(line_no) + ": expected key = value";
          return false;
        }
        const std::string key = to_lower_ascii(trim_ws(line.substr(0, eq)));
        const std::string val = trim_ws(line.substr(eq + 1));

        if (sec == Section::Suite) {
          if (key == "name") {
            out.suite_name = val;
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [suite] key '" + key + "'";
            return false;
          }
        } else if (sec == Section::Case) {
          if (key == "id") {
            cur.case_id = val;
          } else if (key == "cell_id") {
            cur.cell_id = val;
          } else if (key == "polar_capability") {
            if (!parse_bool_strict(val, cur.polar_capability)) {
              error = "Line " + std::to_string(line_no) + ": invalid polar_capability '" + val + "'";
              return false;
            }
          } else if (key == "projection") {
            if (!parse_projection_strict(val, cur.projection)) {
              error = "Line " + std::to_string(line_no) + ": invalid projection '" + val + "'";
              return false;
            }
          } else if (key == "central_meridian_deg") {
            if (!parse_double_strict(val, cur.central_meridian_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid central_meridian_deg '" + val + "'";
              return false;
            }
          } else if (key == "center_lat") {
            if (!parse_double_strict(val, cur.center_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid center_lat '" + val + "'";
              return false;
            }
          } else if (key == "center_lon") {
            if (!parse_double_strict(val, cur.center_lon_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid center_lon '" + val + "'";
              return false;
            }
          } else if (key == "cell_min_lat") {
            if (!parse_double_strict(val, cur.cell_min_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid cell_min_lat '" + val + "'";
              return false;
            }
          } else if (key == "cell_max_lat") {
            if (!parse_double_strict(val, cur.cell_max_lat_deg)) {
              error = "Line " + std::to_string(line_no) + ": invalid cell_max_lat '" + val + "'";
              return false;
            }
          } else if (key == "cell_max_display_scale") {
            if (!parse_int_strict(val, cur.cell_max_display_scale)) {
              error = "Line " + std::to_string(line_no) + ": invalid cell_max_display_scale '" + val + "'";
              return false;
            }
          } else if (key == "display_scale") {
            if (!parse_int_strict(val, cur.display_scale)) {
              error = "Line " + std::to_string(line_no) + ": invalid display_scale '" + val + "'";
              return false;
            }
          } else if (key == "suppresses_above_85") {
            if (!parse_bool_strict(val, cur.suppresses_above_85)) {
              error = "Line " + std::to_string(line_no) + ": invalid suppresses_above_85 '" + val + "'";
              return false;
            }
          } else {
            error = "Line " + std::to_string(line_no) + ": unknown [case] key '" + key + "'";
            return false;
          }
        } else {
          error = "Line " + std::to_string(line_no) + ": key-value pair outside section";
          return false;
        }
      }
    }

    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  flush();
  return true;
}

bool load_polar_regions_file(const std::string& path, PlSuite& out, std::string& error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    error = "Failed to open polar-regions INI file: " + path;
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_polar_regions_ini(oss.str(), out, error);
}

std::string format_polar_regions_summary(const PolarRegionsReport& report) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(3);
  oss << "IHO S-164 §3.11 Polar Regions Report\n";
  oss << "suite=" << report.suite_name << "\n";
  oss << "verdict=" << pl_verdict_name(report.verdict) << "\n";
  oss << "total_cases=" << report.total_cases << "\n";
  oss << "polar_capable_cases=" << report.polar_capable_cases << "\n";
  oss << "suppressed_cases=" << report.suppressed_cases << "\n";
  oss << "overscale_cases=" << report.overscale_cases << "\n";
  oss << "invalid_issues=" << report.invalid_count << "\n";
  oss << "warning_issues=" << report.warning_count << "\n";

  for (const auto& ev : report.evaluations) {
    oss << "case=" << ev.case_id
        << "|cell=" << ev.cell_id
        << "|proj=" << pl_projection_name(ev.projection)
        << "|verdict=" << pl_verdict_name(ev.verdict)
        << "|suppressed=" << (ev.display_suppressed ? "true" : "false")
        << "|clipped=" << (ev.boundary_clipped ? "true" : "false")
        << "|rt_err_m=" << ev.round_trip_error_m
        << "|conv_deg=" << ev.meridian_convergence_deg
        << "|overscale=" << ev.overscale_factor << "x\n";
  }

  for (const auto& iss : report.issues) {
    oss << "issue=" << (iss.severity == PlIssueSeverity::Invalid ? "Invalid" : "Warning")
        << "|" << iss.code
        << "|" << iss.subject
        << "|" << iss.message << "\n";
  }
  return oss.str();
}

} // namespace s100
