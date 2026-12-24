#include "s100/crs.hpp"

#include <cstdio>
#include <string>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      return 1;                                                                   \
    }                                                                             \
  } while (0)

namespace {

bool has_issue(const s100::CrsAuditReport& r, const char* code) {
  for (const auto& i : r.issues) {
    if (i.code == code) return true;
  }
  return false;
}

s100::CrsAuditSpec make_valid_spec() {
  s100::CrsAuditSpec s;
  s.prime_meridians.push_back({"pm_greenwich", {"8901", "EPSG", "", ""}, 0.0});
  s.ellipsoids.push_back({"ell_wgs84", {"7030", "EPSG", "", ""}, 6378137.0, false, 0.0, true, 298.257223563, false});
  s.ellipsoids.push_back({"ell_sphere", {"7048", "EPSG", "", ""}, 6371000.0, false, 0.0, false, 0.0, true});

  s.datums.push_back({"d_wgs84", {"6326", "EPSG", "", ""}, s100::CrsDatumKind::Geodetic, {"Navigation"}, "ell_wgs84", "pm_greenwich", "World"});
  s.datums.push_back({"d_lat", {"1027", "EPSG", "", ""}, s100::CrsDatumKind::Vertical, {"Hydrography"}, "", "", "World"});
  s.datums.push_back({"d_img", {"IMG-D", "IHO", "", ""}, s100::CrsDatumKind::Image, {"Imagery"}, "", "", "Local"});

  s100::CrsCoordinateSystem cs_ell{"cs_ell2d", {"6422", "EPSG", "", ""}, s100::CrsCsKind::Ellipsoidal, {
      {"ax_lat", {"Lat", "EPSG", "", ""}, "lat", "deg", s100::CrsAxisDirection::North, true, -90.0, true, 90.0, s100::CrsRangeMeaning::Exact},
      {"ax_lon", {"Lon", "EPSG", "", ""}, "lon", "deg", s100::CrsAxisDirection::East, true, -180.0, true, 180.0, s100::CrsRangeMeaning::WrapAround},
  }};
  s100::CrsCoordinateSystem cs_cart2{"cs_cart2d", {"4400", "EPSG", "", ""}, s100::CrsCsKind::Cartesian, {
      {"ax_e", {"E", "EPSG", "", ""}, "E", "m", s100::CrsAxisDirection::East},
      {"ax_n", {"N", "EPSG", "", ""}, "N", "m", s100::CrsAxisDirection::North},
  }};
  s100::CrsCoordinateSystem cs_vert{"cs_vert1d", {"6498", "EPSG", "", ""}, s100::CrsCsKind::Vertical, {
      {"ax_d", {"Depth", "EPSG", "", ""}, "D", "m", s100::CrsAxisDirection::Down},
  }};
  s100::CrsCoordinateSystem cs_aff{"cs_aff2d", {"AFF2", "IHO", "", ""}, s100::CrsCsKind::Affine, {
      {"ax_i", {"Row", "IHO", "", ""}, "i", "px", s100::CrsAxisDirection::DisplayDown},
      {"ax_j", {"Col", "IHO", "", ""}, "j", "px", s100::CrsAxisDirection::DisplayRight},
  }};
  s.coordinate_systems = {cs_ell, cs_cart2, cs_vert, cs_aff};

  s.crss.push_back({"crs_wgs84", {"4326", "EPSG", "", ""}, s100::CrsKind::Geodetic, "cs_ell2d", "d_wgs84", "", "", false, {}, "World"});
  s.crss.push_back({"crs_utm32", {"32632", "EPSG", "", ""}, s100::CrsKind::Projected, "cs_cart2d", "", "crs_wgs84", "op_utm", false, {}, "UTM32N"});
  s.crss.push_back({"crs_lat", {"5861", "EPSG", "", ""}, s100::CrsKind::Vertical, "cs_vert1d", "d_lat", "", "", false, {}, "World"});
  s.crss.push_back({"crs_img", {"IMG-1", "IHO", "", ""}, s100::CrsKind::Image, "cs_aff2d", "d_img", "", "", false, {}, "Local"});
  s.crss.push_back({"crs_comp", {"COMP-1", "IHO", "", ""}, s100::CrsKind::Compound, "", "", "", "", false, {"crs_wgs84", "crs_lat"}, "World"});

  s100::CrsCoordinateOperation op_utm;
  op_utm.id = "op_utm";
  op_utm.name = {"16032", "EPSG", "", ""};
  op_utm.kind = s100::CrsOperationKind::Conversion;
  op_utm.source_crs_id = "crs_wgs84";
  op_utm.target_crs_id = "crs_utm32";
  op_utm.domain_of_validity = "UTM32N";
  s100::CrsParameterValue p_scale;
  p_scale.name = "ScaleFactor";
  p_scale.has_measure = true;
  p_scale.measure_value = 0.9996;
  p_scale.measure_unit = "unity";
  op_utm.parameters.push_back(p_scale);

  s100::CrsCoordinateOperation op_tr;
  op_tr.id = "op_tr";
  op_tr.name = {"TR-1", "IHO", "", ""};
  op_tr.kind = s100::CrsOperationKind::Transformation;
  op_tr.source_crs_id = "crs_utm32";
  op_tr.target_crs_id = "crs_wgs84";
  op_tr.operation_version = "2026.1";
  op_tr.domain_of_validity = "World";

  s100::CrsCoordinateOperation op_cat;
  op_cat.id = "op_cat";
  op_cat.name = {"CAT-1", "IHO", "", ""};
  op_cat.kind = s100::CrsOperationKind::Concatenated;
  op_cat.source_crs_id = "crs_wgs84";
  op_cat.target_crs_id = "crs_wgs84";
  op_cat.domain_of_validity = "World";
  op_cat.sub_operation_ids = {"op_utm", "op_tr"};

  s.operations = {op_utm, op_tr, op_cat};
  return s;
}

}  // namespace

int main() {
  // 1. Clean VALID baseline (4 Single CRS kinds + CompoundCRS + ConcatenatedOperation)
  {
    const auto spec = make_valid_spec();
    const auto r = s100::evaluate_crs_audit(spec);
    CHECK(r.verdict == s100::CrsVerdict::Valid);
    CHECK(r.crs_count == 5);
    CHECK(r.datum_count == 3);
    CHECK(r.operation_count == 3);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count == 0);
    CHECK(r.valid_object_count == 11);
    const std::string txt = s100::format_crs_audit_text(r);
    CHECK(txt.find("verdict=VALID") != std::string::npos);
    CHECK(txt.find("ConcatenatedOp") != std::string::npos);
  }

  // 2. Warning verdict (missing operationVersion & domainOfValidity)
  {
    auto spec = make_valid_spec();
    spec.datums[0].domain_of_validity.clear();
    spec.operations[1].operation_version.clear();
    const auto r = s100::evaluate_crs_audit(spec);
    CHECK(r.verdict == s100::CrsVerdict::Warning);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count == 2);
    CHECK(has_issue(r, "MissingDomainOfValidity"));
    CHECK(has_issue(r, "MissingOperationVersion"));
  }

  // 3. Ellipsoid secondParameter mutual exclusion, PrimeMeridian range, VerticalCRS ellipsoidal height,
  //    CompoundCRS dependence, ConcatenatedOperation broken chain, ParameterValue union
  {
    auto spec = make_valid_spec();
    spec.prime_meridians[0].greenwich_longitude = 185.0;
    spec.ellipsoids[0].has_semi_minor_axis = true;  // both b and invF set!
    spec.ellipsoids[0].semi_minor_axis = 6356752.314;
    spec.crss[2].is_ellipsoidal_height = true;      // forbidden on VerticalCRS!
    spec.crss[4].component_crs_ids = {"crs_wgs84", "crs_utm32"};  // two horizontal CRSs!
    spec.operations[2].sub_operation_ids = {"op_tr", "op_tr"};    // broken chain!
    spec.operations[0].parameters[0].has_string_value = true;     // two union fields!
    spec.operations[0].parameters[0].string_value = "conflict";

    const auto r = s100::evaluate_crs_audit(spec);
    CHECK(r.verdict == s100::CrsVerdict::Invalid);
    CHECK(has_issue(r, "InvalidPrimeMeridian"));
    CHECK(has_issue(r, "InvalidEllipsoidSecondParameter"));
    CHECK(has_issue(r, "EllipsoidalHeightInVerticalCrs"));
    CHECK(has_issue(r, "DependentCompoundComponents"));
    CHECK(has_issue(r, "BrokenOperationChain"));
    CHECK(has_issue(r, "InvalidParameterValueUnion"));
  }

  // 4. CompoundCRS with 3D Geodetic + Vertical -> DependentCompoundComponents
  {
    auto spec = make_valid_spec();
    spec.coordinate_systems[0].axes.push_back(
        {"ax_h", {"h", "EPSG", "", ""}, "h", "m", s100::CrsAxisDirection::Up});
    const auto r = s100::evaluate_crs_audit(spec);
    CHECK(r.verdict == s100::CrsVerdict::Invalid);
    CHECK(has_issue(r, "DependentCompoundComponents"));
  }

  // 5. INI valid & invalid paths
  {
    const std::string ini = R"(
[prime_meridian.pm0]
code = 8901
greenwich_longitude = 0.0

[ellipsoid.wgs84]
code = 7030
semi_major_axis = 6378137.0
inverse_flattening = 298.257223563

[datum.d_wgs84]
code = 6326
kind = Geodetic
scopes = Navigation
ellipsoid_id = wgs84
prime_meridian_id = pm0
domain_of_validity = World

[cs.ell2d]
code = 6422
kind = Ellipsoidal

[axis.lat]
cs = ell2d
code = Lat
abbrev = lat
unit = deg
direction = North
min_value = -90
max_value = 90
range_meaning = Exact

[axis.lon]
cs = ell2d
code = Lon
abbrev = lon
unit = deg
direction = East
min_value = -180
max_value = 180
range_meaning = WrapAround

[crs.crs_wgs84]
code = 4326
kind = Geodetic
cs_id = ell2d
datum_id = d_wgs84
domain_of_validity = World
)";
    s100::CrsAuditSpec spec;
    std::string err;
    CHECK(s100::parse_crs_ini(ini, &spec, &err));
    const auto r = s100::evaluate_crs_audit(spec);
    CHECK(r.verdict == s100::CrsVerdict::Valid);

    CHECK(!s100::parse_crs_ini("[bogus.x]\na=1\n", &spec, &err));
    CHECK(!s100::parse_crs_ini("[crs.c1]\nkind=Alien\n", &spec, &err));
    CHECK(!s100::load_crs_spec("/nonexistent/crs_spec.ini", &spec, &err));
  }

  std::printf("s100_crs: ALL CHECKS PASSED\n");
  return 0;
}
