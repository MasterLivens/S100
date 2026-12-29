#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace s100 {

inline constexpr double kMaxGeodesicRadiusMeters = 20003931.46; // WGS84 conservative antipodal upper bound

enum class SpIssueSeverity : std::uint8_t {
  Invalid = 1,
  Warning = 2
};

enum class SpVerdict : std::uint8_t {
  Valid = 1,
  Warning = 2,
  Invalid = 3
};

enum class SpProfileLevel : std::uint8_t {
  None = 0,
  Level1 = 1,
  Level2a = 2,
  Level2b = 3,
  Level3a = 4,
  Level3b = 5
};

enum class SpCurveInterpolation : std::uint8_t {
  None = 0,
  Linear = 1,
  Geodesic = 2,
  CircularArc3Points = 3,
  Loxodromic = 4,
  Elliptical = 5,
  Conic = 6,
  CircularArcCenterPointWithRadius = 7,
  PolynomialSpline = 8,
  BezierSpline = 9,
  BSpline = 10,
  BlendedParabolic = 11
};

enum class SpCurveKind : std::uint8_t {
  CurveSegment = 1,
  ArcByCenterPoint = 2,
  CircleByCenterPoint = 3,
  SplineCurve = 4,
  PolynomialSpline = 5
};

struct SpDirectPosition {
  double x{0.0};
  double y{0.0};
  bool has_z{false};
  double z{0.0};
  bool has_weight{false};
  double weight{1.0};
  std::string per_point_crs; // Must be empty (CRS belongs at dataset/aggregate level)
};

struct SpKnot {
  double value{0.0};
  int multiplicity{1};
};

struct SpPoint {
  std::string id;
  SpDirectPosition position;
  std::string per_primitive_crs; // Must be empty
};

struct SpMultiPoint {
  std::string id;
  std::vector<SpDirectPosition> positions; // >= 1, 2D or 2.5D points only
  std::string per_primitive_crs;           // Must be empty
};

struct SpCurve {
  std::string id;
  SpCurveKind kind{SpCurveKind::CurveSegment};
  SpCurveInterpolation interpolation{SpCurveInterpolation::Linear};
  std::string start_point_id; // Level 2a+: must reference SpPoint
  std::string end_point_id;   // Level 2a+: must reference SpPoint
  bool uses_point_ref{false}; // §7-4.1.3: GM_PointRef is forbidden
  std::string per_primitive_crs;
  std::vector<SpDirectPosition> control_points;
  // S100_ArcByCenterPoint / S100_CircleByCenterPoint:
  bool has_radius{false};
  double radius_m{0.0};
  bool has_start_angle{false};
  double start_angle_deg{0.0};
  bool has_angular_distance{false};
  double angular_distance_deg{360.0};
  // S100_GM_SplineCurve / S100_GM_PolynomialSpline:
  int degree{0};
  bool is_rational{false};
  bool has_num_derivatives_interior{false};
  int num_derivatives_interior{0};
  std::vector<SpKnot> knots;
  // §7-4.2.22.1 accuracy advisory:
  bool accuracy_critical{false};
};

struct SpOrientedCurveRef {
  std::string curve_id;
  int orientation{+1}; // +1 forward, -1 reverse
};

struct SpCompositeCurve {
  std::string id;
  std::vector<SpOrientedCurveRef> components;
};

struct SpRing {
  std::vector<SpDirectPosition> vertices; // Closed ring: vertices.front() == vertices.back(), >= 4 points
  int orientation{+1};                    // +1 clockwise (exterior), -1 counter-clockwise (interior)
  std::vector<std::string> curve_ids;     // Optional curve references
};

struct SpPolygon {
  std::string id;
  bool is_abstract_surface{false}; // Part 7 forbids instantiating abstract GM_Surface directly
  SpRing exterior;
  std::vector<SpRing> interiors;
  std::string per_primitive_crs;
};

struct SpCoverageExtent {
  bool present{false};
  double min_x{0.0};
  double min_y{0.0};
  double max_x{0.0};
  double max_y{0.0};
};

struct SpatialSchemaSpec {
  std::string dataset_id;
  std::string crs_id; // Dataset/aggregate-level SC_CRS identifier
  SpProfileLevel declared_level{SpProfileLevel::Level3a};
  double tolerance{1e-9};
  SpCoverageExtent extent;
  std::vector<SpPoint> points;
  std::vector<SpMultiPoint> multipoints;
  std::vector<SpCurve> curves;
  std::vector<SpCompositeCurve> composite_curves;
  std::vector<SpPolygon> polygons;
};

struct SpDiagnostic {
  std::string code; // InvalidDirectPosition, PerPrimitiveCrsForbidden, PointRefForbidden,
                    // AbstractSurfaceForbidden, DuplicatePrimitiveId,
                    // InvalidCurveControlPoints, InvalidArcCircleInterpolation,
                    // InvalidArcCircleParameters, InvalidSplineParameters,
                    // SplineAccuracyWarning, DiscontinuousCompositeCurve,
                    // SurfaceNotAllowedAtLevel, MissingCurveEndpointRef,
                    // CurveSelfIntersection, RingNotClosedOrSimple, InvalidRingOrientation,
                    // InvalidInteriorRingTopology, CurveIntersectionWithoutSharedPoint,
                    // DuplicateGeometry, OverlappingSurfaces, NonExhaustiveSurfaceCover,
                    // ProfileLevelNotMet
  SpIssueSeverity severity{SpIssueSeverity::Invalid};
  std::string clause;  // e.g. "7-4.1.3", "7-4.2.20", "7-4.3.2"
  std::string subject;
  std::string detail;
};

struct SpatialSchemaReport {
  SpVerdict verdict{SpVerdict::Valid};
  std::string dataset_id;
  std::string crs_id;
  SpProfileLevel declared_level{SpProfileLevel::Level3a};
  SpProfileLevel achieved_level{SpProfileLevel::None};
  bool meets_level1{false};
  bool meets_level2a{false};
  bool meets_level2b{false};
  bool meets_level3a{false};
  bool meets_level3b{false};
  std::size_t point_count{0};
  std::size_t multipoint_count{0};
  std::size_t curve_count{0};
  std::size_t composite_curve_count{0};
  std::size_t polygon_count{0};
  std::size_t invalid_issue_count{0};
  std::size_t warning_issue_count{0};
  std::vector<SpDiagnostic> diagnostics;
};

std::string_view spatial_profile_level_name(SpProfileLevel level);
std::string_view curve_interpolation_name(SpCurveInterpolation interp);

SpatialSchemaReport evaluate_spatial_schema(const SpatialSchemaSpec& spec);

bool parse_spatial_schema_ini(std::string_view text,
                              SpatialSchemaSpec* out,
                              std::string* error = nullptr);
bool load_spatial_schema_file(const std::filesystem::path& path,
                              SpatialSchemaSpec* out,
                              std::string* error = nullptr);

std::string format_spatial_schema_text(const SpatialSchemaReport& report);

} // namespace s100
