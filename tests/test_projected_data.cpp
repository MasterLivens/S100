#include "s100/projected_data.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg, int line) {
  if (!cond) {
    std::cerr << "FAIL [line " << line << "]: " << msg << "\n";
    ++g_failures;
  }
}

#define CHECK(cond, msg) check((cond), (msg), __LINE__)

bool near(double a, double b, double tol) {
  return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= tol;
}

// Independent WGS 84 forward UTM (Karney/Krüger 4th-order) for round-trip cross-verification
void forward_utm_wgs84(int zone, bool north, double lat_deg, double lon_deg,
                       double* out_e, double* out_n) {
  constexpr double kPi = 3.141592653589793238462643383279502884;
  const double a = s100::kWgs84SemiMajorA;
  const double f = 1.0 / s100::kWgs84InvFlattening;
  const double e = std::sqrt(2.0 * f - f * f);
  const double n = f / (2.0 - f);
  const double n2 = n * n, n3 = n2 * n, n4 = n2 * n2;
  const double B = (a / (1.0 + n)) * (1.0 + n2 / 4.0 + n4 / 64.0);
  const double h1 = n / 2.0 - 2.0 * n2 / 3.0 + 5.0 * n3 / 16.0 + 41.0 * n4 / 180.0;
  const double h2 = 13.0 * n2 / 48.0 - 3.0 * n3 / 5.0 + 557.0 * n4 / 1440.0;
  const double h3 = 61.0 * n3 / 240.0 - 103.0 * n4 / 140.0;
  const double h4 = 49561.0 * n4 / 161280.0;

  const double phi = lat_deg * kPi / 180.0;
  const double lon0 = (6.0 * zone - 183.0) * kPi / 180.0;
  const double dlon = lon_deg * kPi / 180.0 - lon0;

  const double Q = std::asinh(std::tan(phi)) - e * std::atanh(e * std::sin(phi));
  const double beta = std::atan(std::sinh(Q));
  const double eta0 = std::atanh(std::cos(beta) * std::sin(dlon));
  const double xi0 = std::asin(std::sin(beta) * std::cosh(eta0));

  const double xi = xi0
                    + h1 * std::sin(2.0 * xi0) * std::cosh(2.0 * eta0)
                    + h2 * std::sin(4.0 * xi0) * std::cosh(4.0 * eta0)
                    + h3 * std::sin(6.0 * xi0) * std::cosh(6.0 * eta0)
                    + h4 * std::sin(8.0 * xi0) * std::cosh(8.0 * eta0);
  const double eta = eta0
                     + h1 * std::cos(2.0 * xi0) * std::sinh(2.0 * eta0)
                     + h2 * std::cos(4.0 * xi0) * std::sinh(4.0 * eta0)
                     + h3 * std::cos(6.0 * xi0) * std::sinh(6.0 * eta0)
                     + h4 * std::cos(8.0 * xi0) * std::sinh(8.0 * eta0);

  *out_e = s100::kUtmFalseEasting + s100::kUtmScaleFactorK0 * B * eta;
  *out_n = (north ? s100::kUtmNorthFalseNorthing : s100::kUtmSouthFalseNorthing) +
           s100::kUtmScaleFactorK0 * B * xi;
}

// Independent WGS 84 forward UPS (EPSG Polar Stereographic Variant A)
void forward_ups_wgs84(bool north, double lat_deg, double lon_deg,
                       double* out_e, double* out_n) {
  constexpr double kPi = 3.141592653589793238462643383279502884;
  const double a = s100::kWgs84SemiMajorA;
  const double f = 1.0 / s100::kWgs84InvFlattening;
  const double e = std::sqrt(2.0 * f - f * f);
  const double phi = std::abs(lat_deg) * kPi / 180.0;
  const double lam = lon_deg * kPi / 180.0;

  const double t = std::tan(kPi / 4.0 - phi / 2.0) /
                   std::pow((1.0 - e * std::sin(phi)) / (1.0 + e * std::sin(phi)), e / 2.0);
  const double k_factor = std::sqrt(std::pow(1.0 + e, 1.0 + e) * std::pow(1.0 - e, 1.0 - e));
  const double rho = 2.0 * a * s100::kUpsScaleFactorK0 * t / k_factor;

  if (north) {
    *out_e = s100::kUpsFalseEasting + rho * std::sin(lam);
    *out_n = s100::kUpsFalseNorthing - rho * std::cos(lam);
  } else {
    *out_e = s100::kUpsFalseEasting + rho * std::sin(lam);
    *out_n = s100::kUpsFalseNorthing + rho * std::cos(lam);
  }
}

}  // namespace

int main() {
  // 1. WGS 84 constants & EPSG classification
  CHECK(near(s100::kWgs84SemiMajorA, 6378137.0, 1e-9), "WGS84 semi-major a");
  CHECK(near(s100::kWgs84InvFlattening, 298.257223563, 1e-12), "WGS84 1/f");
  CHECK(near(s100::kUtmScaleFactorK0, 0.9996, 1e-12), "UTM k0");
  CHECK(near(s100::kUpsScaleFactorK0, 0.994, 1e-12), "UPS k0");

  {
    auto c4326 = s100::classify_projected_crs(4326);
    CHECK(c4326.kind == s100::ProjectedCrsKind::GeographicWgs84, "EPSG:4326 kind");
    CHECK(c4326.label == "WGS 84", "EPSG:4326 label");

    auto c32601 = s100::classify_projected_crs(32601);
    CHECK(c32601.kind == s100::ProjectedCrsKind::UtmNorth, "EPSG:32601 kind");
    CHECK(c32601.utm_zone == 1 && near(c32601.central_meridian_deg, -177.0, 1e-9), "UTM 1N CM");
    CHECK(c32601.false_northing_m == 0.0 && c32601.label == "UTM 1N", "UTM 1N params");

    auto c32631 = s100::classify_projected_crs(32631);
    CHECK(c32631.kind == s100::ProjectedCrsKind::UtmNorth && c32631.utm_zone == 31 &&
              near(c32631.central_meridian_deg, 3.0, 1e-9),
          "UTM 31N params");

    auto c32645 = s100::classify_projected_crs(32645);
    CHECK(c32645.kind == s100::ProjectedCrsKind::UtmNorth && c32645.utm_zone == 45 &&
              near(c32645.central_meridian_deg, 87.0, 1e-9),
          "UTM 45N params");

    auto c32745 = s100::classify_projected_crs(32745);
    CHECK(c32745.kind == s100::ProjectedCrsKind::UtmSouth && c32745.utm_zone == 45 &&
              near(c32745.false_northing_m, 10000000.0, 1e-9) && c32745.label == "UTM 45S",
          "UTM 45S params");

    auto c32760 = s100::classify_projected_crs(32760);
    CHECK(c32760.kind == s100::ProjectedCrsKind::UtmSouth && c32760.utm_zone == 60 &&
              near(c32760.central_meridian_deg, 177.0, 1e-9),
          "UTM 60S params");

    auto c5041 = s100::classify_projected_crs(5041);
    CHECK(c5041.kind == s100::ProjectedCrsKind::UpsNorth && c5041.label == "UPS North" &&
              near(c5041.false_easting_m, 2000000.0, 1e-9),
          "UPS North params");

    auto c5042 = s100::classify_projected_crs(5042);
    CHECK(c5042.kind == s100::ProjectedCrsKind::UpsSouth && c5042.label == "UPS South" &&
              near(c5042.scale_factor_k0, 0.994, 1e-12),
          "UPS South params");

    CHECK(s100::classify_projected_crs(3857).kind == s100::ProjectedCrsKind::Unsupported, "3857 unsupported");
    CHECK(s100::classify_projected_crs(32600).kind == s100::ProjectedCrsKind::Unsupported, "32600 unsupported");
    CHECK(s100::classify_projected_crs(32661).kind == s100::ProjectedCrsKind::Unsupported, "32661 unsupported");
    CHECK(s100::classify_projected_crs(32700).kind == s100::ProjectedCrsKind::Unsupported, "32700 unsupported");
    CHECK(s100::classify_projected_crs(32761).kind == s100::ProjectedCrsKind::Unsupported, "32761 unsupported");
  }

  // 2. S-98 §6.1.2 product eligibility
  {
    std::string reason;
    CHECK(s100::evaluate_projected_eligibility("S-102", 4326, &reason) == s100::ProjectedEligibility::Allowed, "S-102 4326");
    CHECK(s100::evaluate_projected_eligibility("s-102", 32631, &reason) == s100::ProjectedEligibility::Allowed, "s-102 UTM");
    CHECK(s100::evaluate_projected_eligibility("S-102", 5041, &reason) == s100::ProjectedEligibility::Allowed, "S-102 UPS N");
    CHECK(s100::evaluate_projected_eligibility("S-104", 32745, &reason) == s100::ProjectedEligibility::Allowed, "S-104 UTM S");
    CHECK(s100::evaluate_projected_eligibility("S-104", 5042, &reason) == s100::ProjectedEligibility::Allowed, "S-104 UPS S");

    CHECK(s100::evaluate_projected_eligibility("S-101", 4326, &reason) == s100::ProjectedEligibility::Allowed, "S-101 4326");
    CHECK(s100::evaluate_projected_eligibility("S-101", 32631, &reason) == s100::ProjectedEligibility::PolicyRejected, "S-101 UTM rejected");
    CHECK(s100::evaluate_projected_eligibility("S-111", 5041, &reason) == s100::ProjectedEligibility::PolicyRejected, "S-111 UPS rejected");
    CHECK(s100::evaluate_projected_eligibility("S-124", 32760, &reason) == s100::ProjectedEligibility::PolicyRejected, "S-124 UTM rejected");

    CHECK(s100::evaluate_projected_eligibility("S-102", 3857, &reason) == s100::ProjectedEligibility::UnsupportedCrs, "S-102 3857 unsupp");
    CHECK(s100::evaluate_projected_eligibility("S-101", 9999, &reason) == s100::ProjectedEligibility::UnsupportedCrs, "S-101 9999 unsupp");
  }

  // 3. UTM North/South inverse accuracy (< 1e-6 deg) + edge cases
  {
    struct UtmTestPt {
      int zone;
      bool north;
      double lat;
      double lon;
    };
    const UtmTestPt pts[] = {
        {1, true, 64.5, -176.25},
        {31, true, 51.507351, 0.127758},
        {45, true, 22.572646, 88.363895},
        {45, false, -33.868820, 86.250000},
        {60, false, -41.286460, 174.776236},
    };
    for (const auto& pt : pts) {
      double e = 0.0, n = 0.0;
      forward_utm_wgs84(pt.zone, pt.north, pt.lat, pt.lon, &e, &n);
      const auto res = s100::utm_to_wgs84(pt.zone, pt.north, e, n);
      CHECK(res.ok, "UTM inverse ok");
      CHECK(near(res.lat_deg, pt.lat, 1e-6), "UTM inverse lat within 1e-6 deg");
      CHECK(near(res.lon_deg, pt.lon, 1e-6), "UTM inverse lon within 1e-6 deg");
      CHECK(!res.out_of_nominal_domain, "UTM inside nominal domain");
    }

    // Known EPSG / NGA control point: UTM Zone 31N (E=500000, N=0) -> (0 deg N, 3 deg E)
    {
      const auto res = s100::utm_to_wgs84(31, true, 500000.0, 0.0);
      CHECK(res.ok && near(res.lat_deg, 0.0, 1e-9) && near(res.lon_deg, 3.0, 1e-9), "UTM 31N equator CM");
    }

    // Out of nominal domain (>84N and <-80S)
    {
      double e = 0.0, n = 0.0;
      forward_utm_wgs84(33, true, 85.5, 15.5, &e, &n);
      const auto res = s100::utm_to_wgs84(33, true, e, n);
      CHECK(res.ok && res.out_of_nominal_domain && !res.warning.empty(), "UTM >84N flagged");
      CHECK(near(res.lat_deg, 85.5, 1e-5), "UTM >84N lat accurate");
    }
    {
      double e = 0.0, n = 0.0;
      forward_utm_wgs84(33, false, -82.0, 15.0, &e, &n);
      const auto res = s100::utm_to_wgs84(33, false, e, n);
      CHECK(res.ok && res.out_of_nominal_domain && !res.warning.empty(), "UTM <-80S flagged");
      CHECK(near(res.lat_deg, -82.0, 1e-5), "UTM <-80S lat accurate");
    }

    // Invalid inputs
    CHECK(!s100::utm_to_wgs84(0, true, 500000.0, 0.0).ok, "UTM zone 0 rejected");
    CHECK(!s100::utm_to_wgs84(61, false, 500000.0, 5000000.0).ok, "UTM zone 61 rejected");
    CHECK(!s100::utm_to_wgs84(31, true, std::numeric_limits<double>::quiet_NaN(), 0.0).ok, "UTM NaN rejected");
    CHECK(!s100::utm_to_wgs84(31, true, 500000.0, std::numeric_limits<double>::infinity()).ok, "UTM Inf rejected");
  }

  // 4. UPS North & South inverse accuracy + exact poles + E=2000000 meridian/antimeridian contract
  {
    const auto np = s100::ups_north_to_wgs84(2000000.0, 2000000.0);
    CHECK(np.ok && np.is_pole && np.lat_deg == 90.0 && np.lon_deg == 0.0 && !std::signbit(np.lon_deg),
          "UPS North exact pole");

    const auto sp = s100::ups_south_to_wgs84(2000000.0, 2000000.0);
    CHECK(sp.ok && sp.is_pole && sp.lat_deg == -90.0 && sp.lon_deg == 0.0 && !std::signbit(sp.lon_deg),
          "UPS South exact pole");

    // E = 2000000 prime meridian (0 deg) vs antimeridian (+180 deg)
    const auto un_prime = s100::ups_north_to_wgs84(2000000.0, 1500000.0);
    CHECK(un_prime.ok && !un_prime.is_pole && near(un_prime.lon_deg, 0.0, 1e-12) && !std::signbit(un_prime.lon_deg),
          "UPS North E=2M N<2M -> lon=0");
    const auto un_anti = s100::ups_north_to_wgs84(2000000.0, 2500000.0);
    CHECK(un_anti.ok && !un_anti.is_pole && near(un_anti.lon_deg, 180.0, 1e-12),
          "UPS North E=2M N>2M -> lon=+180");

    const auto us_prime = s100::ups_south_to_wgs84(2000000.0, 2500000.0);
    CHECK(us_prime.ok && !us_prime.is_pole && near(us_prime.lon_deg, 0.0, 1e-12) && !std::signbit(us_prime.lon_deg),
          "UPS South E=2M N>2M -> lon=0");
    const auto us_anti = s100::ups_south_to_wgs84(2000000.0, 1500000.0);
    CHECK(us_anti.ok && !us_anti.is_pole && near(us_anti.lon_deg, 180.0, 1e-12),
          "UPS South E=2M N<2M -> lon=+180");

    // 4 quadrants round-trip for UPS North & South (< 1e-6 deg)
    const double test_lons[] = {35.0, 135.0, -45.0, -140.0};
    for (double lon : test_lons) {
      double e = 0.0, n = 0.0;
      forward_ups_wgs84(true, 86.25, lon, &e, &n);
      const auto rn = s100::ups_north_to_wgs84(e, n);
      CHECK(rn.ok && !rn.out_of_nominal_domain, "UPS North quadrant ok");
      CHECK(near(rn.lat_deg, 86.25, 1e-6) && near(rn.lon_deg, lon, 1e-6), "UPS North quadrant < 1e-6 deg");

      forward_ups_wgs84(false, -84.75, lon, &e, &n);
      const auto rs = s100::ups_south_to_wgs84(e, n);
      CHECK(rs.ok && !rs.out_of_nominal_domain, "UPS South quadrant ok");
      CHECK(near(rs.lat_deg, -84.75, 1e-6) && near(rs.lon_deg, lon, 1e-6), "UPS South quadrant < 1e-6 deg");
    }

    // Out of nominal domain checks
    {
      double e = 0.0, n = 0.0;
      forward_ups_wgs84(true, 80.0, 20.0, &e, &n);
      const auto rn = s100::ups_north_to_wgs84(e, n);
      CHECK(rn.ok && rn.out_of_nominal_domain && !rn.warning.empty(), "UPS North <83.5 flagged");

      forward_ups_wgs84(false, -75.0, -30.0, &e, &n);
      const auto rs = s100::ups_south_to_wgs84(e, n);
      CHECK(rs.ok && rs.out_of_nominal_domain && !rs.warning.empty(), "UPS South >-79.5 flagged");
    }

    CHECK(!s100::ups_north_to_wgs84(std::numeric_limits<double>::quiet_NaN(), 2000000.0).ok, "UPS N NaN rejected");
    CHECK(!s100::ups_south_to_wgs84(2000000.0, std::numeric_limits<double>::infinity()).ok, "UPS S Inf rejected");
  }

  // 5. Projected grid -> WGS 84 envelope (UTM + UPS covering pole)
  {
    s100::ProjectedGridSpec utm_grid{450000.0, 5700000.0, 1000.0, 1000.0, 11, 11};
    const auto env = s100::projected_grid_to_wgs84_envelope(32631, utm_grid);
    CHECK(env.ok && env.wgs84_bounds.valid && !env.covers_pole, "UTM grid envelope ok");
    CHECK(env.wgs84_bounds.west < env.wgs84_bounds.east && env.wgs84_bounds.south < env.wgs84_bounds.north,
          "UTM grid bounds ordered");

    s100::ProjectedGridSpec pole_grid{1950000.0, 1950000.0, 10000.0, 10000.0, 11, 11};
    const auto penv = s100::projected_grid_to_wgs84_envelope(5041, pole_grid);
    CHECK(penv.ok && penv.covers_pole && penv.wgs84_bounds.valid, "UPS North pole-covering grid");
    CHECK(penv.wgs84_bounds.west == -180.0 && penv.wgs84_bounds.east == 180.0 && penv.wgs84_bounds.north == 90.0,
          "UPS North pole bounds [-180, 180] and north=90");

    const auto spenv = s100::projected_grid_to_wgs84_envelope(5042, pole_grid);
    CHECK(spenv.ok && spenv.covers_pole && spenv.wgs84_bounds.south == -90.0, "UPS South pole bounds south=-90");

    s100::ProjectedGridSpec bad_grid{0.0, 0.0, 0.0, 10.0, 10, 10};
    CHECK(!s100::projected_grid_to_wgs84_envelope(32631, bad_grid).ok, "invalid dx=0 rejected");
  }

  // 6. INI parsing + evaluate_projected_data + format_projected_data_text
  {
    const std::string valid_ini = R"(
# Projected Data scenario
[point]
id = PT_UTM31N
product = s-102
epsg = 32631
easting = 500000.0
northing = 5700000.0

[point]
id = PT_UPS_POLE
product = S-104
epsg = 5041
easting = 2000000.0
northing = 2000000.0

[dataset]
id = DS_UPS_ARCTIC
product = S-102
epsg = 5041
origin_e = 1950000.0
origin_n = 1950000.0
dx = 10000.0
dy = 10000.0
ncols = 11
nrows = 11

[point]
id = PT_S101_GEO
product = S-101
epsg = 4326
lon = 103.8198
lat = 1.3521

[point]
id = PT_S101_UTM_REJ
product = S-101
epsg = 32648
easting = 368800.0
northing = 149500.0

[point]
id = PT_UNSUPP
product = S-102
epsg = 3857
easting = 1000.0
northing = 2000.0
)";
    std::vector<s100::ProjectedScenarioItem> items;
    std::string err;
    CHECK(s100::parse_projected_spec_text(valid_ini, &items, &err), "parse valid ini");
    CHECK(items.size() == 6, "parsed 6 items");

    const auto report = s100::evaluate_projected_data(items);
    CHECK(report.items.size() == 6, "report 6 items");
    CHECK(report.allowed_count == 4, "4 allowed");
    CHECK(report.policy_rejected_count == 1, "1 policy rejected");
    CHECK(report.unsupported_crs_count == 1, "1 unsupported crs");
    CHECK(report.geographic_count == 1 && report.utm_count == 2 && report.ups_count == 2, "breakdown counts");
    CHECK(report.items[1].is_pole && report.items[2].covers_pole, "pole flags set");
    CHECK(!report.items[4].conversion_ok && report.items[4].eligibility == s100::ProjectedEligibility::PolicyRejected,
          "S-101 UTM rejected");

    const std::string text = s100::format_projected_data_text(report);
    CHECK(text.find("Items: 6") != std::string::npos, "text has Items: 6");
    CHECK(text.find("Allowed: 4") != std::string::npos, "text has Allowed: 4");
    CHECK(text.find("Policy Rejected: 1") != std::string::npos, "text has Policy Rejected: 1");
    CHECK(text.find("Unsupported CRS: 1") != std::string::npos, "text has Unsupported CRS: 1");
    CHECK(text.find("Breakdown: WGS84=1 UTM=2 UPS=2") != std::string::npos, "text has Breakdown");
    CHECK(text.find("PT_UTM31N | S-102 | EPSG:32631 (UTM 31N)") != std::string::npos, "text has PT_UTM31N");
    CHECK(text.find("DS_UPS_ARCTIC | S-102 | EPSG:5041 (UPS North)") != std::string::npos, "text has DS_UPS_ARCTIC");
    CHECK(text.find("PT_S101_UTM_REJ | S-101 | EPSG:32648 (UTM 48N) | Point | REJECTED") != std::string::npos,
          "text has REJECTED");
    CHECK(text.find("PT_UNSUPP | S-102 | EPSG:3857 (Unsupported) | Point | UNSUPP") != std::string::npos,
          "text has UNSUPP");

    // Invalid INI cases
    std::vector<s100::ProjectedScenarioItem> bad;
    CHECK(!s100::parse_projected_spec_text("", &bad, &err), "empty ini rejected");
    CHECK(!s100::parse_projected_spec_text("[unknown]\nid=1\n", &bad, &err), "unknown section rejected");
    CHECK(!s100::parse_projected_spec_text("[point]\nid=1\nproduct=S-102\n", &bad, &err), "missing epsg rejected");
    CHECK(!s100::parse_projected_spec_text("[dataset]\nid=1\nproduct=S-102\nepsg=32631\norigin_e=0\norigin_n=0\ndx=-1\ndy=1\nncols=2\nnrows=2\n", &bad, &err),
          "negative dx rejected");
    CHECK(!s100::load_projected_spec_file("/nonexistent/path/projected.ini", &bad, &err), "missing file rejected");
  }

  if (g_failures > 0) {
    std::cerr << "Total failures: " << g_failures << "\n";
    return 1;
  }
  std::cout << "s100_projected_data: ALL CHECKS PASSED\n";
  return 0;
}
