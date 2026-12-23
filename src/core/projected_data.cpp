#include "s100/projected_data.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace s100 {

namespace {

constexpr double kPi = 3.141592653589793238462643383279502884;
constexpr double kRadToDeg = 180.0 / kPi;

double normalize_zero(double v) {
  return (v == 0.0) ? 0.0 : v;
}

double normalize_lon_deg(double lon) {
  if (!std::isfinite(lon)) return lon;
  while (lon > 180.0) lon -= 360.0;
  while (lon < -180.0) lon += 360.0;
  if (std::abs(lon) < 1e-15) lon = 0.0;
  return normalize_zero(lon);
}

std::string trim_ascii(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string to_upper_ascii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return s;
}

std::string to_lower_ascii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

bool parse_strict_double(const std::string& text, double* out) {
  const std::string s = trim_ascii(text);
  if (s.empty()) return false;
  std::istringstream iss(s);
  iss.imbue(std::locale::classic());
  double v = 0.0;
  iss >> v;
  if (!iss || !iss.eof() || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

bool parse_strict_int(const std::string& text, int* out) {
  const std::string s = trim_ascii(text);
  if (s.empty()) return false;
  std::istringstream iss(s);
  iss.imbue(std::locale::classic());
  int v = 0;
  iss >> v;
  if (!iss || !iss.eof()) return false;
  *out = v;
  return true;
}

InverseGeoResult ups_inverse_impl(bool northern_hemisphere, double easting, double northing) {
  InverseGeoResult res;
  if (!std::isfinite(easting) || !std::isfinite(northing)) {
    res.error = "UPS input coordinates must be finite";
    return res;
  }

  const double dE = easting - kUpsFalseEasting;
  const double dN = northing - kUpsFalseNorthing;
  const double rho = std::hypot(dE, dN);
  if (!std::isfinite(rho)) {
    res.error = "UPS radial distance overflow";
    return res;
  }

  // Exact pole: (2000000, 2000000)
  if (rho == 0.0) {
    res.ok = true;
    res.lat_deg = northern_hemisphere ? 90.0 : -90.0;
    res.lon_deg = 0.0;
    res.is_pole = true;
    return res;
  }

  const double a = kWgs84SemiMajorA;
  const double f = 1.0 / kWgs84InvFlattening;
  const double e2 = 2.0 * f - f * f;
  const double e = std::sqrt(e2);
  const double e4 = e2 * e2;
  const double e6 = e4 * e2;
  const double e8 = e4 * e4;

  const double k_factor = std::sqrt(std::pow(1.0 + e, 1.0 + e) * std::pow(1.0 - e, 1.0 - e));
  const double t_prime = (rho * k_factor) / (2.0 * a * kUpsScaleFactorK0);
  const double chi = northern_hemisphere
                         ? (0.5 * kPi - 2.0 * std::atan(t_prime))
                         : (2.0 * std::atan(t_prime) - 0.5 * kPi);

  const double c2 = e2 / 2.0 + 5.0 * e4 / 24.0 + e6 / 12.0 + 13.0 * e8 / 360.0;
  const double c4 = 7.0 * e4 / 48.0 + 29.0 * e6 / 240.0 + 811.0 * e8 / 11520.0;
  const double c6 = 7.0 * e6 / 120.0 + 81.0 * e8 / 1120.0;
  const double c8 = 4279.0 * e8 / 161280.0;

  const double phi = chi
                     + c2 * std::sin(2.0 * chi)
                     + c4 * std::sin(4.0 * chi)
                     + c6 * std::sin(6.0 * chi)
                     + c8 * std::sin(8.0 * chi);

  double lat_deg = phi * kRadToDeg;
  // Geometric atan2 distinguishes prime meridian (0 deg) vs antimeridian (+180 deg) at E == 2000000
  double lon_rad = northern_hemisphere
                       ? std::atan2(dE, -dN)
                       : std::atan2(dE, dN);
  double lon_deg = lon_rad * kRadToDeg;

  if (!std::isfinite(lat_deg) || !std::isfinite(lon_deg)) {
    res.error = "UPS inverse computation produced non-finite result";
    return res;
  }

  lat_deg = std::clamp(lat_deg, -90.0, 90.0);
  if (std::abs(lat_deg) < 1e-15) lat_deg = 0.0;
  lat_deg = normalize_zero(lat_deg);

  if (std::abs(lon_deg) < 1e-15) {
    lon_deg = 0.0;
  } else if (std::abs(lon_deg + 180.0) < 1e-12) {
    // Contract §3.3: canonicalize antimeridian -180.0 to +180.0 for cross-platform determinism
    lon_deg = 180.0;
  }
  lon_deg = normalize_zero(lon_deg);

  res.ok = true;
  res.lat_deg = lat_deg;
  res.lon_deg = lon_deg;
  res.is_pole = false;

  if (northern_hemisphere && res.lat_deg < 83.5) {
    res.out_of_nominal_domain = true;
    res.warning = "UPS North latitude below nominal domain (83.5 deg)";
  } else if (!northern_hemisphere && res.lat_deg > -79.5) {
    res.out_of_nominal_domain = true;
    res.warning = "UPS South latitude above nominal domain (-79.5 deg)";
  }
  return res;
}

const char* eligibility_short_str(ProjectedEligibility e) {
  switch (e) {
    case ProjectedEligibility::Allowed:
      return "ALLOWED";
    case ProjectedEligibility::PolicyRejected:
      return "REJECTED";
    case ProjectedEligibility::UnsupportedCrs:
      return "UNSUPP";
  }
  return "UNSUPP";
}

}  // namespace

ProjectedCrsInfo classify_projected_crs(int epsg) {
  ProjectedCrsInfo info;
  info.epsg = epsg;
  if (epsg == 4326) {
    info.kind = ProjectedCrsKind::GeographicWgs84;
    info.utm_zone = 0;
    info.central_meridian_deg = 0.0;
    info.false_easting_m = 0.0;
    info.false_northing_m = 0.0;
    info.scale_factor_k0 = 1.0;
    info.label = "WGS 84";
    return info;
  }
  if (epsg >= 32601 && epsg <= 32660) {
    const int zone = epsg - 32600;
    info.kind = ProjectedCrsKind::UtmNorth;
    info.utm_zone = zone;
    info.central_meridian_deg = 6.0 * static_cast<double>(zone) - 183.0;
    info.false_easting_m = kUtmFalseEasting;
    info.false_northing_m = kUtmNorthFalseNorthing;
    info.scale_factor_k0 = kUtmScaleFactorK0;
    info.label = "UTM " + std::to_string(zone) + "N";
    return info;
  }
  if (epsg >= 32701 && epsg <= 32760) {
    const int zone = epsg - 32700;
    info.kind = ProjectedCrsKind::UtmSouth;
    info.utm_zone = zone;
    info.central_meridian_deg = 6.0 * static_cast<double>(zone) - 183.0;
    info.false_easting_m = kUtmFalseEasting;
    info.false_northing_m = kUtmSouthFalseNorthing;
    info.scale_factor_k0 = kUtmScaleFactorK0;
    info.label = "UTM " + std::to_string(zone) + "S";
    return info;
  }
  if (epsg == 5041) {
    info.kind = ProjectedCrsKind::UpsNorth;
    info.utm_zone = 0;
    info.central_meridian_deg = 0.0;
    info.false_easting_m = kUpsFalseEasting;
    info.false_northing_m = kUpsFalseNorthing;
    info.scale_factor_k0 = kUpsScaleFactorK0;
    info.label = "UPS North";
    return info;
  }
  if (epsg == 5042) {
    info.kind = ProjectedCrsKind::UpsSouth;
    info.utm_zone = 0;
    info.central_meridian_deg = 0.0;
    info.false_easting_m = kUpsFalseEasting;
    info.false_northing_m = kUpsFalseNorthing;
    info.scale_factor_k0 = kUpsScaleFactorK0;
    info.label = "UPS South";
    return info;
  }
  info.kind = ProjectedCrsKind::Unsupported;
  info.label = "Unsupported";
  return info;
}

ProjectedEligibility evaluate_projected_eligibility(const std::string& product,
                                                    int epsg,
                                                    std::string* reason) {
  const ProjectedCrsInfo crs = classify_projected_crs(epsg);
  const std::string norm_prod = to_upper_ascii(trim_ascii(product));

  if (crs.kind == ProjectedCrsKind::Unsupported) {
    if (reason) {
      *reason = "Unsupported EPSG:" + std::to_string(epsg);
    }
    return ProjectedEligibility::UnsupportedCrs;
  }
  if (crs.kind == ProjectedCrsKind::GeographicWgs84) {
    if (reason) {
      *reason = "EPSG:4326 geographic WGS 84 allowed for all S-100 products";
    }
    return ProjectedEligibility::Allowed;
  }
  // UTM / UPS projected data: S-98 §6.1.2 allows only S-102 and S-104
  if (norm_prod == "S-102" || norm_prod == "S-104") {
    if (reason) {
      *reason = "S-98 §6.1.2 allows UTM/UPS projected data for " + norm_prod;
    }
    return ProjectedEligibility::Allowed;
  }
  if (reason) {
    *reason = "S-98 §6.1.2 policy rejection: only S-102 and S-104 may use UTM/UPS projected data (product=" +
              (norm_prod.empty() ? std::string("<empty>") : norm_prod) + ")";
  }
  return ProjectedEligibility::PolicyRejected;
}

InverseGeoResult utm_to_wgs84(int zone, bool northern_hemisphere, double easting, double northing) {
  InverseGeoResult res;
  if (zone < 1 || zone > 60) {
    res.error = "UTM zone must be in range 1..60";
    return res;
  }
  if (!std::isfinite(easting) || !std::isfinite(northing)) {
    res.error = "UTM input coordinates must be finite";
    return res;
  }

  const double a = kWgs84SemiMajorA;
  const double f = 1.0 / kWgs84InvFlattening;
  const double e = std::sqrt(2.0 * f - f * f);
  const double n = f / (2.0 - f);
  const double n2 = n * n;
  const double n3 = n2 * n;
  const double n4 = n2 * n2;

  const double B = (a / (1.0 + n)) * (1.0 + n2 / 4.0 + n4 / 64.0);
  const double h1p = n / 2.0 - 2.0 * n2 / 3.0 + 37.0 * n3 / 96.0 - n4 / 360.0;
  const double h2p = n2 / 48.0 + n3 / 15.0 - 437.0 * n4 / 1440.0;
  const double h3p = 17.0 * n3 / 480.0 - 37.0 * n4 / 840.0;
  const double h4p = 4397.0 * n4 / 161280.0;

  const double fe = kUtmFalseEasting;
  const double fn = northern_hemisphere ? kUtmNorthFalseNorthing : kUtmSouthFalseNorthing;
  const double k0 = kUtmScaleFactorK0;

  const double eta_p = (easting - fe) / (B * k0);
  const double xi_p = (northing - fn) / (B * k0);

  const double xi0_p = xi_p
                       - (h1p * std::sin(2.0 * xi_p) * std::cosh(2.0 * eta_p)
                          + h2p * std::sin(4.0 * xi_p) * std::cosh(4.0 * eta_p)
                          + h3p * std::sin(6.0 * xi_p) * std::cosh(6.0 * eta_p)
                          + h4p * std::sin(8.0 * xi_p) * std::cosh(8.0 * eta_p));
  const double eta0_p = eta_p
                        - (h1p * std::cos(2.0 * xi_p) * std::sinh(2.0 * eta_p)
                           + h2p * std::cos(4.0 * xi_p) * std::sinh(4.0 * eta_p)
                           + h3p * std::cos(6.0 * xi_p) * std::sinh(6.0 * eta_p)
                           + h4p * std::cos(8.0 * xi_p) * std::sinh(8.0 * eta_p));

  if (!std::isfinite(xi0_p) || !std::isfinite(eta0_p)) {
    res.error = "UTM inverse series overflow for out-of-range coordinates";
    return res;
  }

  const double sin_beta_p = std::clamp(std::sin(xi0_p) / std::cosh(eta0_p), -1.0, 1.0);
  const double beta_p = std::asin(sin_beta_p);
  const double q_prime = std::asinh(std::tan(beta_p));

  double q = q_prime;
  for (int iter = 0; iter < 64; ++iter) {
    const double t = std::clamp(e * std::tanh(q), -0.999999999999, 0.999999999999);
    const double q_next = q_prime + e * std::atanh(t);
    if (std::abs(q_next - q) < 1e-12) {
      q = q_next;
      break;
    }
    q = q_next;
  }

  const double lat_deg_raw = std::atan(std::sinh(q)) * kRadToDeg;
  const double cos_beta = std::cos(beta_p);
  double dlon_rad = 0.0;
  if (std::abs(cos_beta) >= 1e-15) {
    dlon_rad = std::asin(std::clamp(std::tanh(eta0_p) / cos_beta, -1.0, 1.0));
  }
  const double lon0_deg = 6.0 * static_cast<double>(zone) - 183.0;
  const double lon_deg_raw = lon0_deg + dlon_rad * kRadToDeg;

  if (!std::isfinite(lat_deg_raw) || !std::isfinite(lon_deg_raw)) {
    res.error = "UTM inverse produced non-finite geodetic result";
    return res;
  }

  res.ok = true;
  res.lat_deg = normalize_zero(std::clamp(lat_deg_raw, -90.0, 90.0));
  res.lon_deg = normalize_lon_deg(lon_deg_raw);
  res.is_pole = (std::abs(res.lat_deg) == 90.0);

  if (res.lat_deg > 84.0 || res.lat_deg < -80.0) {
    res.out_of_nominal_domain = true;
    res.warning = "UTM latitude outside nominal domain [-80, 84] deg";
  }
  return res;
}

InverseGeoResult ups_north_to_wgs84(double easting, double northing) {
  return ups_inverse_impl(true, easting, northing);
}

InverseGeoResult ups_south_to_wgs84(double easting, double northing) {
  return ups_inverse_impl(false, easting, northing);
}

InverseGeoResult projected_to_wgs84(int epsg, double easting_or_lon, double northing_or_lat) {
  const ProjectedCrsInfo info = classify_projected_crs(epsg);
  switch (info.kind) {
    case ProjectedCrsKind::GeographicWgs84: {
      InverseGeoResult res;
      if (!std::isfinite(easting_or_lon) || !std::isfinite(northing_or_lat)) {
        res.error = "Geographic WGS 84 coordinates must be finite";
        return res;
      }
      if (northing_or_lat < -90.0 || northing_or_lat > 90.0 ||
          easting_or_lon < -180.0 || easting_or_lon > 180.0) {
        res.error = "Geographic WGS 84 coordinates out of valid range";
        return res;
      }
      res.ok = true;
      res.lat_deg = normalize_zero(northing_or_lat);
      res.lon_deg = normalize_zero(easting_or_lon);
      res.is_pole = (std::abs(res.lat_deg) == 90.0);
      return res;
    }
    case ProjectedCrsKind::UtmNorth:
      return utm_to_wgs84(info.utm_zone, true, easting_or_lon, northing_or_lat);
    case ProjectedCrsKind::UtmSouth:
      return utm_to_wgs84(info.utm_zone, false, easting_or_lon, northing_or_lat);
    case ProjectedCrsKind::UpsNorth:
      return ups_north_to_wgs84(easting_or_lon, northing_or_lat);
    case ProjectedCrsKind::UpsSouth:
      return ups_south_to_wgs84(easting_or_lon, northing_or_lat);
    case ProjectedCrsKind::Unsupported:
      break;
  }
  InverseGeoResult res;
  res.error = "Unsupported EPSG:" + std::to_string(epsg);
  return res;
}

ProjectedEnvelopeResult projected_grid_to_wgs84_envelope(int epsg, const ProjectedGridSpec& grid) {
  ProjectedEnvelopeResult out;
  if (!std::isfinite(grid.origin_e) || !std::isfinite(grid.origin_n) ||
      !std::isfinite(grid.dx) || !std::isfinite(grid.dy) ||
      grid.dx <= 0.0 || grid.dy <= 0.0 || grid.ncols < 2 || grid.nrows < 2) {
    out.error = "Invalid projected grid specification (require finite origin, dx>0, dy>0, ncols>=2, nrows>=2)";
    return out;
  }

  const ProjectedCrsInfo info = classify_projected_crs(epsg);
  if (info.kind == ProjectedCrsKind::Unsupported) {
    out.error = "Unsupported EPSG:" + std::to_string(epsg);
    return out;
  }

  const double e_min = grid.origin_e;
  const double e_max = grid.origin_e + grid.dx * static_cast<double>(grid.ncols - 1);
  const double n_min = grid.origin_n;
  const double n_max = grid.origin_n + grid.dy * static_cast<double>(grid.nrows - 1);
  const double e_mid = 0.5 * (e_min + e_max);
  const double n_mid = 0.5 * (n_min + n_max);

  const double sample_e[9] = {e_min, e_mid, e_max, e_min, e_mid, e_max, e_min, e_mid, e_max};
  const double sample_n[9] = {n_min, n_min, n_min, n_mid, n_mid, n_mid, n_max, n_max, n_max};

  double west = std::numeric_limits<double>::infinity();
  double east = -std::numeric_limits<double>::infinity();
  double south = std::numeric_limits<double>::infinity();
  double north = -std::numeric_limits<double>::infinity();

  for (int i = 0; i < 9; ++i) {
    const InverseGeoResult pt = projected_to_wgs84(epsg, sample_e[i], sample_n[i]);
    if (!pt.ok) {
      out.error = "Grid sample point conversion failed: " + pt.error;
      return out;
    }
    west = std::min(west, pt.lon_deg);
    east = std::max(east, pt.lon_deg);
    south = std::min(south, pt.lat_deg);
    north = std::max(north, pt.lat_deg);
    if (pt.out_of_nominal_domain) {
      out.out_of_nominal_domain = true;
      if (out.warning.empty()) out.warning = pt.warning;
    }
  }

  if (info.kind == ProjectedCrsKind::UpsNorth || info.kind == ProjectedCrsKind::UpsSouth) {
    const bool pole_inside =
        (e_min <= kUpsFalseEasting && kUpsFalseEasting <= e_max &&
         n_min <= kUpsFalseNorthing && kUpsFalseNorthing <= n_max);
    if (pole_inside) {
      out.covers_pole = true;
      west = -180.0;
      east = 180.0;
      if (info.kind == ProjectedCrsKind::UpsNorth) {
        north = 90.0;
      } else {
        south = -90.0;
      }
    }
  }

  out.ok = true;
  out.wgs84_bounds.west = normalize_zero(west);
  out.wgs84_bounds.south = normalize_zero(south);
  out.wgs84_bounds.east = normalize_zero(east);
  out.wgs84_bounds.north = normalize_zero(north);
  out.wgs84_bounds.valid = true;
  return out;
}

ProjectedDataReport evaluate_projected_data(const std::vector<ProjectedScenarioItem>& items) {
  ProjectedDataReport report;
  report.items.reserve(items.size());

  for (const auto& raw_item : items) {
    ProjectedItemAssessment a;
    a.item = raw_item;
    a.item.product = to_upper_ascii(trim_ascii(raw_item.product));
    a.crs = classify_projected_crs(raw_item.epsg);
    a.eligibility = evaluate_projected_eligibility(a.item.product, raw_item.epsg, &a.eligibility_reason);

    switch (a.eligibility) {
      case ProjectedEligibility::Allowed:
        ++report.allowed_count;
        break;
      case ProjectedEligibility::PolicyRejected:
        ++report.policy_rejected_count;
        break;
      case ProjectedEligibility::UnsupportedCrs:
        ++report.unsupported_crs_count;
        break;
    }

    switch (a.crs.kind) {
      case ProjectedCrsKind::GeographicWgs84:
        ++report.geographic_count;
        break;
      case ProjectedCrsKind::UtmNorth:
      case ProjectedCrsKind::UtmSouth:
        ++report.utm_count;
        break;
      case ProjectedCrsKind::UpsNorth:
      case ProjectedCrsKind::UpsSouth:
        ++report.ups_count;
        break;
      case ProjectedCrsKind::Unsupported:
        break;
    }

    if (a.eligibility != ProjectedEligibility::Allowed) {
      a.conversion_ok = false;
      a.error = a.eligibility_reason;
      report.items.push_back(std::move(a));
      continue;
    }

    if (a.item.kind == ProjectedItemKind::Point) {
      const InverseGeoResult pt = projected_to_wgs84(a.item.epsg, a.item.easting, a.item.northing);
      a.conversion_ok = pt.ok;
      a.lat_deg = pt.lat_deg;
      a.lon_deg = pt.lon_deg;
      a.is_pole = pt.is_pole;
      a.out_of_nominal_domain = pt.out_of_nominal_domain;
      a.warning = pt.warning;
      a.error = pt.error;
      if (pt.ok) {
        a.wgs84_bounds.west = pt.lon_deg;
        a.wgs84_bounds.east = pt.lon_deg;
        a.wgs84_bounds.south = pt.lat_deg;
        a.wgs84_bounds.north = pt.lat_deg;
        a.wgs84_bounds.valid = true;
      }
    } else {
      const ProjectedEnvelopeResult env = projected_grid_to_wgs84_envelope(a.item.epsg, a.item.grid);
      a.conversion_ok = env.ok;
      a.wgs84_bounds = env.wgs84_bounds;
      a.covers_pole = env.covers_pole;
      a.out_of_nominal_domain = env.out_of_nominal_domain;
      a.warning = env.warning;
      a.error = env.error;
      if (env.ok) {
        const double center_e = a.item.grid.origin_e +
                                0.5 * a.item.grid.dx * static_cast<double>(a.item.grid.ncols - 1);
        const double center_n = a.item.grid.origin_n +
                                0.5 * a.item.grid.dy * static_cast<double>(a.item.grid.nrows - 1);
        const InverseGeoResult cpt = projected_to_wgs84(a.item.epsg, center_e, center_n);
        if (cpt.ok) {
          a.lat_deg = cpt.lat_deg;
          a.lon_deg = cpt.lon_deg;
          a.is_pole = cpt.is_pole;
        }
      }
    }

    report.items.push_back(std::move(a));
  }

  return report;
}

bool parse_projected_spec_text(const std::string& text,
                               std::vector<ProjectedScenarioItem>* out,
                               std::string* error) {
  if (!out) {
    if (error) *error = "Null output vector";
    return false;
  }
  out->clear();

  enum class SectionKind { None, Point, Dataset };
  SectionKind cur_kind = SectionKind::None;
  ProjectedScenarioItem cur;
  bool has_id = false;
  bool has_product = false;
  bool has_epsg = false;
  bool has_easting = false;
  bool has_northing = false;
  bool has_origin_e = false;
  bool has_origin_n = false;
  bool has_dx = false;
  bool has_dy = false;
  bool has_ncols = false;
  bool has_nrows = false;

  auto flush_section = [&](int line_no) -> bool {
    if (cur_kind == SectionKind::None) return true;
    if (!has_id || !has_product || !has_epsg) {
      if (error) {
        *error = "Section ending before line " + std::to_string(line_no) +
                 " missing required key(s) (id, product, epsg)";
      }
      return false;
    }
    if (cur_kind == SectionKind::Point) {
      if (!has_easting || !has_northing) {
        if (error) {
          *error = "[point] '" + cur.id + "' missing easting/lon or northing/lat";
        }
        return false;
      }
      cur.kind = ProjectedItemKind::Point;
    } else {
      if (!has_origin_e || !has_origin_n || !has_dx || !has_dy || !has_ncols || !has_nrows) {
        if (error) {
          *error = "[dataset] '" + cur.id + "' missing required grid key(s)";
        }
        return false;
      }
      if (cur.grid.dx <= 0.0 || cur.grid.dy <= 0.0 || cur.grid.ncols < 2 || cur.grid.nrows < 2) {
        if (error) {
          *error = "[dataset] '" + cur.id + "' has invalid grid dimensions (dx>0, dy>0, ncols>=2, nrows>=2)";
        }
        return false;
      }
      cur.kind = ProjectedItemKind::DatasetGrid;
    }
    cur.product = to_upper_ascii(trim_ascii(cur.product));
    out->push_back(cur);
    return true;
  };

  auto reset_section = [&](SectionKind k) {
    cur_kind = k;
    cur = ProjectedScenarioItem{};
    has_id = has_product = has_epsg = false;
    has_easting = has_northing = false;
    has_origin_e = has_origin_n = has_dx = has_dy = has_ncols = has_nrows = false;
  };

  std::istringstream iss(text);
  std::string line;
  int line_no = 0;
  while (std::getline(iss, line)) {
    ++line_no;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const std::string t = trim_ascii(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      if (!flush_section(line_no)) return false;
      const std::string sec = to_lower_ascii(trim_ascii(t.substr(1, t.size() - 2)));
      if (sec == "point") {
        reset_section(SectionKind::Point);
      } else if (sec == "dataset") {
        reset_section(SectionKind::Dataset);
      } else {
        if (error) {
          *error = "Line " + std::to_string(line_no) + ": unknown section [" + sec + "]";
        }
        return false;
      }
      continue;
    }

    if (cur_kind == SectionKind::None) {
      if (error) {
        *error = "Line " + std::to_string(line_no) + ": key-value pair outside [point] or [dataset] section";
      }
      return false;
    }

    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) {
      if (error) {
        *error = "Line " + std::to_string(line_no) + ": expected key = value";
      }
      return false;
    }
    const std::string key = to_lower_ascii(trim_ascii(t.substr(0, eq)));
    const std::string val = trim_ascii(t.substr(eq + 1));

    if (key == "id") {
      if (val.empty()) {
        if (error) *error = "Line " + std::to_string(line_no) + ": empty id";
        return false;
      }
      cur.id = val;
      has_id = true;
    } else if (key == "product") {
      if (val.empty()) {
        if (error) *error = "Line " + std::to_string(line_no) + ": empty product";
        return false;
      }
      cur.product = to_upper_ascii(val);
      has_product = true;
    } else if (key == "epsg") {
      int epsg = 0;
      if (!parse_strict_int(val, &epsg) || epsg <= 0) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid epsg '" + val + "'";
        return false;
      }
      cur.epsg = epsg;
      has_epsg = true;
    } else if (cur_kind == SectionKind::Point && (key == "easting" || key == "lon")) {
      double v = 0.0;
      if (!parse_strict_double(val, &v)) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid " + key + " '" + val + "'";
        return false;
      }
      cur.easting = v;
      has_easting = true;
    } else if (cur_kind == SectionKind::Point && (key == "northing" || key == "lat")) {
      double v = 0.0;
      if (!parse_strict_double(val, &v)) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid " + key + " '" + val + "'";
        return false;
      }
      cur.northing = v;
      has_northing = true;
    } else if (cur_kind == SectionKind::Dataset && key == "origin_e") {
      double v = 0.0;
      if (!parse_strict_double(val, &v)) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid origin_e '" + val + "'";
        return false;
      }
      cur.grid.origin_e = v;
      has_origin_e = true;
    } else if (cur_kind == SectionKind::Dataset && key == "origin_n") {
      double v = 0.0;
      if (!parse_strict_double(val, &v)) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid origin_n '" + val + "'";
        return false;
      }
      cur.grid.origin_n = v;
      has_origin_n = true;
    } else if (cur_kind == SectionKind::Dataset && key == "dx") {
      double v = 0.0;
      if (!parse_strict_double(val, &v)) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid dx '" + val + "'";
        return false;
      }
      cur.grid.dx = v;
      has_dx = true;
    } else if (cur_kind == SectionKind::Dataset && key == "dy") {
      double v = 0.0;
      if (!parse_strict_double(val, &v)) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid dy '" + val + "'";
        return false;
      }
      cur.grid.dy = v;
      has_dy = true;
    } else if (cur_kind == SectionKind::Dataset && key == "ncols") {
      int v = 0;
      if (!parse_strict_int(val, &v)) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid ncols '" + val + "'";
        return false;
      }
      cur.grid.ncols = v;
      has_ncols = true;
    } else if (cur_kind == SectionKind::Dataset && key == "nrows") {
      int v = 0;
      if (!parse_strict_int(val, &v)) {
        if (error) *error = "Line " + std::to_string(line_no) + ": invalid nrows '" + val + "'";
        return false;
      }
      cur.grid.nrows = v;
      has_nrows = true;
    } else {
      if (error) {
        *error = "Line " + std::to_string(line_no) + ": unknown key '" + key + "'";
      }
      return false;
    }
  }

  if (!flush_section(line_no + 1)) return false;

  if (out->empty()) {
    if (error) *error = "Projected spec contains zero valid [point] or [dataset] entries";
    return false;
  }
  return true;
}

bool load_projected_spec_file(const std::filesystem::path& path,
                              std::vector<ProjectedScenarioItem>* out,
                              std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "Cannot open projected spec file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_projected_spec_text(oss.str(), out, error);
}

std::string format_projected_data_text(const ProjectedDataReport& report) {
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(6);

  oss << "Projected Data Report (IHO S-98 §6.1.2 & Appendix H)\n";
  oss << "Items: " << report.items.size()
      << " | Allowed: " << report.allowed_count
      << " | Policy Rejected: " << report.policy_rejected_count
      << " | Unsupported CRS: " << report.unsupported_crs_count << "\n";
  oss << "Breakdown: WGS84=" << report.geographic_count
      << " UTM=" << report.utm_count
      << " UPS=" << report.ups_count << "\n";

  for (const auto& a : report.items) {
    oss << a.item.id << " | " << a.item.product
        << " | EPSG:" << a.item.epsg << " (" << a.crs.label << ")"
        << " | " << (a.item.kind == ProjectedItemKind::Point ? "Point" : "Dataset")
        << " | " << eligibility_short_str(a.eligibility) << " | ";

    if (a.conversion_ok) {
      if (a.item.kind == ProjectedItemKind::Point) {
        oss << "lat=" << a.lat_deg << ", lon=" << a.lon_deg;
      } else {
        oss << "[" << a.wgs84_bounds.west << ", " << a.wgs84_bounds.south
            << ", " << a.wgs84_bounds.east << ", " << a.wgs84_bounds.north << "]";
      }
    } else {
      oss << "N/A";
    }

    std::string notes;
    if (a.is_pole) notes += "pole";
    if (a.covers_pole) {
      if (!notes.empty()) notes += "; ";
      notes += "covers_pole";
    }
    if (a.out_of_nominal_domain) {
      if (!notes.empty()) notes += "; ";
      notes += a.warning.empty() ? "out_of_nominal_domain" : a.warning;
    }
    if (!a.conversion_ok && !a.error.empty()) {
      if (!notes.empty()) notes += "; ";
      notes += a.error;
    }
    if (notes.empty()) notes = "OK";
    oss << " | " << notes << "\n";
  }

  return oss.str();
}

}  // namespace s100
