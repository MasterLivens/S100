#include "s100/imagery_gridded_data.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__,     \
                   #cond);                                                        \
      std::exit(1);                                                               \
    }                                                                             \
  } while (0)

namespace {

bool has_diag(const s100::ImageryGriddedDataReport& r, const std::string& code) {
  for (const auto& d : r.diagnostics) {
    if (d.code == code) return true;
  }
  return false;
}

} // namespace

int main() {
  // 1) Barycentric TIN interpolation & Georectified affine position math
  {
    double val = 0.0;
    CHECK(s100::interpolate_tin_barycentric(0.25, 0.50, 0.25, 10.0, 20.0, 30.0, &val));
    CHECK(std::fabs(val - 20.0) < 1e-9);
    CHECK(!s100::interpolate_tin_barycentric(-0.1, 0.6, 0.5, 10.0, 20.0, 30.0, &val));
    CHECK(!s100::interpolate_tin_barycentric(0.5, 0.5, 0.5, 10.0, 20.0, 30.0, &val));

    s100::IgdGridCoverage g;
    g.dimension = 2;
    g.origin = {103.0, 1.0};
    g.offset_vectors = {{0.01, 0.0}, {0.0, 0.02}};
    std::vector<double> pos;
    CHECK(s100::compute_georectified_position(g, {10.0, 5.0}, &pos));
    CHECK(pos.size() == 2);
    CHECK(std::fabs(pos[0] - 103.10) < 1e-9);
    CHECK(std::fabs(pos[1] - 1.10) < 1e-9);
  }

  // 2) Valid full Part 8 INI covering PointSet, PointCoverage, TINCoverage, RegularGrid, QuadTreeGrid, TilingScheme, FeatureOriented
  {
    const std::string ini = R"INI(
[collection]
collection_id = S102_PART8_DEMO
identification_metadata = MD_ID_001
content_metadata = MD_CONTENT_001
crs_id = EPSG:4326
structural_metadata = MD_STRUCT_001

[point_set.PS1]
crs_id = EPSG:4326
points = 103.8, 1.2, 12.0; 103.9, 1.3, 15.5

[point_coverage.PC1]
range_type = depth:real; featureCode:text
common_point_rule = average
interpolation = discrete
pairs = 103.8, 1.2, 0.0 | 14.2, DEPARE; 103.9, 1.3, 0.0 | 18.0, DEPARE
feature_oriented_mode = singleFeatureCode
feature_code_attribute = featureCode

[tin_coverage.TIN1]
range_type = elevation:real
common_point_rule = low
interpolation = barycentric
vertices = 0.0, 0.0, 10.0; 1.0, 0.0, 12.0; 0.0, 1.0, 14.0
triangles = 0, 1, 2

[grid_coverage.GRID_REG]
grid_kind = regularGrid
spatial_ref_kind = georectified
dimension = 2
axis_names = x, y
extent_low = 0, 0
extent_high = 9, 9
sequencing_rule = linear
scan_direction = +x, +y
start_sequence = 0, 0
range_type = depth:real
common_point_rule = high
interpolation = bilinear
has_missing_values = true
fill_value = -9999.0
origin = 103.5, 1.1
offset_vectors = 0.01, 0.0; 0.0, 0.01

[grid_coverage.GRID_QT]
grid_kind = variableCellQuadTree
spatial_ref_kind = georectified
dimension = 2
axis_names = x, y
extent_low = 0, 0
extent_high = 15, 15
sequencing_rule = morton
range_type = depth:real
common_point_rule = all
interpolation = nearestNeighbor
origin = 103.5, 1.1
offset_vectors = 0.005, 0.0; 0.0, 0.005
has_cell_index_field = true
has_aggregation_level_field = true

[tiling_scheme.TS1]
kind = simpleGrid

[tile.T001]
size_desc = 10x10
position_desc = row0_col0
density_desc = 100pct
)INI";

    s100::ImageryGriddedDataSpec spec;
    std::string err;
    CHECK(s100::parse_imagery_gridded_data_ini(ini, &spec, &err));
    const auto r = s100::evaluate_imagery_gridded_data(spec);
    CHECK(r.verdict == s100::IgdVerdict::Valid);
    CHECK(r.invalid_issue_count == 0);
    CHECK(r.warning_issue_count == 0);
    CHECK(r.appendix_8a_summary.size() == 8);
    for (const auto& c : r.appendix_8a_summary) {
      CHECK(c.status == "Pass");
    }

    const std::string t1 = s100::format_imagery_gridded_data_text(r);
    const std::string t2 = s100::format_imagery_gridded_data_text(r);
    CHECK(t1 == t2);
    CHECK(t1.find("Verdict: VALID") != std::string::npos);
    CHECK(t1.find("8-A-6") != std::string::npos);

    // Trigger both Warning diagnostics: IncompatibleStartSequence + UnexpectedInterpolationParameters
    spec.grid_coverages[0].start_sequence = {9, 0};
    spec.grid_coverages[0].interpolation_parameters = "tension=0.5";
    const auto rw = s100::evaluate_imagery_gridded_data(spec);
    CHECK(rw.verdict == s100::IgdVerdict::Warning);
    CHECK(has_diag(rw, "IncompatibleStartSequence"));
    CHECK(has_diag(rw, "UnexpectedInterpolationParameters"));
  }

  // 3) Negative checks: prohibited enums, mismatched interpolation, bad TIN, bad QuadTree, bad Georectified, multiple tiling schemes, duplicate tileID, missing metadata, empty collection
  {
    s100::ImageryGriddedDataSpec empty_spec;
    const auto re = s100::evaluate_imagery_gridded_data(empty_spec);
    CHECK(re.verdict == s100::IgdVerdict::Invalid);
    CHECK(has_diag(re, "MissingCollectionMetadata"));
    CHECK(has_diag(re, "EmptyCollection"));

    s100::ImageryGriddedDataSpec bad;
    bad.metadata.collection_id = "BAD";
    bad.metadata.identification_metadata = "ID";
    bad.metadata.content_metadata = "CT";
    bad.metadata.crs_id = "EPSG:4326";

    // Bad PointSet (wrong CRS) & DuplicateMemberId
    bad.point_sets.push_back({"M1", "EPSG:3857", {{0, 0, 0}}});

    // Bad PointCoverage (Start prohibited, Bilinear incompatible, bad feature-oriented)
    s100::IgdPointCoverage pc;
    pc.id = "M1"; // duplicate
    pc.common_point_rule = s100::IgdCommonPointRule::Start;
    pc.interpolation = s100::IgdInterpolationMethod::Bilinear;
    pc.range_type = {{"d", "real"}};
    pc.pairs = {{{0, 0, 0}, {"1.0", "extra"}}};
    pc.feature_oriented_mode = s100::IgdFeatureOrientedMode::SingleFeatureCode;
    pc.feature_code_attribute = "missingAttr";
    bad.point_coverages.push_back(pc);

    // Bad TIN (Linear prohibited, degenerate triangle)
    s100::IgdTinCoverage tc;
    tc.id = "TIN_BAD";
    tc.common_point_rule = s100::IgdCommonPointRule::End;
    tc.interpolation = s100::IgdInterpolationMethod::Linear;
    tc.vertices = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    tc.triangles = {{0, 0, 5}};
    bad.tin_coverages.push_back(tc);

    // Bad RegularGrid (Spiral prohibited, LostArea prohibited, low>high, out-of-range start_sequence, missing fill_value, bad georectified)
    s100::IgdGridCoverage g1;
    g1.id = "G_BAD";
    g1.grid_kind = s100::IgdGridKind::RegularGrid;
    g1.spatial_ref_kind = s100::IgdSpatialRefKind::Georectified;
    g1.dimension = 2;
    g1.axis_names = {"x", "y"};
    g1.extent_low = {5, 0};
    g1.extent_high = {2, 9};
    g1.sequencing_rule = s100::IgdSequenceType::Spiral;
    g1.start_sequence = {99, 0};
    g1.interpolation = s100::IgdInterpolationMethod::LostArea;
    g1.has_missing_values = true;
    g1.fill_value = "";
    bad.grid_coverages.push_back(g1);

    // Bad QuadTree (Linear + Bilinear + missing fields)
    s100::IgdGridCoverage g2;
    g2.id = "QT_BAD";
    g2.grid_kind = s100::IgdGridKind::VariableCellQuadTree;
    g2.spatial_ref_kind = s100::IgdSpatialRefKind::Georeferenced;
    g2.dimension = 2;
    g2.axis_names = {"x", "y"};
    g2.extent_low = {0, 0};
    g2.extent_high = {3, 3};
    g2.range_type = {{"d", "real"}};
    g2.sequencing_rule = s100::IgdSequenceType::Linear;
    g2.interpolation = s100::IgdInterpolationMethod::Bilinear;
    bad.grid_coverages.push_back(g2);

    // Multiple tiling schemes + duplicate tile + incomplete tile
    bad.tiling_schemes.push_back({"TS1", s100::IgdTilingSchemeKind::SimpleGrid,
                                  {{"T1", "10", "p", "d"}, {"T1", "", "", ""}}});
    bad.tiling_schemes.push_back({"TS2", s100::IgdTilingSchemeKind::PolygonalTiles, {}});

    const auto rb = s100::evaluate_imagery_gridded_data(bad);
    CHECK(rb.verdict == s100::IgdVerdict::Invalid);
    CHECK(has_diag(rb, "DuplicateMemberId"));
    CHECK(has_diag(rb, "InvalidPointSet"));
    CHECK(has_diag(rb, "ProhibitedCommonPointRule"));
    CHECK(has_diag(rb, "IncompatibleInterpolationForCoverage"));
    CHECK(has_diag(rb, "InvalidRangeType"));
    CHECK(has_diag(rb, "InvalidFeatureOrientedImage"));
    CHECK(has_diag(rb, "ProhibitedInterpolationMethod"));
    CHECK(has_diag(rb, "InvalidTinGeometry"));
    CHECK(has_diag(rb, "InvalidGridExtent"));
    CHECK(has_diag(rb, "ProhibitedSequenceType"));
    CHECK(has_diag(rb, "InvalidStartSequence"));
    CHECK(has_diag(rb, "MissingFillValue"));
    CHECK(has_diag(rb, "InvalidGeorectifiedTransform"));
    CHECK(has_diag(rb, "InvalidQuadTreeGrid"));
    CHECK(has_diag(rb, "MultipleTilingSchemes"));
    CHECK(has_diag(rb, "DuplicateTileId"));
    CHECK(has_diag(rb, "InvalidTileDefinition"));
  }

  // 4) Invalid INI & missing file
  {
    s100::ImageryGriddedDataSpec spec;
    std::string err;
    CHECK(!s100::parse_imagery_gridded_data_ini("[unknown]\na=1\n", &spec, &err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!s100::load_imagery_gridded_data_file("/nonexistent/part8.ini", &spec, &err));
    CHECK(!err.empty());
  }

  std::printf("s100_imagery_gridded_data: ALL CHECKS PASSED\n");
  return 0;
}
