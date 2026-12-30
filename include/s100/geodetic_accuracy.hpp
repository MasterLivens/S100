#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "s100/projected_data.hpp"

namespace s100 {

inline constexpr double kWgs84SemiMajorMeters = 6378137.0;
// kWgs84InvFlattening (298.257223563) is provided by s100/projected_data.hpp
inline constexpr double kWgs84Flattening = 1.0 / kWgs84InvFlattening;
inline constexpr double kWgs84SemiMinorMeters =
    kWgs84SemiMajorMeters * (1.0 - kWgs84Flattening);
inline constexpr double kMetersPerNauticalMile = 1852.0;
inline constexpr double kIec61174MinDistanceTolMeters = 30.0;
inline constexpr double kIec61174DistanceTolRatio = 0.01;
inline constexpr double kIec61174BearingTolDeg = 1.0;

enum class GaIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class GaVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class GaCaseKind : std::uint8_t {
  GeodesicInverse = 1,
  GeodesicDirect = 2,
  RhumbInverse = 3,
  RhumbDirect = 4
};

struct GaPoint {
  double lat_deg{0.0}; // [-90.0, 90.0]
  double lon_deg{0.0}; // [-180.0, 180.0]
};

struct GaInverseResult {
  double distance_m{0.0};
  double distance_nm{0.0};
  double forward_azimuth_deg{0.0}; // [0.0, 360.0)
  double back_azimuth_deg{0.0};    // [0.0, 360.0)
  bool near_antipodal{false};
};

struct GaDirectResult {
  GaPoint end_point;
  double back_azimuth_deg{0.0}; // [0.0, 360.0)
};

struct GaAccuracyCase {
  std::string case_id; // Required non-empty, unique
  std::string description;
  GaCaseKind kind{GaCaseKind::GeodesicInverse};
  GaPoint start;
  // Used by Inverse cases (and as expected end point for Direct cases)
  GaPoint end;
  // Input for Direct cases
  double input_distance_m{0.0};
  double input_azimuth_deg{0.0};
  // Expected references for Inverse cases (optional custom override)
  bool has_expected_distance{false};
  double expected_distance_m{0.0};
  bool has_expected_forward_azimuth{false};
  double expected_forward_azimuth_deg{0.0};
  bool has_expected_back_azimuth{false};
  double expected_back_azimuth_deg{0.0};
  // Optional measured EBL/VRM values (when present, validated against expected/computed)
  bool has_measured_distance{false};
  double measured_distance_m{0.0};
  bool has_measured_azimuth{false};
  double measured_azimuth_deg{0.0};
};

struct GaAccuracySuite {
  std::string suite_name;
  std::vector<GaAccuracyCase> cases;
};

struct GaCaseEvaluation {
  std::string case_id;
  GaCaseKind kind{GaCaseKind::GeodesicInverse};
  GaVerdict verdict{GaVerdict::Valid};
  double computed_distance_m{0.0};
  double computed_distance_nm{0.0};
  double computed_forward_azimuth_deg{0.0};
  double computed_back_azimuth_deg{0.0};
  GaPoint computed_end;
  double distance_error_m{0.0};
  double distance_tolerance_m{kIec61174MinDistanceTolMeters};
  double bearing_error_deg{0.0};
};

struct GaValidationIssue {
  GaIssueSeverity severity{GaIssueSeverity::Invalid};
  std::string code;
  std::string subject;
  std::string message;
};

struct GeodeticAccuracyReport {
  GaVerdict verdict{GaVerdict::Valid};
  int invalid_count{0};
  int warning_count{0};
  int total_cases{0};
  int passed_cases{0};
  std::string suite_name;
  std::vector<GaCaseEvaluation> evaluations;
  std::vector<GaValidationIssue> issues;
};

double normalize_azimuth_deg(double deg);
double normalize_lon_deg(double deg);
double angular_diff_deg(double a_deg, double b_deg);
double iec61174_distance_tolerance_m(double true_distance_m);

bool solve_geodesic_inverse(const GaPoint& p1, const GaPoint& p2,
                            GaInverseResult& out, std::string& error);
bool solve_geodesic_direct(const GaPoint& p1, double distance_m,
                           double forward_azimuth_deg,
                           GaDirectResult& out, std::string& error);
bool solve_rhumb_inverse(const GaPoint& p1, const GaPoint& p2,
                         GaInverseResult& out, std::string& error);
bool solve_rhumb_direct(const GaPoint& p1, double distance_m,
                        double azimuth_deg,
                        GaDirectResult& out, std::string& error);

GaAccuracySuite builtin_s164_accuracy_suite();

const char* ga_verdict_name(GaVerdict v);
const char* ga_case_kind_name(GaCaseKind k);

GeodeticAccuracyReport validate_geodetic_accuracy(const GaAccuracySuite& suite);
bool parse_geodetic_accuracy_ini(std::string_view text, GaAccuracySuite& out, std::string& error);
bool load_geodetic_accuracy_file(const std::string& path, GaAccuracySuite& out, std::string& error);
std::string format_geodetic_accuracy_summary(const GeodeticAccuracyReport& report);

} // namespace s100
