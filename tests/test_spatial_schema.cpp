#include "s100/spatial_schema.hpp"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      std::exit(1);                                                               \
    }                                                                             \
  } while (0)

namespace {

bool has_diag(const s100::SpatialSchemaReport& r, const std::string& code) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code) return true;
  }
  return false;
}

} // namespace

int main() {
  // 1) Valid Level 3b mutually exclusive & exhaustive cover + 2.5D multipoint + cubic spline + circle + composite curve via INI
  {
    const std::string ini = R"INI(
[schema]
dataset_id = S101_PART7_L3B
crs_id = EPSG:4326
declared_level = level3b
tolerance = 1e-9

[extent]
min_x = 0.0
min_y = 0.0
max_x = 10.0
max_y = 10.0

[point.P0]
pos = 0.0, 0.0

[point.P1]
pos = 5.0, 0.0

[point.P2]
pos = 5.0, 10.0

[multipoint.MP1]
positions = 1.0, 1.0, 12.5; 2.0, 2.0, 15.0

[curve.C1]
kind = curve_segment
interpolation = linear
start_point_id = P0
end_point_id = P1
control_points = 0.0, 0.0; 5.0, 0.0

[curve.C2]
kind = polynomial_spline
interpolation = polynomialSpline
start_point_id = P1
end_point_id = P2
degree = 3
knots = 0.0:4; 1.0:4
control_points = 5.0, 0.0; 5.0, 3.0; 5.0, 7.0; 5.0, 10.0

[curve.C_CIRC]
kind = circle_by_center_point
interpolation = circularArcCenterPointWithRadius
control_points = 2.0, 2.0
radius_m = 500.0

[composite_curve.CC1]
components = +C1, +C2

[surface.POLY_W]
exterior = 0.0, 0.0; 0.0, 10.0; 5.0, 10.0; 5.0, 0.0; 0.0, 0.0

[surface.POLY_E]
exterior = 5.0, 0.0; 5.0, 10.0; 10.0, 10.0; 10.0, 0.0; 5.0, 0.0
)INI";

    s100::SpatialSchemaSpec spec;
    std::string err;
    CHECK(s100::parse_spatial_schema_ini(ini, &spec, &err));
    const auto r = s100::evaluate_spatial_schema(spec);
    CHECK(r.verdict == s100::SpVerdict::Valid);
    CHECK(r.achieved_level == s100::SpProfileLevel::Level3b);
    CHECK(r.meets_level3a);
    CHECK(r.meets_level3b);
    CHECK(!r.meets_level1); // surfaces present
    CHECK(r.point_count == 3);
    CHECK(r.multipoint_count == 1);
    CHECK(r.curve_count == 3);
    CHECK(r.composite_curve_count == 1);
    CHECK(r.polygon_count == 2);

    const std::string t1 = s100::format_spatial_schema_text(r);
    const std::string t2 = s100::format_spatial_schema_text(r);
    CHECK(t1 == t2);
    CHECK(t1.find("Verdict: VALID") != std::string::npos);
    CHECK(t1.find("AchievedLevel: Level 3b") != std::string::npos);
  }

  // 2) Level 3a polygon with hole touching exterior at SINGLE point (ALLOWED) vs 2-point touch (REJECTED)
  {
    s100::SpatialSchemaSpec spec;
    spec.dataset_id = "HOLE_TANGENT";
    spec.declared_level = s100::SpProfileLevel::Level3a;
    s100::SpPolygon poly;
    poly.id = "P_TANGENT";
    // Exterior CW: (0,0)->(0,10)->(10,10)->(10,0)->(0,0)
    poly.exterior.orientation = +1;
    poly.exterior.vertices = {{0, 0}, {0, 10}, {10, 10}, {10, 0}, {0, 0}};
    // Interior CCW touching exterior at single point (5,0): (5,0)->(7,3)->(3,3)->(5,0)
    s100::SpRing hole;
    hole.orientation = -1;
    hole.vertices = {{5, 0}, {7, 3}, {3, 3}, {5, 0}};
    poly.interiors.push_back(hole);
    spec.polygons.push_back(poly);

    const auto r_ok = s100::evaluate_spatial_schema(spec);
    CHECK(r_ok.verdict == s100::SpVerdict::Valid);
    CHECK(r_ok.meets_level3a);

    // Now make hole touch exterior at TWO points: (5,0) and (5,10)
    spec.polygons[0].interiors[0].vertices = {{5, 0}, {7, 5}, {5, 10}, {3, 5}, {5, 0}};
    const auto r_bad = s100::evaluate_spatial_schema(spec);
    CHECK(r_bad.verdict == s100::SpVerdict::Invalid);
    CHECK(has_diag(r_bad, "InvalidInteriorRingTopology"));
  }

  // 3) Spline accuracy_critical => Warning, plus Arc/Circle & Spline parameter violations
  {
    s100::SpatialSchemaSpec spec;
    spec.dataset_id = "SPLINE_WARN";
    spec.declared_level = s100::SpProfileLevel::Level1;
    s100::SpCurve c;
    c.id = "SP1";
    c.kind = s100::SpCurveKind::SplineCurve;
    c.interpolation = s100::SpCurveInterpolation::BSpline;
    c.degree = 3;
    c.is_rational = true;
    c.knots = {{0.0, 4}, {1.0, 4}};
    c.control_points = {
        {0, 0, false, 0, true, 1.0, ""},
        {1, 1, false, 0, true, 1.0, ""},
        {2, 1, false, 0, true, 1.0, ""},
        {3, 0, false, 0, true, 1.0, ""}};
    c.accuracy_critical = true;
    spec.curves.push_back(c);

    const auto r_warn = s100::evaluate_spatial_schema(spec);
    CHECK(r_warn.verdict == s100::SpVerdict::Warning);
    CHECK(r_warn.meets_level1);
    CHECK(has_diag(r_warn, "SplineAccuracyWarning"));

    // Break spline: non-monotonic knots, bad rational weight, cubic 3N+1 violation, bad arc radius & interp mismatch
    s100::SpCurve bad_sp;
    bad_sp.id = "SP_BAD";
    bad_sp.kind = s100::SpCurveKind::PolynomialSpline;
    bad_sp.interpolation = s100::SpCurveInterpolation::PolynomialSpline;
    bad_sp.degree = 3;
    bad_sp.is_rational = true;
    bad_sp.knots = {{1.0, 1}, {0.5, 1}}; // non-monotonic
    bad_sp.control_points = {{0, 0}, {1, 1}, {2, 0}}; // 3 != 3N+1, missing weights
    spec.curves.push_back(bad_sp);

    s100::SpCurve bad_arc;
    bad_arc.id = "ARC_BAD";
    bad_arc.kind = s100::SpCurveKind::ArcByCenterPoint;
    bad_arc.interpolation = s100::SpCurveInterpolation::CircularArcCenterPointWithRadius;
    bad_arc.control_points = {{0, 0}};
    bad_arc.has_radius = true;
    bad_arc.radius_m = s100::kMaxGeodesicRadiusMeters + 10.0;
    spec.curves.push_back(bad_arc);

    s100::SpCurve bad_interp;
    bad_interp.id = "INTERP_BAD";
    bad_interp.kind = s100::SpCurveKind::CurveSegment;
    bad_interp.interpolation = s100::SpCurveInterpolation::CircularArcCenterPointWithRadius;
    bad_interp.control_points = {{0, 0}, {1, 1}};
    spec.curves.push_back(bad_interp);

    s100::SpCurve bad_cp;
    bad_cp.id = "CP_BAD";
    bad_cp.kind = s100::SpCurveKind::CurveSegment;
    bad_cp.interpolation = s100::SpCurveInterpolation::CircularArc3Points;
    bad_cp.control_points = {{0, 0}, {1, 1}}; // even/too few
    spec.curves.push_back(bad_cp);

    const auto r_bad = s100::evaluate_spatial_schema(spec);
    CHECK(r_bad.verdict == s100::SpVerdict::Invalid);
    CHECK(has_diag(r_bad, "InvalidSplineParameters"));
    CHECK(has_diag(r_bad, "InvalidArcCircleParameters"));
    CHECK(has_diag(r_bad, "InvalidArcCircleInterpolation"));
    CHECK(has_diag(r_bad, "InvalidCurveControlPoints"));
  }

  // 4) PointRefForbidden, PerPrimitiveCrsForbidden, AbstractSurfaceForbidden, DiscontinuousCompositeCurve, SurfaceNotAllowedAtLevel
  {
    s100::SpatialSchemaSpec spec;
    spec.declared_level = s100::SpProfileLevel::Level1;
    s100::SpPoint p1{"P1", {0, 0}, "EPSG:4326"};
    s100::SpPoint p2{"P1", {std::numeric_limits<double>::quiet_NaN(), 0}, ""};
    spec.points = {p1, p2};

    s100::SpCurve c1;
    c1.id = "C1";
    c1.uses_point_ref = true;
    c1.control_points = {{0, 0}, {1, 0}};
    s100::SpCurve c2;
    c2.id = "C2";
    c2.control_points = {{5, 0}, {6, 0}};
    spec.curves = {c1, c2};

    s100::SpCompositeCurve cc;
    cc.id = "CC_GAP";
    cc.components = {{"C1", +1}, {"C2", +1}};
    spec.composite_curves.push_back(cc);

    s100::SpPolygon abs_poly;
    abs_poly.id = "ABS";
    abs_poly.is_abstract_surface = true;
    abs_poly.exterior.vertices = {{0, 0}, {0, 2}, {2, 2}, {2, 0}, {0, 0}};
    spec.polygons.push_back(abs_poly);

    const auto r = s100::evaluate_spatial_schema(spec);
    CHECK(r.verdict == s100::SpVerdict::Invalid);
    CHECK(has_diag(r, "PerPrimitiveCrsForbidden"));
    CHECK(has_diag(r, "DuplicatePrimitiveId"));
    CHECK(has_diag(r, "InvalidDirectPosition"));
    CHECK(has_diag(r, "PointRefForbidden"));
    CHECK(has_diag(r, "DiscontinuousCompositeCurve"));
    CHECK(has_diag(r, "AbstractSurfaceForbidden"));
    CHECK(has_diag(r, "SurfaceNotAllowedAtLevel"));
  }

  // 5) Level 2a/2b/3b topology failures: self-intersection, missing endpoints, crossing without shared point,
  //    duplicate geometry, overlapping surfaces, non-exhaustive cover, wrong orientation
  {
    s100::SpatialSchemaSpec spec;
    spec.declared_level = s100::SpProfileLevel::Level3b;
    spec.extent = {true, 0, 0, 10, 10};
    spec.points = {{"A", {0, 0}, ""}, {"B", {0, 0}, ""}}; // DuplicateGeometry

    s100::SpCurve self_x;
    self_x.id = "CX";
    self_x.control_points = {{0, 0}, {4, 4}, {4, 0}, {0, 4}}; // Self-intersection + missing endpoints
    s100::SpCurve cross1;
    cross1.id = "CR1";
    cross1.start_point_id = "A";
    cross1.end_point_id = "A";
    cross1.control_points = {{0, 5}, {10, 5}};
    s100::SpCurve cross2;
    cross2.id = "CR2";
    cross2.control_points = {{5, 0}, {5, 10}}; // Crosses CR1 without shared point
    spec.curves = {self_x, cross1, cross2};

    s100::SpPolygon ov1;
    ov1.id = "OV1";
    ov1.exterior.orientation = +1;
    ov1.exterior.vertices = {{0, 0}, {0, 6}, {6, 6}, {6, 0}, {0, 0}};
    s100::SpPolygon ov2;
    ov2.id = "OV2";
    ov2.exterior.orientation = +1;
    ov2.exterior.vertices = {{4, 0}, {10, 0}, {10, 6}, {4, 6}, {4, 0}}; // CCW exterior + overlaps OV1 + gap y in [6,10]
    spec.polygons = {ov1, ov2};

    const auto r = s100::evaluate_spatial_schema(spec);
    CHECK(r.verdict == s100::SpVerdict::Invalid);
    CHECK(has_diag(r, "MissingCurveEndpointRef"));
    CHECK(has_diag(r, "CurveSelfIntersection"));
    CHECK(has_diag(r, "CurveIntersectionWithoutSharedPoint"));
    CHECK(has_diag(r, "DuplicateGeometry"));
    CHECK(has_diag(r, "InvalidRingOrientation"));
    CHECK(has_diag(r, "OverlappingSurfaces"));
    CHECK(has_diag(r, "NonExhaustiveSurfaceCover"));
    CHECK(has_diag(r, "ProfileLevelNotMet"));
  }

  // 6) Invalid INI & missing file
  {
    s100::SpatialSchemaSpec spec;
    std::string err;
    CHECK(!s100::parse_spatial_schema_ini("[unknown]\na=1\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::parse_spatial_schema_ini("[schema]\ndeclared_level=level9\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::load_spatial_schema_file("/nonexistent/part7.ini", &spec, &err));
    CHECK(!err.empty());
  }

  std::printf("s100_spatial_schema: ALL CHECKS PASSED\n");
  return 0;
}
