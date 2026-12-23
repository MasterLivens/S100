#pragma once

#include "s100/types.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace s100 {

// WGS 84 ellipsoid constants (S-98 Appendix H / EPSG)
inline constexpr double kWgs84SemiMajorA = 6378137.0;
inline constexpr double kWgs84InvFlattening = 298.257223563;
inline constexpr double kUtmFalseEasting = 500000.0;
inline constexpr double kUtmNorthFalseNorthing = 0.0;
inline constexpr double kUtmSouthFalseNorthing = 10000000.0;
inline constexpr double kUtmScaleFactorK0 = 0.9996;
inline constexpr double kUpsFalseEasting = 2000000.0;
inline constexpr double kUpsFalseNorthing = 2000000.0;
inline constexpr double kUpsScaleFactorK0 = 0.994;

enum class ProjectedCrsKind : std::uint8_t {
  Unsupported = 0,
  GeographicWgs84 = 1,  // EPSG:4326
  UtmNorth = 2,         // EPSG:32601..32660
  UtmSouth = 3,         // EPSG:32701..32760
  UpsNorth = 4,         // EPSG:5041
  UpsSouth = 5          // EPSG:5042
};

enum class ProjectedEligibility : std::uint8_t {
  Allowed = 0,
  PolicyRejected = 1,   // S-98 §6.1.2: only S-102 and S-104 may use UTM/UPS
  UnsupportedCrs = 2    // Unknown or unsupported EPSG
};

struct ProjectedCrsInfo {
  int epsg{0};
  ProjectedCrsKind kind{ProjectedCrsKind::Unsupported};
  int utm_zone{0};             // 1..60 for UTM, 0 otherwise
  double central_meridian_deg{0.0};
  double false_easting_m{0.0};
  double false_northing_m{0.0};
  double scale_factor_k0{1.0};
  std::string label;           // e.g. "WGS 84", "UTM 45N", "UTM 45S", "UPS North", "UPS South", "Unsupported"
};

struct InverseGeoResult {
  bool ok{false};
  double lat_deg{0.0};
  double lon_deg{0.0};
  bool is_pole{false};
  bool out_of_nominal_domain{false};
  std::string warning;
  std::string error;
};

struct ProjectedGridSpec {
  double origin_e{0.0};
  double origin_n{0.0};
  double dx{0.0};
  double dy{0.0};
  int ncols{0};
  int nrows{0};
};

struct ProjectedEnvelopeResult {
  bool ok{false};
  Bounds wgs84_bounds;         // valid = true when ok
  bool covers_pole{false};
  bool out_of_nominal_domain{false};
  std::string warning;
  std::string error;
};

enum class ProjectedItemKind : std::uint8_t {
  Point = 1,
  DatasetGrid = 2
};

struct ProjectedScenarioItem {
  std::string id;
  std::string product;         // normalized uppercase, e.g. "S-102", "S-104", "S-101"
  int epsg{0};
  ProjectedItemKind kind{ProjectedItemKind::Point};
  // Used when kind == Point (for EPSG:4326: easting = lon_deg, northing = lat_deg)
  double easting{0.0};
  double northing{0.0};
  // Used when kind == DatasetGrid
  ProjectedGridSpec grid;
};

struct ProjectedItemAssessment {
  ProjectedScenarioItem item;
  ProjectedCrsInfo crs;
  ProjectedEligibility eligibility{ProjectedEligibility::UnsupportedCrs};
  std::string eligibility_reason;
  bool conversion_ok{false};
  double lat_deg{0.0};         // Point result (or grid center for DatasetGrid)
  double lon_deg{0.0};
  Bounds wgs84_bounds;         // Valid for DatasetGrid (and degenerate point bounds for Point)
  bool is_pole{false};
  bool covers_pole{false};
  bool out_of_nominal_domain{false};
  std::string warning;
  std::string error;
};

struct ProjectedDataReport {
  std::vector<ProjectedItemAssessment> items;
  std::size_t allowed_count{0};
  std::size_t policy_rejected_count{0};
  std::size_t unsupported_crs_count{0};
  std::size_t geographic_count{0};
  std::size_t utm_count{0};
  std::size_t ups_count{0};
};

// EPSG classification & S-98 §6.1.2 product eligibility
ProjectedCrsInfo classify_projected_crs(int epsg);
ProjectedEligibility evaluate_projected_eligibility(const std::string& product,
                                                    int epsg,
                                                    std::string* reason = nullptr);

// S-98 Appendix H inverse conversions
InverseGeoResult utm_to_wgs84(int zone, bool northern_hemisphere, double easting, double northing);
InverseGeoResult ups_north_to_wgs84(double easting, double northing);
InverseGeoResult ups_south_to_wgs84(double easting, double northing);
InverseGeoResult projected_to_wgs84(int epsg, double easting_or_lon, double northing_or_lat);

// Grid bounding box -> WGS 84 geographic envelope (corners + edge midpoints + center + pole check)
ProjectedEnvelopeResult projected_grid_to_wgs84_envelope(int epsg, const ProjectedGridSpec& grid);

// Full scenario evaluation
ProjectedDataReport evaluate_projected_data(const std::vector<ProjectedScenarioItem>& items);

// Zero-dependency INI parser
bool parse_projected_spec_text(const std::string& text,
                               std::vector<ProjectedScenarioItem>* out,
                               std::string* error = nullptr);
bool load_projected_spec_file(const std::filesystem::path& path,
                              std::vector<ProjectedScenarioItem>* out,
                              std::string* error = nullptr);

// Deterministic text summary for --dump-projected & CTest
std::string format_projected_data_text(const ProjectedDataReport& report);

}  // namespace s100
