#include "s100/geodetic_accuracy.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

namespace s100 {

namespace {

inline constexpr double kPi = 3.141592653589793238462643383279502884;
inline constexpr double kDeg2Rad = kPi / 180.0;
inline constexpr double kRad2Deg = 180.0 / kPi;
inline constexpr double kE2 = 2.0 * kWgs84Flattening - kWgs84Flattening * kWgs84Flattening;
inline constexpr double kE4 = kE2 * kE2;
inline constexpr double kE6 = kE4 * kE2;
inline constexpr double kE8 = kE4 * kE4;

std::string trim(std::string_view sv) {
  std::size_t b = 0;
  while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b]))) ++b;
  std::size_t e = sv.size();
  while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1]))) --e;
  return std::string(sv.substr(b, e - b));
}

bool valid_point(const GaPoint& p) {
  return std::isfinite(p.lat_deg) && std::isfinite(p.lon_deg) &&
         p.lat_deg >= -90.0 && p.lat_deg <= 90.0 &&
         p.lon_deg >= -180.0 && p.lon_deg <= 180.0;
}

double meridional_arc(double phi) {
  const double c0 = 1.0 - kE2 / 4.0 - 3.0 * kE4 / 64.0 - 5.0 * kE6 / 256.0 - 175.0 * kE8 / 16384.0;
  const double c2 = 3.0 * kE2 / 8.0 + 3.0 * kE4 / 32.0 + 45.0 * kE6 / 1024.0 + 105.0 * kE8 / 4096.0;
  const double c4 = 15.0 * kE4 / 256.0 + 45.0 * kE6 / 1024.0 + 525.0 * kE8 / 16384.0;
  const double c6 = 35.0 * kE6 / 3072.0 + 175.0 * kE8 / 12288.0;
  const double c8 = 315.0 * kE8 / 131072.0;
  return kWgs84SemiMajorMeters *
         (c0 * phi - c2 * std::sin(2.0 * phi) + c4 * std::sin(4.0 * phi) -
          c6 * std::sin(6.0 * phi) + c8 * std::sin(8.0 * phi));
}

double dmeridional_arc_dphi(double phi) {
  const double s = std::sin(phi);
  const double denom = 1.0 - kE2 * s * s;
  return kWgs84SemiMajorMeters * (1.0 - kE2) / (denom * std::sqrt(denom));
}

double isometric_latitude(double phi) {
  const double e = std::sqrt(kE2);
  const double s = std::clamp(std::sin(phi), -0.999999999999, 0.999999999999);
  return std::atanh(s) - e * std::atanh(e * s);
}

bool parse_double_strict(const std::string& s, double& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (!end || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool parse_case_kind_strict(std::string_view sv, GaCaseKind& out) {
  if (sv == "GeodesicInverse") { out = GaCaseKind::GeodesicInverse; return true; }
  if (sv == "GeodesicDirect") { out = GaCaseKind::GeodesicDirect; return true; }
  if (sv == "RhumbInverse") { out = GaCaseKind::RhumbInverse; return true; }
  if (sv == "RhumbDirect") { out = GaCaseKind::RhumbDirect; return true; }
  return false;
}

double dms_to_deg(double deg, double min, double sign) {
  return sign * (deg + min / 60.0);
}

} // namespace

double normalize_azimuth_deg(double deg) {
  if (!std::isfinite(deg)) return 0.0;
  double r = std::fmod(deg, 360.0);
  if (r < 0.0) r += 360.0;
  if (r >= 360.0) r = 0.0;
  return r;
}

double normalize_lon_deg(double deg) {
  if (!std::isfinite(deg)) return 0.0;
  double r = std::fmod(deg + 180.0, 360.0);
  if (r < 0.0) r += 360.0;
  r -= 180.0;
  if (r == -180.0 && deg > 0.0) r = 180.0;
  return r;
}

double angular_diff_deg(double a_deg, double b_deg) {
  const double a = normalize_azimuth_deg(a_deg);
  const double b = normalize_azimuth_deg(b_deg);
  double d = std::abs(a - b);
  if (d > 180.0) d = 360.0 - d;
  return d;
}

double iec61174_distance_tolerance_m(double true_distance_m) {
  return std::max(kIec61174DistanceTolRatio * std::abs(true_distance_m),
                  kIec61174MinDistanceTolMeters);
}

bool solve_geodesic_inverse(const GaPoint& p1, const GaPoint& p2,
                            GaInverseResult& out, std::string& error) {
  error.clear();
  if (!valid_point(p1) || !valid_point(p2)) {
    error = "coordinates out of valid WGS-84 range";
    return false;
  }

  const double phi1 = p1.lat_deg * kDeg2Rad;
  const double phi2 = p2.lat_deg * kDeg2Rad;
  const double dlon_deg = normalize_lon_deg(p2.lon_deg - p1.lon_deg);
  const double L = dlon_deg * kDeg2Rad;

  if (std::abs(p1.lat_deg - p2.lat_deg) < 1e-14 && std::abs(dlon_deg) < 1e-14) {
    out = GaInverseResult{0.0, 0.0, 0.0, 0.0, false};
    return true;
  }

  // Spherical central angle for near-antipodal detection
  const double cos_sph = std::clamp(
      std::sin(phi1) * std::sin(phi2) + std::cos(phi1) * std::cos(phi2) * std::cos(L),
      -1.0, 1.0);
  const double sph_deg = std::acos(cos_sph) * kRad2Deg;
  const bool near_anti_sph = (sph_deg >= 179.0);

  const double a = kWgs84SemiMajorMeters;
  const double b = kWgs84SemiMinorMeters;
  const double f = kWgs84Flattening;

  const double U1 = std::atan((1.0 - f) * std::tan(phi1));
  const double U2 = std::atan((1.0 - f) * std::tan(phi2));
  const double sinU1 = std::sin(U1), cosU1 = std::cos(U1);
  const double sinU2 = std::sin(U2), cosU2 = std::cos(U2);

  double lambda = L;
  double sinLambda = 0.0, cosLambda = 0.0;
  double sinSigma = 0.0, cosSigma = 0.0, sigma = 0.0;
  double sinAlpha = 0.0, cosSqAlpha = 0.0, cos2SigmaM = 0.0;

  bool converged = false;
  for (int iter = 0; iter < 200; ++iter) {
    sinLambda = std::sin(lambda);
    cosLambda = std::cos(lambda);
    const double t1 = cosU2 * sinLambda;
    const double t2 = cosU1 * sinU2 - sinU1 * cosU2 * cosLambda;
    sinSigma = std::sqrt(t1 * t1 + t2 * t2);
    if (sinSigma == 0.0) {
      out = GaInverseResult{0.0, 0.0, 0.0, 0.0, near_anti_sph};
      return true;
    }
    cosSigma = sinU1 * sinU2 + cosU1 * cosU2 * cosLambda;
    sigma = std::atan2(sinSigma, cosSigma);
    sinAlpha = cosU1 * cosU2 * sinLambda / sinSigma;
    cosSqAlpha = 1.0 - sinAlpha * sinAlpha;
    cos2SigmaM = (cosSqAlpha != 0.0) ? (cosSigma - 2.0 * sinU1 * sinU2 / cosSqAlpha) : 0.0;
    const double C = (f / 16.0) * cosSqAlpha * (4.0 + f * (4.0 - 3.0 * cosSqAlpha));
    const double lambda_prev = lambda;
    lambda = L + (1.0 - C) * f * sinAlpha *
                     (sigma + C * sinSigma *
                                  (cos2SigmaM + C * cosSigma * (-1.0 + 2.0 * cos2SigmaM * cos2SigmaM)));
    if (std::abs(lambda - lambda_prev) < 1e-12) {
      converged = true;
      break;
    }
    if (std::abs(lambda) > kPi) break;
  }

  if (!converged) {
    // Near-antipodal fallback using mean ellipsoidal radius
    const double R = (2.0 * a + b) / 3.0;
    const double dist = R * (sph_deg * kDeg2Rad);
    const double y = std::sin(L) * std::cos(phi2);
    const double x = std::cos(phi1) * std::sin(phi2) - std::sin(phi1) * std::cos(phi2) * std::cos(L);
    const double fwd = normalize_azimuth_deg(std::atan2(y, x) * kRad2Deg);
    const double y2 = std::sin(-L) * std::cos(phi1);
    const double x2 = std::cos(phi2) * std::sin(phi1) - std::sin(phi2) * std::cos(phi1) * std::cos(-L);
    const double back = normalize_azimuth_deg(std::atan2(y2, x2) * kRad2Deg);
    out = GaInverseResult{dist, dist / kMetersPerNauticalMile, fwd, back, true};
    return true;
  }

  const double uSq = cosSqAlpha * (a * a - b * b) / (b * b);
  const double A = 1.0 + (uSq / 16384.0) * (4096.0 + uSq * (-768.0 + uSq * (320.0 - 175.0 * uSq)));
  const double B = (uSq / 1024.0) * (256.0 + uSq * (-128.0 + uSq * (74.0 - 47.0 * uSq)));
  const double deltaSigma =
      B * sinSigma *
      (cos2SigmaM +
       (B / 4.0) * (cosSigma * (-1.0 + 2.0 * cos2SigmaM * cos2SigmaM) -
                    (B / 6.0) * cos2SigmaM * (-3.0 + 4.0 * sinSigma * sinSigma) *
                        (-3.0 + 4.0 * cos2SigmaM * cos2SigmaM)));

  const double s = b * A * (sigma - deltaSigma);
  const double alpha1 = std::atan2(cosU2 * sinLambda, cosU1 * sinU2 - sinU1 * cosU2 * cosLambda);
  const double alpha2_fwd = std::atan2(cosU1 * sinLambda, -sinU1 * cosU2 + cosU1 * sinU2 * cosLambda);

  out.distance_m = s;
  out.distance_nm = s / kMetersPerNauticalMile;
  out.forward_azimuth_deg = normalize_azimuth_deg(alpha1 * kRad2Deg);
  out.back_azimuth_deg = normalize_azimuth_deg(alpha2_fwd * kRad2Deg + 180.0);
  out.near_antipodal = near_anti_sph;
  return true;
}

bool solve_geodesic_direct(const GaPoint& p1, double distance_m,
                           double forward_azimuth_deg,
                           GaDirectResult& out, std::string& error) {
  error.clear();
  if (!valid_point(p1) || !std::isfinite(distance_m) || !std::isfinite(forward_azimuth_deg) ||
      distance_m < 0.0) {
    error = "invalid geodesic direct inputs";
    return false;
  }
  if (distance_m == 0.0) {
    out.end_point = GaPoint{p1.lat_deg, normalize_lon_deg(p1.lon_deg)};
    out.back_azimuth_deg = normalize_azimuth_deg(forward_azimuth_deg + 180.0);
    return true;
  }

  const double a = kWgs84SemiMajorMeters;
  const double b = kWgs84SemiMinorMeters;
  const double f = kWgs84Flattening;

  const double phi1 = p1.lat_deg * kDeg2Rad;
  const double alpha1 = normalize_azimuth_deg(forward_azimuth_deg) * kDeg2Rad;
  const double sinAlpha1 = std::sin(alpha1);
  const double cosAlpha1 = std::cos(alpha1);

  const double tanU1 = (1.0 - f) * std::tan(phi1);
  const double cosU1 = 1.0 / std::sqrt(1.0 + tanU1 * tanU1);
  const double sinU1 = tanU1 * cosU1;
  const double sigma1 = std::atan2(tanU1, cosAlpha1);
  const double sinAlpha = cosU1 * sinAlpha1;
  const double cosSqAlpha = 1.0 - sinAlpha * sinAlpha;
  const double uSq = cosSqAlpha * (a * a - b * b) / (b * b);
  const double A = 1.0 + (uSq / 16384.0) * (4096.0 + uSq * (-768.0 + uSq * (320.0 - 175.0 * uSq)));
  const double B = (uSq / 1024.0) * (256.0 + uSq * (-128.0 + uSq * (74.0 - 47.0 * uSq)));

  double sigma = distance_m / (b * A);
  double sinSigma = 0.0, cosSigma = 0.0, cos2SigmaM = 0.0;
  for (int iter = 0; iter < 200; ++iter) {
    cos2SigmaM = std::cos(2.0 * sigma1 + sigma);
    sinSigma = std::sin(sigma);
    cosSigma = std::cos(sigma);
    const double deltaSigma =
        B * sinSigma *
        (cos2SigmaM +
         (B / 4.0) * (cosSigma * (-1.0 + 2.0 * cos2SigmaM * cos2SigmaM) -
                      (B / 6.0) * cos2SigmaM * (-3.0 + 4.0 * sinSigma * sinSigma) *
                          (-3.0 + 4.0 * cos2SigmaM * cos2SigmaM)));
    const double sigma_prev = sigma;
    sigma = distance_m / (b * A) + deltaSigma;
    if (std::abs(sigma - sigma_prev) < 1e-12) break;
  }

  const double tmp = sinU1 * sinSigma - cosU1 * cosSigma * cosAlpha1;
  const double phi2 = std::atan2(sinU1 * cosSigma + cosU1 * sinSigma * cosAlpha1,
                                 (1.0 - f) * std::sqrt(sinAlpha * sinAlpha + tmp * tmp));
  const double lambda = std::atan2(sinSigma * sinAlpha1,
                                   cosU1 * cosSigma - sinU1 * sinSigma * cosAlpha1);
  const double C = (f / 16.0) * cosSqAlpha * (4.0 + f * (4.0 - 3.0 * cosSqAlpha));
  const double L = lambda - (1.0 - C) * f * sinAlpha *
                                (sigma + C * sinSigma *
                                             (cos2SigmaM + C * cosSigma * (-1.0 + 2.0 * cos2SigmaM * cos2SigmaM)));

  const double alpha2_fwd = std::atan2(sinAlpha, -tmp);
  out.end_point.lat_deg = phi2 * kRad2Deg;
  out.end_point.lon_deg = normalize_lon_deg(p1.lon_deg + L * kRad2Deg);
  out.back_azimuth_deg = normalize_azimuth_deg(alpha2_fwd * kRad2Deg + 180.0);
  return true;
}

bool solve_rhumb_inverse(const GaPoint& p1, const GaPoint& p2,
                         GaInverseResult& out, std::string& error) {
  error.clear();
  if (!valid_point(p1) || !valid_point(p2)) {
    error = "coordinates out of valid WGS-84 range";
    return false;
  }

  const double dlon_deg = normalize_lon_deg(p2.lon_deg - p1.lon_deg);
  if (std::abs(p1.lat_deg - p2.lat_deg) < 1e-14 && std::abs(dlon_deg) < 1e-14) {
    out = GaInverseResult{0.0, 0.0, 0.0, 0.0, false};
    return true;
  }

  const double phi1 = p1.lat_deg * kDeg2Rad;
  const double phi2 = p2.lat_deg * kDeg2Rad;
  const double dlon_rad = dlon_deg * kDeg2Rad;

  if (std::abs(p2.lat_deg - p1.lat_deg) < 1e-12) {
    const double s = std::sin(phi1);
    const double nu = kWgs84SemiMajorMeters / std::sqrt(1.0 - kE2 * s * s);
    const double dist = nu * std::cos(phi1) * std::abs(dlon_rad);
    const double fwd = (dlon_deg > 0.0) ? 90.0 : (dlon_deg < 0.0 ? 270.0 : 0.0);
    const double back = normalize_azimuth_deg(fwd + 180.0);
    out = GaInverseResult{dist, dist / kMetersPerNauticalMile, fwd, back, false};
    return true;
  }

  const double dM = meridional_arc(phi2) - meridional_arc(phi1);
  const double dpsi = isometric_latitude(phi2) - isometric_latitude(phi1);
  const double alpha = std::atan2(dlon_rad, dpsi);
  const double cos_alpha = std::cos(alpha);
  double dist = 0.0;
  if (std::abs(cos_alpha) > 1e-12) {
    dist = std::abs(dM / cos_alpha);
  } else {
    const double q = (std::abs(dpsi) > 1e-15) ? (dM / dpsi) : 0.0;
    dist = std::hypot(dM, q * dlon_rad);
  }

  const double fwd = normalize_azimuth_deg(alpha * kRad2Deg);
  const double back = normalize_azimuth_deg(fwd + 180.0);
  out = GaInverseResult{dist, dist / kMetersPerNauticalMile, fwd, back, false};
  return true;
}

bool solve_rhumb_direct(const GaPoint& p1, double distance_m,
                        double azimuth_deg,
                        GaDirectResult& out, std::string& error) {
  error.clear();
  if (!valid_point(p1) || !std::isfinite(distance_m) || !std::isfinite(azimuth_deg) ||
      distance_m < 0.0) {
    error = "invalid rhumb direct inputs";
    return false;
  }
  if (distance_m == 0.0) {
    out.end_point = GaPoint{p1.lat_deg, normalize_lon_deg(p1.lon_deg)};
    out.back_azimuth_deg = normalize_azimuth_deg(azimuth_deg + 180.0);
    return true;
  }

  const double phi1 = p1.lat_deg * kDeg2Rad;
  const double alpha = normalize_azimuth_deg(azimuth_deg) * kDeg2Rad;
  const double cos_a = std::cos(alpha);
  const double sin_a = std::sin(alpha);

  if (std::abs(cos_a) < 1e-12) {
    const double c1 = std::cos(phi1);
    if (std::abs(c1) < 1e-15) {
      error = "cannot travel east/west at exact pole";
      return false;
    }
    const double s1 = std::sin(phi1);
    const double nu = kWgs84SemiMajorMeters / std::sqrt(1.0 - kE2 * s1 * s1);
    const double dlon_rad = (distance_m * sin_a) / (nu * c1);
    out.end_point = GaPoint{p1.lat_deg, normalize_lon_deg(p1.lon_deg + dlon_rad * kRad2Deg)};
    out.back_azimuth_deg = normalize_azimuth_deg(azimuth_deg + 180.0);
    return true;
  }

  const double M1 = meridional_arc(phi1);
  const double M2 = M1 + distance_m * cos_a;
  const double M_pole = meridional_arc(kPi / 2.0);
  if (std::abs(M2) > M_pole + 1e-6) {
    error = "rhumb direct destination exceeds pole";
    return false;
  }
  const double M2_clamped = std::clamp(M2, -M_pole, M_pole);

  double phi2 = phi1 + (M2_clamped - M1) / kWgs84SemiMajorMeters;
  phi2 = std::clamp(phi2, -kPi / 2.0, kPi / 2.0);
  for (int iter = 0; iter < 50; ++iter) {
    const double f_val = meridional_arc(phi2) - M2_clamped;
    const double df = dmeridional_arc_dphi(phi2);
    const double step = f_val / df;
    phi2 = std::clamp(phi2 - step, -kPi / 2.0, kPi / 2.0);
    if (std::abs(step) < 1e-14) break;
  }

  const double dpsi = isometric_latitude(phi2) - isometric_latitude(phi1);
  const double dlon_rad = dpsi * std::tan(alpha);

  out.end_point = GaPoint{phi2 * kRad2Deg, normalize_lon_deg(p1.lon_deg + dlon_rad * kRad2Deg)};
  out.back_azimuth_deg = normalize_azimuth_deg(azimuth_deg + 180.0);
  return true;
}

GaAccuracySuite builtin_s164_accuracy_suite() {
  GaAccuracySuite suite;
  suite.suite_name = "IHO S-164 Ed 1.0.0 §4.6 Official Accuracy Suite";

  const GaPoint viking{dms_to_deg(32.0, 35.224, -1.0), dms_to_deg(61.0, 17.710, 1.0)};
  const GaPoint corund1{dms_to_deg(32.0, 27.436, -1.0), dms_to_deg(60.0, 58.609, 1.0)};
  const GaPoint castlerigg{dms_to_deg(32.0, 23.280, -1.0), dms_to_deg(60.0, 58.496, 1.0)};
  const GaPoint corund2{dms_to_deg(32.0, 27.447, -1.0), dms_to_deg(60.0, 58.599, 1.0)};
  const GaPoint wormhead{dms_to_deg(32.0, 31.958, -1.0), dms_to_deg(60.0, 54.337, 1.0)};

  // §4.6.1 Geodesic Inverse
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy1";
    c.description = "Geodesic Inverse: Viking 49/27-B -> Corund Cape Light";
    c.kind = GaCaseKind::GeodesicInverse;
    c.start = viking;
    c.end = corund1;
    c.has_expected_distance = true;
    c.expected_distance_m = 33193.554;
    c.has_expected_forward_azimuth = true;
    c.expected_forward_azimuth_deg = 295.614;
    c.has_expected_back_azimuth = true;
    c.expected_back_azimuth_deg = 115.785;
    suite.cases.push_back(c);
  }
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy2b";
    c.description = "Geodesic Inverse: Viking 49/27-B -> Castlerigg Light";
    c.kind = GaCaseKind::GeodesicInverse;
    c.start = viking;
    c.end = castlerigg;
    c.has_expected_distance = true;
    c.expected_distance_m = 37326.351;
    c.has_expected_forward_azimuth = true;
    c.expected_forward_azimuth_deg = 306.172;
    c.has_expected_back_azimuth = true;
    c.expected_back_azimuth_deg = 126.344;
    suite.cases.push_back(c);
  }
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy2c";
    c.description = "Geodesic Inverse: Corund Cape Light -> Worm Head Light";
    c.kind = GaCaseKind::GeodesicInverse;
    c.start = corund2;
    c.end = wormhead;
    c.has_expected_distance = true;
    c.expected_distance_m = 10680.859;
    c.has_expected_forward_azimuth = true;
    c.expected_forward_azimuth_deg = 218.665;
    c.has_expected_back_azimuth = true;
    c.expected_back_azimuth_deg = 38.703;
    suite.cases.push_back(c);
  }

  // §4.6.2 Geodesic Direct
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy3";
    c.description = "Geodesic Direct: Viking 49/27-B -> Corund Cape Light";
    c.kind = GaCaseKind::GeodesicDirect;
    c.start = viking;
    c.end = corund1;
    c.input_distance_m = 33193.554;
    c.input_azimuth_deg = 295.614;
    suite.cases.push_back(c);
  }
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy4";
    c.description = "Geodesic Direct: Viking 49/27-B -> Castlerigg Light";
    c.kind = GaCaseKind::GeodesicDirect;
    c.start = viking;
    c.end = castlerigg;
    c.input_distance_m = 37326.351;
    c.input_azimuth_deg = 306.172;
    suite.cases.push_back(c);
  }
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy5";
    c.description = "Geodesic Direct: Corund Cape Light -> Worm Head Light";
    c.kind = GaCaseKind::GeodesicDirect;
    c.start = corund2;
    c.end = wormhead;
    c.input_distance_m = 10680.859;
    c.input_azimuth_deg = 218.665;
    suite.cases.push_back(c);
  }

  // §4.6.3 Rhumb Line Inverse
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy6";
    c.description = "Rhumb Inverse: Viking 49/27-B -> Corund Cape Light";
    c.kind = GaCaseKind::RhumbInverse;
    c.start = viking;
    c.end = corund1;
    c.has_expected_distance = true;
    c.expected_distance_m = 33193.567;
    c.has_expected_forward_azimuth = true;
    c.expected_forward_azimuth_deg = 295.699;
    c.has_expected_back_azimuth = true;
    c.expected_back_azimuth_deg = 115.699;
    suite.cases.push_back(c);
  }
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy7";
    c.description = "Rhumb Inverse: Viking 49/27-B -> Castlerigg Light";
    c.kind = GaCaseKind::RhumbInverse;
    c.start = viking;
    c.end = castlerigg;
    c.has_expected_distance = true;
    c.expected_distance_m = 37326.365;
    c.has_expected_forward_azimuth = true;
    c.expected_forward_azimuth_deg = 306.258;
    c.has_expected_back_azimuth = true;
    c.expected_back_azimuth_deg = 126.258;
    suite.cases.push_back(c);
  }
  {
    GaAccuracyCase c;
    c.case_id = "Accuracy8";
    c.description = "Rhumb Inverse: Corund Cape Light -> Worm Head Light";
    c.kind = GaCaseKind::RhumbInverse;
    c.start = corund2;
    c.end = wormhead;
    c.has_expected_distance = true;
    c.expected_distance_m = 10680.859;
    c.has_expected_forward_azimuth = true;
    c.expected_forward_azimuth_deg = 218.684;
    c.has_expected_back_azimuth = true;
    c.expected_back_azimuth_deg = 38.684;
    suite.cases.push_back(c);
  }

  return suite;
}

const char* ga_verdict_name(GaVerdict v) {
  switch (v) {
    case GaVerdict::Valid: return "Valid";
    case GaVerdict::Warning: return "Warning";
    case GaVerdict::Invalid: return "Invalid";
  }
  return "Invalid";
}

const char* ga_case_kind_name(GaCaseKind k) {
  switch (k) {
    case GaCaseKind::GeodesicInverse: return "GeodesicInverse";
    case GaCaseKind::GeodesicDirect: return "GeodesicDirect";
    case GaCaseKind::RhumbInverse: return "RhumbInverse";
    case GaCaseKind::RhumbDirect: return "RhumbDirect";
  }
  return "GeodesicInverse";
}

GeodeticAccuracyReport validate_geodetic_accuracy(const GaAccuracySuite& suite) {
  GeodeticAccuracyReport rep;
  rep.suite_name = suite.suite_name;
  rep.total_cases = static_cast<int>(suite.cases.size());

  auto add = [&](GaIssueSeverity sev, std::string code, std::string subject, std::string msg) {
    rep.issues.push_back(GaValidationIssue{sev, std::move(code), std::move(subject), std::move(msg)});
    if (sev == GaIssueSeverity::Invalid) ++rep.invalid_count;
    else ++rep.warning_count;
  };

  if (suite.cases.empty()) {
    add(GaIssueSeverity::Invalid, "InvalidSuite", "suite.cases",
        "accuracy suite must contain at least one case");
    rep.verdict = GaVerdict::Invalid;
    return rep;
  }

  std::set<std::string> seen_ids;
  for (std::size_t i = 0; i < suite.cases.size(); ++i) {
    const auto& c = suite.cases[i];
    const std::string cid = trim(c.case_id);
    const std::string subj = !cid.empty() ? cid : ("case[" + std::to_string(i) + "]");

    GaCaseEvaluation ev;
    ev.case_id = subj;
    ev.kind = c.kind;
    ev.verdict = GaVerdict::Valid;

    bool case_invalid = false;
    bool case_warning = false;

    if (cid.empty()) {
      add(GaIssueSeverity::Invalid, "InvalidSuite", subj, "case_id must not be empty");
      case_invalid = true;
    } else if (!seen_ids.insert(cid).second) {
      add(GaIssueSeverity::Invalid, "InvalidSuite", subj, "duplicate case_id: " + cid);
      case_invalid = true;
    }

    const bool is_direct =
        (c.kind == GaCaseKind::GeodesicDirect || c.kind == GaCaseKind::RhumbDirect);
    const bool is_rhumb =
        (c.kind == GaCaseKind::RhumbInverse || c.kind == GaCaseKind::RhumbDirect);

    bool coords_ok = valid_point(c.start) && valid_point(c.end);
    if (is_direct && (!std::isfinite(c.input_distance_m) || c.input_distance_m < 0.0 ||
                      !std::isfinite(c.input_azimuth_deg))) {
      coords_ok = false;
    }
    if ((c.has_expected_distance && !std::isfinite(c.expected_distance_m)) ||
        (c.has_expected_forward_azimuth && !std::isfinite(c.expected_forward_azimuth_deg)) ||
        (c.has_expected_back_azimuth && !std::isfinite(c.expected_back_azimuth_deg)) ||
        (c.has_measured_distance && !std::isfinite(c.measured_distance_m)) ||
        (c.has_measured_azimuth && !std::isfinite(c.measured_azimuth_deg))) {
      coords_ok = false;
    }

    if (!coords_ok) {
      add(GaIssueSeverity::Invalid, "InvalidCoordinates", subj,
          "coordinates or numeric inputs out of range / non-finite");
      ev.verdict = GaVerdict::Invalid;
      rep.evaluations.push_back(ev);
      continue;
    }

    std::string serr;
    if (!is_direct) {
      GaInverseResult inv{};
      const bool ok = (c.kind == GaCaseKind::GeodesicInverse)
                          ? solve_geodesic_inverse(c.start, c.end, inv, serr)
                          : solve_rhumb_inverse(c.start, c.end, inv, serr);
      if (!ok) {
        add(GaIssueSeverity::Invalid, "SolverFailure", subj, serr);
        ev.verdict = GaVerdict::Invalid;
        rep.evaluations.push_back(ev);
        continue;
      }

      ev.computed_distance_m = inv.distance_m;
      ev.computed_distance_nm = inv.distance_nm;
      ev.computed_forward_azimuth_deg = inv.forward_azimuth_deg;
      ev.computed_back_azimuth_deg = inv.back_azimuth_deg;
      ev.computed_end = c.end;

      const double ref_dist = c.has_expected_distance ? c.expected_distance_m : inv.distance_m;
      const double actual_dist = c.has_measured_distance ? c.measured_distance_m : inv.distance_m;
      ev.distance_tolerance_m = iec61174_distance_tolerance_m(ref_dist);
      ev.distance_error_m = std::abs(actual_dist - ref_dist);
      if ((c.has_expected_distance || c.has_measured_distance) &&
          ev.distance_error_m > ev.distance_tolerance_m) {
        add(GaIssueSeverity::Invalid, "DistanceToleranceExceeded", subj,
            "distance error " + std::to_string(ev.distance_error_m) + " m exceeds IEC 61174 tolerance " +
                std::to_string(ev.distance_tolerance_m) + " m");
        case_invalid = true;
      }

      double max_bearing_err = 0.0;
      if (c.has_expected_forward_azimuth || c.has_measured_azimuth) {
        const double ref_az = c.has_expected_forward_azimuth ? c.expected_forward_azimuth_deg
                                                             : inv.forward_azimuth_deg;
        const double act_az = c.has_measured_azimuth ? c.measured_azimuth_deg
                                                     : inv.forward_azimuth_deg;
        max_bearing_err = std::max(max_bearing_err, angular_diff_deg(act_az, ref_az));
      }
      if (c.has_expected_back_azimuth) {
        max_bearing_err =
            std::max(max_bearing_err, angular_diff_deg(inv.back_azimuth_deg, c.expected_back_azimuth_deg));
      }
      ev.bearing_error_deg = max_bearing_err;
      if (max_bearing_err > kIec61174BearingTolDeg) {
        add(GaIssueSeverity::Invalid, "BearingToleranceExceeded", subj,
            "bearing error " + std::to_string(max_bearing_err) + " deg exceeds IEC 61174 tolerance 1.0 deg");
        case_invalid = true;
      }

      if (c.kind == GaCaseKind::GeodesicInverse && inv.near_antipodal) {
        add(GaIssueSeverity::Warning, "NearAntipodalGeodesic", subj,
            "points are near-antipodal; geodesic convergence is sensitive");
        case_warning = true;
      }
      if (is_rhumb && (std::abs(c.start.lat_deg) >= 85.0 || std::abs(c.end.lat_deg) >= 85.0)) {
        add(GaIssueSeverity::Warning, "HighLatitudeRhumbSensitivity", subj,
            "rhumb line near polar latitude (|lat| >= 85 deg) has elevated sensitivity");
        case_warning = true;
      }
    } else {
      GaDirectResult dir{};
      const bool ok = (c.kind == GaCaseKind::GeodesicDirect)
                          ? solve_geodesic_direct(c.start, c.input_distance_m, c.input_azimuth_deg, dir, serr)
                          : solve_rhumb_direct(c.start, c.input_distance_m, c.input_azimuth_deg, dir, serr);
      if (!ok) {
        add(GaIssueSeverity::Invalid, "SolverFailure", subj, serr);
        ev.verdict = GaVerdict::Invalid;
        rep.evaluations.push_back(ev);
        continue;
      }

      ev.computed_distance_m = c.input_distance_m;
      ev.computed_distance_nm = c.input_distance_m / kMetersPerNauticalMile;
      ev.computed_forward_azimuth_deg = normalize_azimuth_deg(c.input_azimuth_deg);
      ev.computed_back_azimuth_deg = dir.back_azimuth_deg;
      ev.computed_end = dir.end_point;
      ev.distance_tolerance_m = iec61174_distance_tolerance_m(c.input_distance_m);

      GaInverseResult pos_diff{};
      std::string perr;
      if (!solve_geodesic_inverse(dir.end_point, c.end, pos_diff, perr)) {
        add(GaIssueSeverity::Invalid, "SolverFailure", subj, perr);
        case_invalid = true;
      } else {
        ev.distance_error_m = pos_diff.distance_m;
        if (ev.distance_error_m > ev.distance_tolerance_m) {
          add(GaIssueSeverity::Invalid, "DirectPositionToleranceExceeded", subj,
              "direct end position error " + std::to_string(ev.distance_error_m) +
                  " m exceeds IEC 61174 tolerance " + std::to_string(ev.distance_tolerance_m) + " m");
          case_invalid = true;
        }
      }

      if (is_rhumb && (std::abs(c.start.lat_deg) >= 85.0 || std::abs(dir.end_point.lat_deg) >= 85.0)) {
        add(GaIssueSeverity::Warning, "HighLatitudeRhumbSensitivity", subj,
            "rhumb line near polar latitude (|lat| >= 85 deg) has elevated sensitivity");
        case_warning = true;
      }
    }

    if (case_invalid) {
      ev.verdict = GaVerdict::Invalid;
    } else if (case_warning) {
      ev.verdict = GaVerdict::Warning;
      ++rep.passed_cases;
    } else {
      ev.verdict = GaVerdict::Valid;
      ++rep.passed_cases;
    }
    rep.evaluations.push_back(ev);
  }

  if (rep.invalid_count > 0) rep.verdict = GaVerdict::Invalid;
  else if (rep.warning_count > 0) rep.verdict = GaVerdict::Warning;
  else rep.verdict = GaVerdict::Valid;
  return rep;
}

bool parse_geodetic_accuracy_ini(std::string_view text, GaAccuracySuite& out, std::string& error) {
  error.clear();
  if (text.size() >= 3 &&
      static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB &&
      static_cast<unsigned char>(text[2]) == 0xBF) {
    text.remove_prefix(3);
  }

  GaAccuracySuite suite;
  enum class Section { None, Suite, Case };
  Section sec = Section::None;
  bool seen_any = false;

  std::istringstream iss{std::string(text)};
  std::string raw;
  int line_no = 0;
  while (std::getline(iss, raw)) {
    ++line_no;
    if (!raw.empty() && raw.back() == '\r') raw.pop_back();
    const std::string line = trim(raw);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;

    if (line.front() == '[' && line.back() == ']') {
      const std::string name = trim(std::string_view(line).substr(1, line.size() - 2));
      if (name == "suite") {
        seen_any = true;
        sec = Section::Suite;
      } else if (name == "case") {
        seen_any = true;
        suite.cases.emplace_back();
        sec = Section::Case;
      } else {
        error = "line " + std::to_string(line_no) + ": unknown section [" + name + "]";
        return false;
      }
      continue;
    }

    const std::size_t eq = line.find('=');
    if (eq == std::string::npos || sec == Section::None) {
      error = "line " + std::to_string(line_no) + ": expected key=value inside a section";
      return false;
    }
    const std::string key = trim(std::string_view(line).substr(0, eq));
    const std::string val = trim(std::string_view(line).substr(eq + 1));

    if (sec == Section::Suite) {
      if (key == "name") suite.suite_name = val;
      else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [suite]";
        return false;
      }
    } else if (sec == Section::Case) {
      auto& c = suite.cases.back();
      double dv = 0.0;
      if (key == "id" || key == "case_id") c.case_id = val;
      else if (key == "description") c.description = val;
      else if (key == "kind") {
        if (!parse_case_kind_strict(val, c.kind)) {
          error = "line " + std::to_string(line_no) + ": invalid kind '" + val + "'";
          return false;
        }
      } else if (key == "lat1") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid lat1"; return false; }
        c.start.lat_deg = dv;
      } else if (key == "lon1") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid lon1"; return false; }
        c.start.lon_deg = dv;
      } else if (key == "lat2") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid lat2"; return false; }
        c.end.lat_deg = dv;
      } else if (key == "lon2") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid lon2"; return false; }
        c.end.lon_deg = dv;
      } else if (key == "distance_m") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid distance_m"; return false; }
        c.input_distance_m = dv;
      } else if (key == "azimuth_deg") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid azimuth_deg"; return false; }
        c.input_azimuth_deg = dv;
      } else if (key == "expected_distance_m") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid expected_distance_m"; return false; }
        c.has_expected_distance = true;
        c.expected_distance_m = dv;
      } else if (key == "expected_forward_azimuth_deg") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid expected_forward_azimuth_deg"; return false; }
        c.has_expected_forward_azimuth = true;
        c.expected_forward_azimuth_deg = dv;
      } else if (key == "expected_back_azimuth_deg") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid expected_back_azimuth_deg"; return false; }
        c.has_expected_back_azimuth = true;
        c.expected_back_azimuth_deg = dv;
      } else if (key == "measured_distance_m") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid measured_distance_m"; return false; }
        c.has_measured_distance = true;
        c.measured_distance_m = dv;
      } else if (key == "measured_azimuth_deg") {
        if (!parse_double_strict(val, dv)) { error = "line " + std::to_string(line_no) + ": invalid measured_azimuth_deg"; return false; }
        c.has_measured_azimuth = true;
        c.measured_azimuth_deg = dv;
      } else {
        error = "line " + std::to_string(line_no) + ": unknown key '" + key + "' in [case]";
        return false;
      }
    }
  }

  if (!seen_any) {
    error = "empty geodetic accuracy INI";
    return false;
  }
  out = std::move(suite);
  return true;
}

bool load_geodetic_accuracy_file(const std::string& path, GaAccuracySuite& out, std::string& error) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    error = "cannot open file: " + path;
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  return parse_geodetic_accuracy_ini(ss.str(), out, error);
}

std::string format_geodetic_accuracy_summary(const GeodeticAccuracyReport& report) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(3);
  out << "IHO S-164 §4.6 Geodetic Accuracy Report\n";
  out << "suite=" << report.suite_name << "\n";
  out << "verdict=" << ga_verdict_name(report.verdict) << "\n";
  out << "total_cases=" << report.total_cases << "\n";
  out << "passed_cases=" << report.passed_cases << "\n";
  out << "invalid_issues=" << report.invalid_count << "\n";
  out << "warning_issues=" << report.warning_count << "\n";
  for (const auto& ev : report.evaluations) {
    out << "case=" << ev.case_id << "|" << ga_case_kind_name(ev.kind) << "|"
        << ga_verdict_name(ev.verdict) << "|dist_m=" << ev.computed_distance_m
        << "|err_m=" << ev.distance_error_m << "|tol_m=" << ev.distance_tolerance_m
        << "|brg_err=" << ev.bearing_error_deg << "\n";
  }
  for (const auto& i : report.issues) {
    out << "issue=" << (i.severity == GaIssueSeverity::Invalid ? "Invalid" : "Warning")
        << "|" << i.code << "|" << i.subject << "|" << i.message << "\n";
  }
  return out.str();
}

} // namespace s100
