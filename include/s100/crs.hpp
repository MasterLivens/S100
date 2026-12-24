#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class CrsKind : std::uint8_t {
  Geodetic = 1,
  Projected = 2,
  Vertical = 3,
  Image = 4,
  Compound = 5
};

enum class CrsCsKind : std::uint8_t {
  Ellipsoidal = 1,
  Cartesian = 2,
  Vertical = 3,
  Affine = 4
};

enum class CrsDatumKind : std::uint8_t {
  Geodetic = 1,
  Vertical = 2,
  Image = 3
};

// Table 6-10 CS_AxisDirection
enum class CrsAxisDirection : std::uint8_t {
  North = 1,
  East = 2,
  South = 3,
  West = 4,
  Up = 5,
  Down = 6,
  GeocentricX = 7,
  GeocentricY = 8,
  GeocentricZ = 9,
  DisplayLeft = 10,
  DisplayRight = 11,
  DisplayUp = 12,
  DisplayDown = 13
};

// Table 6-11 CS_RangeMeaning
enum class CrsRangeMeaning : std::uint8_t {
  Unspecified = 0,
  Exact = 1,
  WrapAround = 2
};

enum class CrsOperationKind : std::uint8_t {
  Conversion = 1,
  Transformation = 2,
  Concatenated = 3
};

enum class CrsIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class CrsVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

struct CrsIdentifier {
  std::string code;       // Required non-empty (Table 6-2)
  std::string code_space; // Optional
  std::string authority;  // Optional
  std::string version;    // Optional
};

struct CrsPrimeMeridian {
  std::string id;
  CrsIdentifier name;
  double greenwich_longitude{0.0}; // Finite in [-180, 180]
};

struct CrsEllipsoid {
  std::string id;
  CrsIdentifier name;
  double semi_major_axis{0.0};     // Finite > 0
  bool has_semi_minor_axis{false};
  double semi_minor_axis{0.0};     // 0 < b <= a
  bool has_inverse_flattening{false};
  double inverse_flattening{0.0};  // > 1.0 (not allowed for sphere)
  bool is_sphere{false};           // Mutually exclusive with above two
};

struct CrsDatum {
  std::string id;
  CrsIdentifier name;
  CrsDatumKind kind{CrsDatumKind::Geodetic};
  std::vector<std::string> scopes; // M [1..*] (Table 6-12)
  std::string ellipsoid_id;        // Required for GeodeticDatum
  std::string prime_meridian_id;   // Required for GeodeticDatum
  std::string domain_of_validity;  // Optional (missing => Warning)
};

struct CrsAxis {
  std::string id;
  CrsIdentifier name;
  std::string abbrev;              // Required non-empty
  std::string unit;                // Required non-empty
  CrsAxisDirection direction{CrsAxisDirection::North};
  bool has_min_value{false};
  double min_value{0.0};
  bool has_max_value{false};
  double max_value{0.0};
  CrsRangeMeaning range_meaning{CrsRangeMeaning::Unspecified};
};

struct CrsCoordinateSystem {
  std::string id;
  CrsIdentifier name;
  CrsCsKind kind{CrsCsKind::Ellipsoidal};
  std::vector<CrsAxis> axes;
};

struct CrsDefinition {
  std::string id;
  CrsIdentifier name;
  CrsKind kind{CrsKind::Geodetic};
  std::string cs_id;               // Single CRS
  std::string datum_id;            // Geodetic / Vertical / Image CRS
  std::string base_crs_id;         // ProjectedCRS -> GeodeticCRS
  std::string conversion_id;       // ProjectedCRS -> Conversion
  bool is_ellipsoidal_height{false}; // Forbidden on VerticalCRS
  std::vector<std::string> component_crs_ids; // CompoundCRS (>= 2 independent Single CRS)
  std::string domain_of_validity;
};

// Table 6-25 Footnote 2: exactly ONE of the 5 union fields must be set
struct CrsParameterValue {
  std::string name;
  bool has_measure{false};
  double measure_value{0.0};
  std::string measure_unit;
  bool has_string_value{false};
  std::string string_value;
  bool has_integer_value{false};
  std::int64_t integer_value{0};
  bool has_boolean_value{false};
  bool boolean_value{false};
  bool has_value_file{false};
  std::string value_file;
};

struct CrsCoordinateOperation {
  std::string id;
  CrsIdentifier name;
  CrsOperationKind kind{CrsOperationKind::Conversion};
  std::string source_crs_id;
  std::string target_crs_id;
  std::string operation_version;   // Recommended for Transformation (missing => Warning)
  std::string domain_of_validity;  // Optional (missing => Warning)
  std::vector<CrsParameterValue> parameters;
  std::vector<std::string> sub_operation_ids; // ConcatenatedOperation: M [2..*]
};

struct CrsAuditIssue {
  std::string object_id;
  std::string code;
  CrsIssueSeverity severity{CrsIssueSeverity::Invalid};
  std::string detail;
};

struct CrsObjectSummary {
  std::string id;
  std::string category;  // "CRS" / "Datum" / "Operation"
  std::string kind_label;
  std::string detail;
  CrsVerdict status{CrsVerdict::Valid};
};

struct CrsAuditSpec {
  std::vector<CrsPrimeMeridian> prime_meridians;
  std::vector<CrsEllipsoid> ellipsoids;
  std::vector<CrsDatum> datums;
  std::vector<CrsCoordinateSystem> coordinate_systems;
  std::vector<CrsDefinition> crss;
  std::vector<CrsCoordinateOperation> operations;
};

struct CrsAuditReport {
  CrsVerdict verdict{CrsVerdict::Valid};
  std::size_t crs_count{0};
  std::size_t datum_count{0};
  std::size_t operation_count{0};
  std::size_t valid_object_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<CrsAuditIssue> issues;
  std::vector<CrsObjectSummary> summaries;
};

CrsAuditReport evaluate_crs_audit(const CrsAuditSpec& spec);

bool parse_crs_ini(std::string_view text,
                   CrsAuditSpec* out,
                   std::string* error = nullptr);
bool load_crs_spec(const std::filesystem::path& path,
                   CrsAuditSpec* out,
                   std::string* error = nullptr);

std::string format_crs_audit_text(const CrsAuditReport& report);

}  // namespace s100
