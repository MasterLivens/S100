#include "s100/enhanced_safety_contour.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>

namespace s100 {

namespace {

constexpr double kOverlapEps = 1e-12;

bool bounds_overlap_positive_area(const Bounds& a, const Bounds& b) noexcept {
  if (!a.valid || !b.valid) return false;
  return (a.east > b.west + kOverlapEps) && (b.east > a.west + kOverlapEps) &&
         (a.north > b.south + kOverlapEps) && (b.north > a.south + kOverlapEps);
}

void expand_bounds(Bounds& acc, const Bounds& b) noexcept {
  if (!b.valid) return;
  if (!acc.valid) {
    acc = b;
    return;
  }
  acc.west = std::min(acc.west, b.west);
  acc.south = std::min(acc.south, b.south);
  acc.east = std::max(acc.east, b.east);
  acc.north = std::max(acc.north, b.north);
}

void append_bounds_outline(const Bounds& b, std::vector<EscEdge>& out) {
  if (!b.valid) return;
  const Point sw{b.west, b.south};
  const Point se{b.east, b.south};
  const Point ne{b.east, b.north};
  const Point nw{b.west, b.north};
  out.push_back(EscEdge{sw, se, EscEdgeKind::DatasetBoundary});
  out.push_back(EscEdge{se, ne, EscEdgeKind::DatasetBoundary});
  out.push_back(EscEdge{ne, nw, EscEdgeKind::DatasetBoundary});
  out.push_back(EscEdge{nw, sw, EscEdgeKind::DatasetBoundary});
}

struct GridGeoMapping {
  bool valid{false};
  bool use_geographic_direct{true};
  double ox{0.0};
  double oy{0.0};
  double sx{0.0};
  double sy{0.0};
  double hx{0.0};
  double hy{0.0};
  std::size_t ncols{0};
  std::size_t nrows{0};

  Bounds cell_bounds(std::size_t row, std::size_t col) const noexcept {
    Bounds b;
    if (!valid) return b;
    if (use_geographic_direct) {
      const double cx = ox + static_cast<double>(col) * sx;
      const double cy = oy + static_cast<double>(row) * sy;
      b.west = cx - hx;
      b.east = cx + hx;
      b.south = cy - hy;
      b.north = cy + hy;
    } else {
      b.west = ox + static_cast<double>(col) * sx;
      b.east = ox + static_cast<double>(col + 1) * sx;
      b.south = oy + static_cast<double>(row) * sy;
      b.north = oy + static_cast<double>(row + 1) * sy;
    }
    b.valid = true;
    return b;
  }

  Bounds grid_bounds() const noexcept {
    Bounds b;
    if (!valid || ncols == 0 || nrows == 0) return b;
    const Bounds b0 = cell_bounds(0, 0);
    const Bounds b1 = cell_bounds(nrows - 1, ncols - 1);
    b.west = std::min(b0.west, b1.west);
    b.east = std::max(b0.east, b1.east);
    b.south = std::min(b0.south, b1.south);
    b.north = std::max(b0.north, b1.north);
    b.valid = true;
    return b;
  }
};

GridGeoMapping make_grid_mapping(const CoverageGrid& grid) noexcept {
  GridGeoMapping m;
  if (grid.ncols == 0 || grid.nrows == 0) return m;
  m.ncols = grid.ncols;
  m.nrows = grid.nrows;
  if (grid.horizontal_crs == 4326 || grid.horizontal_crs == 0) {
    if (!std::isfinite(grid.spacing_x) || !std::isfinite(grid.spacing_y) ||
        grid.spacing_x == 0.0 || grid.spacing_y == 0.0) {
      return m;
    }
    if (!std::isfinite(grid.origin_x) || !std::isfinite(grid.origin_y)) return m;
    m.use_geographic_direct = true;
    m.ox = grid.origin_x;
    m.oy = grid.origin_y;
    m.sx = grid.spacing_x;
    m.sy = grid.spacing_y;
    m.hx = 0.5 * std::fabs(grid.spacing_x);
    m.hy = 0.5 * std::fabs(grid.spacing_y);
    m.valid = true;
  } else if (grid.bounds_valid && std::isfinite(grid.west) && std::isfinite(grid.east) &&
             std::isfinite(grid.south) && std::isfinite(grid.north) &&
             grid.east > grid.west && grid.north > grid.south) {
    m.use_geographic_direct = false;
    m.ox = grid.west;
    m.oy = grid.south;
    m.sx = (grid.east - grid.west) / static_cast<double>(grid.ncols);
    m.sy = (grid.north - grid.south) / static_cast<double>(grid.nrows);
    m.hx = 0.5 * m.sx;
    m.hy = 0.5 * m.sy;
    m.valid = true;
  }
  return m;
}

bool grids_have_identical_layout(const CoverageGrid& a, const CoverageGrid& b) noexcept {
  if (a.ncols != b.ncols || a.nrows != b.nrows || a.horizontal_crs != b.horizontal_crs) {
    return false;
  }
  constexpr double kTol = 1e-12;
  return std::fabs(a.origin_x - b.origin_x) <= kTol &&
         std::fabs(a.origin_y - b.origin_y) <= kTol &&
         std::fabs(a.spacing_x - b.spacing_x) <= kTol &&
         std::fabs(a.spacing_y - b.spacing_y) <= kTol;
}

void run_grid_esc(const CoverageGrid& grid,
                  const std::vector<float>* depth_override,
                  double safety_contour_m,
                  bool include_cell_geometry,
                  EnhancedSafetyContourResult& out) {
  const GridGeoMapping map = make_grid_mapping(grid);
  if (!map.valid) return;

  const std::size_t nrows = grid.nrows;
  const std::size_t ncols = grid.ncols;
  const std::size_t total = nrows * ncols;

  std::vector<EscCellClass> cls(total, EscCellClass::Undefined);
  std::vector<double> depths(total, 0.0);

  for (std::size_t r = 0; r < nrows; ++r) {
    for (std::size_t c = 0; c < ncols; ++c) {
      const std::size_t idx = r * ncols + c;
      bool has_d = false;
      double d = 0.0;
      if (depth_override && idx < depth_override->size()) {
        const float v = (*depth_override)[idx];
        if (std::isfinite(v) && !grid.is_fill_depth(v)) {
          has_d = true;
          d = static_cast<double>(v);
        }
      } else {
        CoverageSample sm;
        if (grid.sample_cell(r, c, sm) && sm.has_depth && std::isfinite(sm.depth)) {
          has_d = true;
          d = static_cast<double>(sm.depth);
        }
      }

      if (!has_d) {
        cls[idx] = EscCellClass::Undefined;
        ++out.undefined_cell_count;
      } else {
        depths[idx] = d;
        ++out.valid_cell_count;
        const EscCellClass cc =
            (d <= safety_contour_m) ? EscCellClass::Unsafe : EscCellClass::Safe;
        cls[idx] = cc;
        if (include_cell_geometry) {
          EscCellRect rec;
          rec.row = r;
          rec.col = c;
          rec.bounds = map.cell_bounds(r, c);
          rec.depth = d;
          rec.classification = cc;
          if (cc == EscCellClass::Unsafe) {
            out.unsafe_cells.push_back(rec);
          } else {
            out.safe_cells.push_back(rec);
          }
        }
      }
    }
  }

  const Bounds gb = map.grid_bounds();
  expand_bounds(out.coverage_bounds, gb);
  append_bounds_outline(gb, out.coverage_boundary_edges);

  const bool pos_x = map.sx >= 0.0;
  const bool pos_y = map.sy >= 0.0;

  for (std::size_t r = 0; r < nrows; ++r) {
    for (std::size_t c = 0; c < ncols; ++c) {
      const EscCellClass cur = cls[r * ncols + c];
      const Bounds cb = map.cell_bounds(r, c);

      // 1. Interior shared edge between (r, c) and (r, c + 1)
      if (c + 1 < ncols) {
        const EscCellClass nxt = cls[r * ncols + (c + 1)];
        const double x_shared = pos_x ? cb.east : cb.west;
        if (cur != EscCellClass::Undefined && nxt != EscCellClass::Undefined) {
          if (cur != nxt) {
            out.contour_edges.push_back(
                EscEdge{Point{x_shared, cb.south}, Point{x_shared, cb.north},
                        EscEdgeKind::InteriorStraddle});
          }
        } else if ((cur == EscCellClass::Unsafe && nxt == EscCellClass::Undefined) ||
                   (cur == EscCellClass::Undefined && nxt == EscCellClass::Unsafe)) {
          out.contour_edges.push_back(
              EscEdge{Point{x_shared, cb.south}, Point{x_shared, cb.north},
                      EscEdgeKind::UndefinedNeighbor});
        }
      }

      // 2. Interior shared edge between (r, c) and (r + 1, c)
      if (r + 1 < nrows) {
        const EscCellClass nxt = cls[(r + 1) * ncols + c];
        const double y_shared = pos_y ? cb.north : cb.south;
        if (cur != EscCellClass::Undefined && nxt != EscCellClass::Undefined) {
          if (cur != nxt) {
            out.contour_edges.push_back(
                EscEdge{Point{cb.west, y_shared}, Point{cb.east, y_shared},
                        EscEdgeKind::InteriorStraddle});
          }
        } else if ((cur == EscCellClass::Unsafe && nxt == EscCellClass::Undefined) ||
                   (cur == EscCellClass::Undefined && nxt == EscCellClass::Unsafe)) {
          out.contour_edges.push_back(
              EscEdge{Point{cb.west, y_shared}, Point{cb.east, y_shared},
                      EscEdgeKind::UndefinedNeighbor});
        }
      }

      // 3. Dataset boundary edges: selected iff valid cell is Unsafe (depth <= safety_contour_m)
      if (cur == EscCellClass::Unsafe) {
        if (c == 0) {
          const double x_edge = pos_x ? cb.west : cb.east;
          out.contour_edges.push_back(
              EscEdge{Point{x_edge, cb.south}, Point{x_edge, cb.north},
                      EscEdgeKind::DatasetBoundary});
        }
        if (c + 1 == ncols) {
          const double x_edge = pos_x ? cb.east : cb.west;
          out.contour_edges.push_back(
              EscEdge{Point{x_edge, cb.south}, Point{x_edge, cb.north},
                      EscEdgeKind::DatasetBoundary});
        }
        if (r == 0) {
          const double y_edge = pos_y ? cb.south : cb.north;
          out.contour_edges.push_back(
              EscEdge{Point{cb.west, y_edge}, Point{cb.east, y_edge},
                      EscEdgeKind::DatasetBoundary});
        }
        if (r + 1 == nrows) {
          const double y_edge = pos_y ? cb.north : cb.south;
          out.contour_edges.push_back(
              EscEdge{Point{cb.west, y_edge}, Point{cb.east, y_edge},
                      EscEdgeKind::DatasetBoundary});
        }
      }
    }
  }
}

}  // namespace

bool is_esc_suppressed_s101_feature(std::string_view feature_code) noexcept {
  return feature_code == "DepthArea" ||
         feature_code == "DredgedArea" ||
         feature_code == "DepthContour" ||
         feature_code == "QualityOfBathymetricData";
}

bool esc_vertical_datum_compatible(std::optional<int> s101_sounding_datum,
                                   std::optional<int> s102_vertical_datum) noexcept {
  if (s101_sounding_datum.has_value() && s102_vertical_datum.has_value()) {
    return *s101_sounding_datum == *s102_vertical_datum;
  }
  return true;
}

bool esc_scale_matches(std::optional<std::uint64_t> minimum_display_scale,
                       std::optional<std::uint64_t> maximum_display_scale,
                       std::uint64_t msvs_denom) noexcept {
  if (msvs_denom == 0) return true;
  if (minimum_display_scale.has_value() && *minimum_display_scale > 0 &&
      msvs_denom > *minimum_display_scale) {
    return false;
  }
  if (maximum_display_scale.has_value() && *maximum_display_scale > 0 &&
      msvs_denom < *maximum_display_scale) {
    return false;
  }
  return true;
}

bool has_s102_overlap(const std::vector<Bounds>& coverage_bounds) noexcept {
  for (std::size_t i = 0; i < coverage_bounds.size(); ++i) {
    for (std::size_t j = i + 1; j < coverage_bounds.size(); ++j) {
      if (bounds_overlap_positive_area(coverage_bounds[i], coverage_bounds[j])) {
        return true;
      }
    }
  }
  return false;
}

bool has_s102_overlap(const CoverageDataset& dataset) noexcept {
  std::vector<Bounds> boxes;
  boxes.reserve(dataset.grids.size());
  for (const auto& g : dataset.grids) {
    const GridGeoMapping m = make_grid_mapping(g);
    if (m.valid) {
      boxes.push_back(m.grid_bounds());
    } else if (g.bounds_valid) {
      boxes.push_back(g.geographic_bounds());
    }
  }
  return has_s102_overlap(boxes);
}

std::optional<int> extract_s101_sounding_datum(const Dataset& ds) noexcept {
  for (const auto& f : ds.features) {
    if (f.feature_type == "SoundingDatum") {
      if (const std::string* v = f.attribute("verticalDatum"); v && !v->empty()) {
        char* end = nullptr;
        const long parsed = std::strtol(v->c_str(), &end, 10);
        if (end != v->c_str() && *end == '\0' && parsed > 0) {
          return static_cast<int>(parsed);
        }
      }
    }
  }
  return std::nullopt;
}

bool parse_safety_contour_meters(std::string_view text,
                                 double& out_meters,
                                 std::string* err) {
  std::size_t b = 0;
  std::size_t e = text.size();
  while (b < e && std::isspace(static_cast<unsigned char>(text[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(text[e - 1]))) --e;
  if (b == e) {
    if (err) *err = "empty safety contour value";
    return false;
  }
  const std::string trimmed(text.substr(b, e - b));
  char* end = nullptr;
  const double val = std::strtod(trimmed.c_str(), &end);
  if (end == trimmed.c_str() || *end != '\0') {
    if (err) *err = "non-numeric safety contour value: " + trimmed;
    return false;
  }
  if (!std::isfinite(val)) {
    if (err) *err = "safety contour must be finite";
    return false;
  }
  if (val < 0.0) {
    if (err) *err = "safety contour must be >= 0.0";
    return false;
  }
  out_meters = (val == 0.0) ? 0.0 : val;
  return true;
}

EnhancedSafetyContourResult compute_enhanced_safety_contour(
    const CoverageGrid& grid,
    double safety_contour_m,
    const EnhancedSafetyContourOptions& opts) {
  EnhancedSafetyContourResult out;
  out.safety_contour_m = safety_contour_m;

  const std::optional<int> s102_vd =
      opts.s102_vertical_datum.has_value() ? opts.s102_vertical_datum : grid.vertical_datum;
  out.datum_compatible = esc_vertical_datum_compatible(opts.s101_sounding_datum, s102_vd);
  out.scale_eligible = esc_scale_matches(opts.minimum_display_scale, opts.maximum_display_scale,
                                         opts.msvs_denom);

  if (!opts.enabled || !out.datum_compatible || !out.scale_eligible) {
    return out;
  }
  if (!std::isfinite(safety_contour_m) || safety_contour_m < 0.0) {
    return out;
  }

  run_grid_esc(grid, nullptr, safety_contour_m, opts.include_cell_geometry, out);
  out.active = out.coverage_bounds.valid;
  return out;
}

EnhancedSafetyContourResult compute_enhanced_safety_contour(
    const CoverageGrid& grid,
    const EnhancedSafetyContourOptions& opts) {
  return compute_enhanced_safety_contour(grid, opts.safety_contour_m, opts);
}

EnhancedSafetyContourResult compute_enhanced_safety_contour(
    const CoverageDataset& dataset,
    const EnhancedSafetyContourOptions& opts) {
  EnhancedSafetyContourResult out;
  out.safety_contour_m = opts.safety_contour_m;
  out.has_overlap = has_s102_overlap(dataset);

  const std::optional<int> s102_vd =
      opts.s102_vertical_datum.has_value() ? opts.s102_vertical_datum : dataset.vertical_datum;
  out.datum_compatible = esc_vertical_datum_compatible(opts.s101_sounding_datum, s102_vd);
  out.scale_eligible = esc_scale_matches(opts.minimum_display_scale, opts.maximum_display_scale,
                                         opts.msvs_denom);

  if (!opts.enabled || !out.datum_compatible || !out.scale_eligible) {
    return out;
  }
  if (!std::isfinite(opts.safety_contour_m) || opts.safety_contour_m < 0.0) {
    return out;
  }
  if (dataset.grids.empty()) {
    return out;
  }

  if (dataset.grids.size() == 1) {
    const CoverageGrid& g = dataset.grids.front();
    const std::optional<int> g_vd =
        opts.s102_vertical_datum.has_value()
            ? opts.s102_vertical_datum
            : (g.vertical_datum.has_value() ? g.vertical_datum : dataset.vertical_datum);
    out.datum_compatible = esc_vertical_datum_compatible(opts.s101_sounding_datum, g_vd);
    if (!out.datum_compatible) return out;
    run_grid_esc(g, nullptr, opts.safety_contour_m, opts.include_cell_geometry, out);
    out.active = out.coverage_bounds.valid;
    return out;
  }

  // Check if all grids share identical cell layout (same-cell multi-grid overlap within dataset).
  bool all_same_layout = true;
  for (std::size_t i = 1; i < dataset.grids.size(); ++i) {
    if (!grids_have_identical_layout(dataset.grids[0], dataset.grids[i])) {
      all_same_layout = false;
      break;
    }
  }

  if (all_same_layout) {
    const CoverageGrid& base = dataset.grids[0];
    const std::size_t total = base.nrows * base.ncols;
    std::vector<float> merged(total, base.fill_depth);
    for (std::size_t r = 0; r < base.nrows; ++r) {
      for (std::size_t c = 0; c < base.ncols; ++c) {
        bool have = false;
        float shallowest = std::numeric_limits<float>::infinity();
        for (const auto& g : dataset.grids) {
          CoverageSample sm;
          if (g.sample_cell(r, c, sm) && sm.has_depth && std::isfinite(sm.depth)) {
            if (!have || sm.depth < shallowest) {
              shallowest = sm.depth;
              have = true;
            }
          }
        }
        if (have) merged[r * base.ncols + c] = shallowest;
      }
    }
    run_grid_esc(base, &merged, opts.safety_contour_m, opts.include_cell_geometry, out);
    out.active = out.coverage_bounds.valid;
    return out;
  }

  // General multi-grid dataset: merge shallowest depth from any overlapping grid at cell center.
  for (std::size_t gi = 0; gi < dataset.grids.size(); ++gi) {
    const CoverageGrid& g = dataset.grids[gi];
    const GridGeoMapping m = make_grid_mapping(g);
    if (!m.valid) continue;
    const std::size_t total = g.nrows * g.ncols;
    std::vector<float> merged(total, g.fill_depth);
    for (std::size_t r = 0; r < g.nrows; ++r) {
      for (std::size_t c = 0; c < g.ncols; ++c) {
        bool have = false;
        float shallowest = std::numeric_limits<float>::infinity();
        CoverageSample sm;
        if (g.sample_cell(r, c, sm) && sm.has_depth && std::isfinite(sm.depth)) {
          shallowest = sm.depth;
          have = true;
        }
        const Bounds cb = m.cell_bounds(r, c);
        const double cx = 0.5 * (cb.west + cb.east);
        const double cy = 0.5 * (cb.south + cb.north);
        for (std::size_t gj = 0; gj < dataset.grids.size(); ++gj) {
          if (gj == gi) continue;
          CoverageSample osm;
          if (dataset.grids[gj].sample_wgs84(cx, cy, osm) && osm.has_depth &&
              std::isfinite(osm.depth)) {
            if (!have || osm.depth < shallowest) {
              shallowest = osm.depth;
              have = true;
            }
          }
        }
        if (have) merged[r * g.ncols + c] = shallowest;
      }
    }
    run_grid_esc(g, &merged, opts.safety_contour_m, opts.include_cell_geometry, out);
  }

  out.active = out.coverage_bounds.valid;
  return out;
}

}  // namespace s100
