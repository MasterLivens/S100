#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

inline constexpr double kPolarLatitudeBoundaryDeg = 85.0;
inline constexpr double kExtremeConvergenceLatDeg = 89.0;
inline constexpr double kPolarRoundTripTolMeters = 0.5;

enum class PlIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class PlVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class PlProjection : std::uint8_t {
  Mercator = 1,
  PolarStereographicNorth = 2,
  PolarStereographicSouth = 3
};

struct PlXY {
  double x_m{0.0};
  double y_m{0.0};
};

struct PlLatLon {
  double lat_deg{0.0}; // [-90.0, 90.0]
  double lon_deg{0.0}; // [-180.0, 180.0]
};

struct PlViewportCase {
  std::string case_id;              // Required non-empty, unique
  std::string cell_id;              // e.g. "101AA00NPOL3.000"
  bool polar_capability{false};     // false = non-polar ECDIS; true = polar-capable ECDIS
  PlProjection projection{PlProjection::Mercator};
  double central_meridian_deg{0.0}; // [-180, 180], default 0.0
  double center_lat_deg{0.0};       // [-90, 90]
  double center_lon_deg{0.0};       // [-180, 180]
  double cell_min_lat_deg{0.0};     // [-90, 90]
  double cell_max_lat_deg{0.0};     // [-90, 90], cell_max_lat_deg >= cell_min_lat_deg
  int cell_max_display_scale{3000000}; // > 0
  int display_scale{3000000};          // > 0
  // Non-polar ECDIS >85° suppression state (true = compliant suppression above 85°)
  bool suppresses_above_85{true};
};

struct PlSuite {
  std::string suite_name;
  std::vector<PlViewportCase> cases;
};

struct PlCaseEvaluation {
  std::string case_id;
  std::string cell_id;
  PlVerdict verdict{PlVerdict::Valid};
  PlProjection projection{PlProjection::Mercator};
  bool display_suppressed{false};
  bool boundary_clipped{false};
  PlXY projected_center;
  double round_trip_error_m{0.0};
  double meridian_convergence_deg{0.0}; // Grid north vs true north offset
  double overscale_factor{1.0};
  bool overscale_active{false};
};

struct PlValidationIssue {
  PlIssueSeverity severity{PlIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct PolarRegionsReport {
  PlVerdict verdict{PlVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  int total_cases{0};
  int polar_capable_cases{0};
  int suppressed_cases{0};
  int overscale_cases{0};
  std::string suite_name;
  std::vector<PlCaseEvaluation> evaluations;
  std::vector<PlValidationIssue> issues;
};

const char* pl_verdict_name(PlVerdict v);
const char* pl_projection_name(PlProjection p);

// WGS-84 ellipsoidal Polar Stereographic (k0 = 1.0 at ±90° so pole maps to (0, 0) cleanly)
bool polar_stereographic_forward(double lat_deg, double lon_deg,
                                 bool north_pole, double central_meridian_deg,
                                 PlXY& out, std::string& error);
bool polar_stereographic_inverse(double x_m, double y_m,
                                 bool north_pole, double central_meridian_deg,
                                 PlLatLon& out, std::string& error);

// WGS-84 Mercator forward/inverse (strictly for |lat| <= 85°)
bool mercator_forward(double lat_deg, double lon_deg, double central_meridian_deg,
                      PlXY& out, std::string& error);
bool mercator_inverse(double x_m, double y_m, double central_meridian_deg,
                      PlLatLon& out, std::string& error);

// Meridian convergence (degrees, normalized to (-180, 180]):
// North Pole: +(lon - central_meridian); South Pole: -(lon - central_meridian); Mercator: 0.0
double polar_meridian_convergence_deg(PlProjection proj, double lon_deg,
                                      double central_meridian_deg);

PlSuite builtin_s164_polar_regions_suite();
PolarRegionsReport evaluate_polar_regions(const PlSuite& suite);
bool parse_polar_regions_ini(std::string_view text, PlSuite& out, std::string& error);
bool load_polar_regions_file(const std::string& path, PlSuite& out, std::string& error);
std::string format_polar_regions_summary(const PolarRegionsReport& report);

} // namespace s100
