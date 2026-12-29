#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

enum class IgdIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class IgdVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class IgdMemberKind : std::uint8_t {
  PointSet = 1,
  PointCoverage = 2,
  TinCoverage = 3,
  GridCoverage = 4
};

enum class IgdGridKind : std::uint8_t {
  RegularGrid = 1,
  VariableCellQuadTree = 2,
  GeoreferenceableGrid = 3
};

enum class IgdSpatialRefKind : std::uint8_t {
  Georectified = 1,
  Georeferenced = 2,
  Georeferenceable = 3
};

// Table 8-11 CV_CommonPointRule (Start & End prohibited in S-100 Ed. 5.2.0)
enum class IgdCommonPointRule : std::uint8_t {
  Unspecified = 0,
  Average = 1,
  Low = 2,
  High = 3,
  All = 4,
  Start = 5, // Prohibited
  End = 6    // Prohibited
};

// Table 8-12 CV_SequenceType (Only Linear and Morton allowed on S100_IF_Grid)
enum class IgdSequenceType : std::uint8_t {
  Unspecified = 0,
  Linear = 1,
  Boustrophedonic = 2,
  CantorDiagonal = 3,
  Spiral = 4,
  Morton = 5,
  Hilbert = 6
};

// Table 8-13 S100_CV_InterpolationMethod (Linear, Quadratic, Cubic, LostArea prohibited)
enum class IgdInterpolationMethod : std::uint8_t {
  Unspecified = 0,
  NearestNeighbor = 1,
  Linear = 2,      // Prohibited
  Quadratic = 3,   // Prohibited
  Cubic = 4,       // Prohibited
  Bilinear = 5,
  Biquadratic = 6,
  Bicubic = 7,
  LostArea = 8,    // Prohibited
  Barycentric = 9,
  Discrete = 10
};

enum class IgdTilingSchemeKind : std::uint8_t {
  SimpleGrid = 1,
  VariableDensitySimpleGrid = 2,
  VariableTileSize = 3,
  PolygonalTiles = 4
};

enum class IgdFeatureOrientedMode : std::uint8_t {
  None = 0,
  SingleFeatureCode = 1,
  CompositeMultiFeature = 2
};

struct IgdRangeField {
  std::string name;
  std::string data_type;
};

struct IgdPoint3D {
  double x{0.0};
  double y{0.0};
  double z{0.0};
};

struct IgdPointValuePair {
  IgdPoint3D point;
  std::vector<std::string> values; // Must match range_type.size()
};

struct IgdTinTriangle {
  std::size_t v0{0};
  std::size_t v1{0};
  std::size_t v2{0};
};

struct IgdPointSet {
  std::string id;
  std::string crs_id; // Optional override; must match collection CRS if non-empty
  std::vector<IgdPoint3D> points; // >= 1
};

struct IgdPointCoverage {
  std::string id;
  std::vector<IgdRangeField> range_type; // >= 1
  IgdCommonPointRule common_point_rule{IgdCommonPointRule::Average};
  IgdInterpolationMethod interpolation{IgdInterpolationMethod::Discrete};
  std::string domain_extent; // Optional (0..1)
  std::vector<IgdPointValuePair> pairs; // >= 1
  IgdFeatureOrientedMode feature_oriented_mode{IgdFeatureOrientedMode::None};
  std::string feature_code_attribute;
};

struct IgdTinCoverage {
  std::string id;
  std::vector<IgdRangeField> range_type; // >= 1
  IgdCommonPointRule common_point_rule{IgdCommonPointRule::Average};
  IgdInterpolationMethod interpolation{IgdInterpolationMethod::Barycentric};
  std::vector<IgdPoint3D> vertices; // >= 3
  std::vector<IgdTinTriangle> triangles; // >= 1; distinct valid vertex indices
};

struct IgdGridCoverage {
  std::string id;
  IgdGridKind grid_kind{IgdGridKind::RegularGrid};
  IgdSpatialRefKind spatial_ref_kind{IgdSpatialRefKind::Georectified};
  int dimension{2}; // >= 2 (2D / 3D)
  std::vector<std::string> axis_names;    // size == dimension
  std::vector<std::int64_t> extent_low;   // size == dimension
  std::vector<std::int64_t> extent_high;  // size == dimension, low[d] <= high[d]
  IgdSequenceType sequencing_rule{IgdSequenceType::Linear};
  std::vector<std::string> scan_direction; // e.g. "+x", "+y" (size == dimension when provided)
  std::vector<std::int64_t> start_sequence; // size == dimension when provided
  std::vector<IgdRangeField> range_type;   // >= 1
  IgdCommonPointRule common_point_rule{IgdCommonPointRule::Average};
  IgdInterpolationMethod interpolation{IgdInterpolationMethod::Bilinear};
  std::string interpolation_parameters;    // Applicable only to Biquadratic / Bicubic
  bool has_missing_values{false};
  std::string fill_value;                  // Required when has_missing_values == true on RegularGrid
  // Georectified affine transform:
  std::vector<double> origin;              // size == dimension when Georectified
  std::vector<std::vector<double>> offset_vectors; // size == dimension, each size == dimension, non-zero
  // Variable cell quad tree flags:
  bool has_cell_index_field{false};
  bool has_aggregation_level_field{false};
  IgdFeatureOrientedMode feature_oriented_mode{IgdFeatureOrientedMode::None};
  std::string feature_code_attribute;
};

struct IgdTile {
  std::string tile_id; // Required, unique within collection
  std::string size_desc;
  std::string position_desc;
  std::string density_desc;
};

struct IgdTilingScheme {
  std::string scheme_id;
  IgdTilingSchemeKind kind{IgdTilingSchemeKind::SimpleGrid};
  std::vector<IgdTile> tiles;
};

struct IgdCollectionMetadata {
  std::string collection_id;
  std::string identification_metadata; // Required (1)
  std::string content_metadata;        // Required (1)
  std::string crs_id;                  // Required (1)
  std::string structural_metadata;     // Optional (0..1)
  std::string acquisition_metadata;    // Optional (0..1)
  std::string quality_metadata;        // Optional (0..1)
};

struct ImageryGriddedDataSpec {
  IgdCollectionMetadata metadata;
  std::vector<IgdPointSet> point_sets;
  std::vector<IgdPointCoverage> point_coverages;
  std::vector<IgdTinCoverage> tin_coverages;
  std::vector<IgdGridCoverage> grid_coverages;
  std::vector<IgdTilingScheme> tiling_schemes; // At most 1 allowed (§8-6)
};

struct IgdDiagnostic {
  std::string code; // MissingCollectionMetadata, EmptyCollection, DuplicateMemberId,
                    // InvalidPointSet, InvalidRangeType, ProhibitedCommonPointRule,
                    // ProhibitedInterpolationMethod, ProhibitedSequenceType,
                    // IncompatibleInterpolationForCoverage, InvalidTinGeometry,
                    // InvalidGridExtent, InvalidQuadTreeGrid, InvalidStartSequence,
                    // IncompatibleStartSequence, UnexpectedInterpolationParameters,
                    // MissingFillValue, InvalidGeorectifiedTransform,
                    // MultipleTilingSchemes, InvalidTileDefinition, DuplicateTileId,
                    // InvalidFeatureOrientedImage
  IgdIssueSeverity severity{IgdIssueSeverity::Invalid};
  std::string clause;  // e.g. "8-5.3", "8-6", "8-7.4", "8-7.7.1", "8-8.1", "8-A-6"
  std::string subject;
  std::string detail;
};

struct IgdAppendix8ACheck {
  std::string id;     // "8-A-1" .. "8-A-8"
  std::string title;
  std::string status; // "Pass" | "Fail" | "NotApplicable"
};

struct ImageryGriddedDataReport {
  IgdVerdict verdict{IgdVerdict::Valid};
  std::string collection_id;
  std::string crs_id;
  std::size_t point_set_count{0};
  std::size_t point_coverage_count{0};
  std::size_t tin_coverage_count{0};
  std::size_t grid_coverage_count{0};
  std::size_t tiling_scheme_count{0};
  std::size_t tile_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<IgdAppendix8ACheck> appendix_8a_summary;
  std::vector<IgdDiagnostic> diagnostics;
};

bool interpolate_tin_barycentric(double i, double j, double k,
                                 double v1, double v2, double v3,
                                 double* out_value);

bool compute_georectified_position(const IgdGridCoverage& grid,
                                   const std::vector<double>& grid_coords,
                                   std::vector<double>* out_crs_coords);

ImageryGriddedDataReport evaluate_imagery_gridded_data(const ImageryGriddedDataSpec& spec);

bool parse_imagery_gridded_data_ini(std::string_view text,
                                    ImageryGriddedDataSpec* out,
                                    std::string* error = nullptr);
bool load_imagery_gridded_data_file(const std::filesystem::path& path,
                                    ImageryGriddedDataSpec* out,
                                    std::string* error = nullptr);

std::string format_imagery_gridded_data_text(const ImageryGriddedDataReport& report);

} // namespace s100
