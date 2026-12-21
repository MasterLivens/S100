#include "s100/enhanced_safety_contour.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

#define CHECK(cond)                                                                          \
  do {                                                                                       \
    if (!(cond)) {                                                                           \
      std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);                    \
      std::exit(1);                                                                          \
    }                                                                                        \
  } while (0)

s100::CoverageGrid make_grid(std::size_t nrows,
                             std::size_t ncols,
                             double ox,
                             double oy,
                             double sx,
                             double sy,
                             const std::vector<float>& depths,
                             float fill = 1.0e6f) {
  s100::CoverageGrid g;
  g.horizontal_crs = 4326;
  g.origin_x = ox;
  g.origin_y = oy;
  g.spacing_x = sx;
  g.spacing_y = sy;
  g.ncols = ncols;
  g.nrows = nrows;
  g.fill_depth = fill;
  g.depth = depths;
  g.west = ox - 0.5 * std::fabs(sx);
  g.east = ox + (static_cast<double>(ncols) - 0.5) * std::fabs(sx);
  g.south = oy - 0.5 * std::fabs(sy);
  g.north = oy + (static_cast<double>(nrows) - 0.5) * std::fabs(sy);
  g.bounds_valid = true;
  return g;
}

std::size_t count_kind(const std::vector<s100::EscEdge>& edges, s100::EscEdgeKind k) {
  std::size_t n = 0;
  for (const auto& e : edges) {
    if (e.kind == k) ++n;
  }
  return n;
}

}  // namespace

void test_enhanced_safety_contour() {
  // 1. Default options: ESC enabled by default, 30.0 m safety contour.
  {
    s100::EnhancedSafetyContourOptions def;
    CHECK(def.enabled == true);
    CHECK(std::fabs(def.safety_contour_m - 30.0) < 1e-9);
  }

  // 2. Interior straddle + dataset boundary + deep-only exclusion + safe/unsafe classification.
  // 2x2 grid (row 0 = south, row 1 = north):
  //   row 1: [10.0 (Unsafe), 40.0 (Safe)]
  //   row 0: [30.0 (Unsafe, exact <=), 35.0 (Safe)]
  // At safety_contour_m = 30.0:
  //   - Unsafe cells: (0,0)=30.0, (1,0)=10.0 -> 2 unsafe
  //   - Safe cells:   (0,1)=35.0, (1,1)=40.0 -> 2 safe
  //   - Interior straddle edges: (0,0)-(0,1) and (1,0)-(1,1) -> 2
  //   - Dataset boundary edges:
  //       (0,0) has West + South -> 2
  //       (1,0) has West + North -> 2
  //       (0,1) & (1,1) are Safe -> 0 boundary edges!
  //   Total = 6 edges.
  {
    const auto g = make_grid(2, 2, 10.0, 20.0, 1.0, 1.0,
                             {30.0f, 35.0f,
                              10.0f, 40.0f});
    const auto res = s100::compute_enhanced_safety_contour(g, 30.0);
    CHECK(res.active);
    CHECK(res.datum_compatible);
    CHECK(res.scale_eligible);
    CHECK(res.valid_cell_count == 4);
    CHECK(res.undefined_cell_count == 0);
    CHECK(res.unsafe_cells.size() == 2);
    CHECK(res.safe_cells.size() == 2);
    CHECK(count_kind(res.contour_edges, s100::EscEdgeKind::InteriorStraddle) == 2);
    CHECK(count_kind(res.contour_edges, s100::EscEdgeKind::DatasetBoundary) == 4);
    CHECK(count_kind(res.contour_edges, s100::EscEdgeKind::UndefinedNeighbor) == 0);
    CHECK(res.contour_edges.size() == 6);
    CHECK(res.coverage_bounds.valid);
    CHECK(std::fabs(res.coverage_bounds.west - 9.5) < 1e-9);
    CHECK(std::fabs(res.coverage_bounds.east - 11.5) < 1e-9);
    CHECK(std::fabs(res.coverage_bounds.south - 19.5) < 1e-9);
    CHECK(std::fabs(res.coverage_bounds.north - 21.5) < 1e-9);
    CHECK(res.coverage_boundary_edges.size() == 4);
  }

  // 3. All-deep grid -> 0 contour edges (deep-only boundary edges must NOT be selected).
  {
    const auto g = make_grid(2, 2, 0.0, 0.0, 0.1, 0.1,
                             {31.0f, 40.0f,
                              50.0f, 60.0f});
    const auto res = s100::compute_enhanced_safety_contour(g, 30.0);
    CHECK(res.active);
    CHECK(res.unsafe_cells.empty());
    CHECK(res.safe_cells.size() == 4);
    CHECK(res.contour_edges.empty());
  }

  // 4. Undefined-neighbor rule:
  // 1x3 grid: [10.0 (Unsafe), FILL (Undefined), 50.0 (Safe)] at safety_contour = 30.0:
  //   - (0,0)-(0,1) edge: Unsafe vs Undefined -> SELECTED (1 UndefinedNeighbor)
  //   - (0,1)-(0,2) edge: Undefined vs Safe   -> NOT selected (0)
  //   - Dataset boundary edges on (0,0) only: West, South, North -> 3 DatasetBoundary
  //   - Dataset boundary edges on (0,1) Undefined and (0,2) Safe -> 0
  {
    const float F = 1.0e6f;
    const auto g = make_grid(1, 3, 1.0, 2.0, 0.5, 0.5, {10.0f, F, 50.0f}, F);
    const auto res = s100::compute_enhanced_safety_contour(g, 30.0);
    CHECK(res.active);
    CHECK(res.valid_cell_count == 2);
    CHECK(res.undefined_cell_count == 1);
    CHECK(res.unsafe_cells.size() == 1);
    CHECK(res.safe_cells.size() == 1);
    CHECK(count_kind(res.contour_edges, s100::EscEdgeKind::UndefinedNeighbor) == 1);
    CHECK(count_kind(res.contour_edges, s100::EscEdgeKind::DatasetBoundary) == 3);
    CHECK(count_kind(res.contour_edges, s100::EscEdgeKind::InteriorStraddle) == 0);
    CHECK(res.contour_edges.size() == 4);
  }

  // 5. Suppression predicate: exact 4 S-101 depth features only.
  {
    CHECK(s100::is_esc_suppressed_s101_feature("DepthArea"));
    CHECK(s100::is_esc_suppressed_s101_feature("DredgedArea"));
    CHECK(s100::is_esc_suppressed_s101_feature("DepthContour"));
    CHECK(s100::is_esc_suppressed_s101_feature("QualityOfBathymetricData"));
    CHECK(!s100::is_esc_suppressed_s101_feature("LandArea"));
    CHECK(!s100::is_esc_suppressed_s101_feature("BuoyLateral"));
    CHECK(!s100::is_esc_suppressed_s101_feature("Sounding"));
    CHECK(!s100::is_esc_suppressed_s101_feature("Lighthouse"));
    CHECK(!s100::is_esc_suppressed_s101_feature(""));
  }

  // 6. Vertical datum check: mismatched datums disable ESC; matching or absent allow ESC.
  {
    CHECK(s100::esc_vertical_datum_compatible(std::nullopt, std::nullopt));
    CHECK(s100::esc_vertical_datum_compatible(3, std::nullopt));
    CHECK(s100::esc_vertical_datum_compatible(std::nullopt, 23));
    CHECK(s100::esc_vertical_datum_compatible(23, 23));
    CHECK(!s100::esc_vertical_datum_compatible(3, 23));

    const auto g = make_grid(2, 2, 0.0, 0.0, 0.1, 0.1, {10.0f, 40.0f, 10.0f, 40.0f});
    s100::EnhancedSafetyContourOptions opts;
    opts.s101_sounding_datum = 3;   // MLLW
    opts.s102_vertical_datum = 23;  // LAT
    const auto bad = s100::compute_enhanced_safety_contour(g, opts);
    CHECK(!bad.datum_compatible);
    CHECK(!bad.active);
    CHECK(bad.contour_edges.empty());

    opts.s102_vertical_datum = 3;  // matching MLLW
    const auto ok = s100::compute_enhanced_safety_contour(g, opts);
    CHECK(ok.datum_compatible);
    CHECK(ok.active);
    CHECK(!ok.contour_edges.empty());
  }

  // 7. S-98 §12.2 display scale gate.
  {
    const auto g = make_grid(2, 2, 0.0, 0.0, 0.1, 0.1, {10.0f, 40.0f, 10.0f, 40.0f});
    s100::EnhancedSafetyContourOptions opts;
    opts.minimum_display_scale = 50000;
    opts.maximum_display_scale = 5000;

    opts.msvs_denom = 22000;  // inside [5000, 50000]
    CHECK(s100::compute_enhanced_safety_contour(g, opts).active);

    opts.msvs_denom = 100000;  // > min_display_scale -> disabled
    {
      const auto r = s100::compute_enhanced_safety_contour(g, opts);
      CHECK(!r.scale_eligible);
      CHECK(!r.active);
      CHECK(r.contour_edges.empty());
    }

    opts.msvs_denom = 2000;  // < max_display_scale -> disabled
    {
      const auto r = s100::compute_enhanced_safety_contour(g, opts);
      CHECK(!r.scale_eligible);
      CHECK(!r.active);
      CHECK(r.contour_edges.empty());
    }
  }

  // 8. Disabled ESC returns inactive with zero edges.
  {
    const auto g = make_grid(2, 2, 0.0, 0.0, 0.1, 0.1, {10.0f, 40.0f, 10.0f, 40.0f});
    s100::EnhancedSafetyContourOptions opts;
    opts.enabled = false;
    const auto r = s100::compute_enhanced_safety_contour(g, opts);
    CHECK(!r.active);
    CHECK(r.contour_edges.empty());
  }

  // 9. Multi-grid same-cell overlap: deterministic overlap detection + shallowest min(depth) merge.
  {
    s100::CoverageDataset cov;
    cov.grids.push_back(make_grid(1, 2, 0.0, 0.0, 1.0, 1.0, {40.0f, 50.0f}));
    cov.grids.push_back(make_grid(1, 2, 0.0, 0.0, 1.0, 1.0, {12.0f, 45.0f}));
    CHECK(s100::has_s102_overlap(cov));
    s100::EnhancedSafetyContourOptions opts;
    opts.safety_contour_m = 30.0;
    const auto r = s100::compute_enhanced_safety_contour(cov, opts);
    CHECK(r.active);
    CHECK(r.has_overlap);
    // Cell (0,0) merged to min(40, 12) = 12 (Unsafe); cell (0,1) merged to min(50, 45) = 45 (Safe).
    CHECK(r.unsafe_cells.size() == 1);
    CHECK(r.safe_cells.size() == 1);
    CHECK(std::fabs(r.unsafe_cells[0].depth - 12.0) < 1e-6);
    CHECK(count_kind(r.contour_edges, s100::EscEdgeKind::InteriorStraddle) == 1);
  }

  // 10. CLI safety contour parser.
  {
    double v = -1.0;
    std::string err;
    CHECK(s100::parse_safety_contour_meters("30.0", v, &err) && std::fabs(v - 30.0) < 1e-9);
    CHECK(s100::parse_safety_contour_meters("0", v, &err) && v == 0.0);
    CHECK(s100::parse_safety_contour_meters(" 12.5 ", v, &err) && std::fabs(v - 12.5) < 1e-9);
    CHECK(!s100::parse_safety_contour_meters("", v, &err));
    CHECK(!s100::parse_safety_contour_meters("-1", v, &err));
    CHECK(!s100::parse_safety_contour_meters("-0.01", v, &err));
    CHECK(!s100::parse_safety_contour_meters("NaN", v, &err));
    CHECK(!s100::parse_safety_contour_meters("inf", v, &err));
    CHECK(!s100::parse_safety_contour_meters("abc", v, &err));
    CHECK(!s100::parse_safety_contour_meters("15m", v, &err));
  }

  // 11. S-101 sounding datum extractor.
  {
    s100::Dataset ds;
    CHECK(!s100::extract_s101_sounding_datum(ds).has_value());
    s100::Feature sd;
    sd.feature_type = "SoundingDatum";
    sd.attributes.push_back(s100::Attribute{"verticalDatum", "23", 1, 0, 1});
    ds.features.push_back(sd);
    const auto vd = s100::extract_s101_sounding_datum(ds);
    CHECK(vd.has_value() && *vd == 23);
  }

  std::printf("PASS s100_enhanced_safety_contour\n");
}
