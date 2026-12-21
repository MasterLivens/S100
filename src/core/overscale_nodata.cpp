#include "s100/overscale_nodata.hpp"

#include "s100/dataset_masks.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace s100 {

namespace {

constexpr double kBboxTouchEps = 1e-9;

bool point_in_bounds(const Bounds& b, Point p) {
  if (!b.valid) return false;
  return p.lon >= b.west && p.lon <= b.east && p.lat >= b.south && p.lat <= b.north;
}

std::vector<Ring> effective_rings(const SysdbCoverageRecord& rec) {
  if (!rec.polygon.empty()) return rec.polygon;
  if (!rec.bounds.valid) return {};
  Ring r;
  r.points = {
      {rec.bounds.west, rec.bounds.south},
      {rec.bounds.east, rec.bounds.south},
      {rec.bounds.east, rec.bounds.north},
      {rec.bounds.west, rec.bounds.north},
      {rec.bounds.west, rec.bounds.south},
  };
  return {std::move(r)};
}

Bounds effective_bounds(const SysdbCoverageRecord& rec) {
  if (!rec.polygon.empty()) {
    Bounds b;
    for (const auto& ring : rec.polygon) {
      for (const auto& pt : ring.points) { if (!b.valid) { b = Bounds{pt.lon, pt.lat, pt.lon, pt.lat, true}; } else { b.west = std::min(b.west, pt.lon); b.east = std::max(b.east, pt.lon); b.south = std::min(b.south, pt.lat); b.north = std::max(b.north, pt.lat); } }
    }
    if (b.valid) return b;
  }
  return rec.bounds;
}

bool coverage_contains_point(const SysdbCoverageRecord& rec, Point p) {
  const auto rings = effective_rings(rec);
  if (rings.empty()) return false;
  CoverageMask cm;
  MaskPolygon poly;
  poly.rings = rings;
  cm.polygons.push_back(std::move(poly));
  return mask_contains_point(cm, p);
}

bool bboxes_overlap_or_touch(const Bounds& a, const Bounds& b) {
  if (!a.valid || !b.valid) return false;
  return a.west <= b.east + kBboxTouchEps && b.west <= a.east + kBboxTouchEps &&
         a.south <= b.north + kBboxTouchEps && b.south <= a.north + kBboxTouchEps;
}

}  // namespace

std::string format_overscale_label(std::uint64_t opt_denom, std::uint64_t msvs_denom) {
  if (msvs_denom == 0 || opt_denom <= msvs_denom) return {};
  const double raw = static_cast<double>(opt_denom) / static_cast<double>(msvs_denom);
  const long long tenths = std::max<long long>(11LL, std::llround(raw * 10.0));
  const long long whole = tenths / 10;
  const long long frac = tenths % 10;
  if (frac == 0) return "X" + std::to_string(whole);
  return "X" + std::to_string(whole) + "." + std::to_string(frac);
}

OverscaleNoDataResult evaluate_overscale_nodata(
    const DatasetSelectionResult& selection,
    const Bounds& viewport,
    std::uint64_t msvs_denom,
    std::optional<Point> ownship_pos) {
  OverscaleNoDataResult out;
  out.has_no_data = !selection.viewport_fully_covered;
  out.overscale.msvs_denom = msvs_denom;

  // 1. Determine sample point: ownship inside viewport, else viewport center.
  if (ownship_pos.has_value() && point_in_bounds(viewport, *ownship_pos)) {
    out.overscale.sample_point = *ownship_pos;
    out.overscale.used_ownship = true;
  } else if (viewport.valid) {
    out.overscale.sample_point = Point{
        0.5 * (viewport.west + viewport.east),
        0.5 * (viewport.south + viewport.north),
    };
    out.overscale.used_ownship = false;
  }

  // 2. Governing coverage for X1.x overscale factor (first coverage in selection order containing
  //    sample_point; interior holes naturally fall through to underlying coverages).
  if (msvs_denom > 0 && viewport.valid) {
    for (const auto& sc : selection.coverages) {
      if (!coverage_contains_point(sc.record, out.overscale.sample_point)) continue;
      out.overscale.dataset_key = sc.record.key;
      if (sc.record.optimum_display_scale.has_value() && *sc.record.optimum_display_scale > 0) {
        out.overscale.opt_denom = *sc.record.optimum_display_scale;
        if (out.overscale.opt_denom > msvs_denom) {
          out.overscale.is_overscale = true;
          out.overscale.raw_factor =
              static_cast<double>(out.overscale.opt_denom) / static_cast<double>(msvs_denom);
          out.overscale.label = format_overscale_label(out.overscale.opt_denom, msvs_denom);
        }
      }
      break;
    }
  }

  // 3. OVERSC01: strictly stage 3.b fallback coverages with maximum_display_scale > msvs_denom.
  if (msvs_denom > 0) {
    for (std::size_t i = 0; i < selection.coverages.size(); ++i) {
      const auto& sc = selection.coverages[i];
      if (!sc.is_fallback) continue;
      if (!sc.record.maximum_display_scale.has_value()) continue;
      const std::uint64_t max_d = *sc.record.maximum_display_scale;
      if (max_d == 0 || msvs_denom >= max_d) continue;
      auto rings = effective_rings(sc.record);
      if (rings.empty()) continue;
      OverscalePatternItem item;
      item.dataset_key = sc.record.key;
      item.coverage_index = i;
      item.rings = std::move(rings);
      item.max_scale_denom = max_d;
      out.overscale_patterns.push_back(std::move(item));
    }
  }

  // 4. Chart scale boundary: overlapping/touching pairs with |opt_band_a - opt_band_b| > 3.
  const std::size_t n = selection.coverages.size();
  std::vector<int> opt_bands(n, 0);
  std::vector<Bounds> bboxes(n);
  for (std::size_t i = 0; i < n; ++i) {
    const auto& rec = selection.coverages[i].record;
    if (rec.optimum_display_scale.has_value() && *rec.optimum_display_scale > 0) {
      opt_bands[i] = get_scale_band(*rec.optimum_display_scale);
    }
    bboxes[i] = effective_bounds(rec);
  }
  std::vector<bool> emit(n, false);
  for (std::size_t i = 0; i < n; ++i) {
    if (opt_bands[i] <= 0 || !bboxes[i].valid) continue;
    for (std::size_t j = i + 1; j < n; ++j) {
      if (opt_bands[j] <= 0 || !bboxes[j].valid) continue;
      if (std::abs(opt_bands[i] - opt_bands[j]) <= 3) continue;
      if (!bboxes_overlap_or_touch(bboxes[i], bboxes[j])) continue;
      emit[i] = true;
      emit[j] = true;
    }
  }
  for (std::size_t i = 0; i < n; ++i) {
    if (!emit[i]) continue;
    auto rings = effective_rings(selection.coverages[i].record);
    if (rings.empty()) continue;
    ScaleBoundaryItem item;
    item.dataset_key = selection.coverages[i].record.key;
    item.coverage_index = i;
    item.opt_band = opt_bands[i];
    item.rings = std::move(rings);
    out.scale_boundaries.push_back(std::move(item));
  }

  return out;
}

}  // namespace s100
