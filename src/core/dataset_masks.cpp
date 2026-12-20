#include "s100/dataset_masks.hpp"
#include "planar_poly_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace s100 {
namespace {

using namespace detail;

// Effective minimumDisplayScale denominator: missing or 0 -> +infinity (smallest possible scale).
struct EffMin {
  bool is_inf{true};
  std::uint64_t denom{0};

  // True iff `this` represents a strictly smaller scale than `other` (larger denominator).
  bool smaller_scale_than(const EffMin& other) const {
    if (is_inf && other.is_inf) return false;
    if (is_inf) return true;
    if (other.is_inf) return false;
    return denom > other.denom;
  }
};

EffMin effective_min_scale(const SysdbCoverageRecord& rec) {
  if (rec.minimum_display_scale.has_value() && *rec.minimum_display_scale > 0) {
    return {false, *rec.minimum_display_scale};
  }
  return {true, 0};
}

MaskPolygon build_projected_mask_polygon(const std::vector<Ring>& raw_rings,
                                         const ProjectionFn& proj) {
  MaskPolygon mp;
  if (raw_rings.empty()) return mp;
  std::vector<Vec2> outer = project_and_clean_ring(raw_rings[0], proj);
  if (outer.size() < 3) return mp;
  double oa = signed_area(outer);
  if (std::fabs(oa) <= 1e-18) return mp;
  if (oa < 0.0) std::reverse(outer.begin(), outer.end());

  auto to_ring = [](const std::vector<Vec2>& pts) {
    Ring r;
    r.points.reserve(pts.size() + 1);
    for (const auto& v : pts) r.points.push_back({v.x, v.y});
    r.points.push_back({pts.front().x, pts.front().y});
    return r;
  };

  mp.rings.push_back(to_ring(outer));
  for (std::size_t i = 1; i < raw_rings.size(); ++i) {
    std::vector<Vec2> hole = project_and_clean_ring(raw_rings[i], proj);
    if (hole.size() < 3) continue;
    double ha = signed_area(hole);
    if (std::fabs(ha) <= 1e-18) continue;
    if (ha > 0.0) std::reverse(hole.begin(), hole.end());
    mp.rings.push_back(to_ring(hole));
  }
  return mp;
}

}  // namespace

const DatasetMask* MaskAssignmentResult::find_dataset_mask(const std::string& dataset_key) const {
  for (const auto& dm : dataset_masks) {
    if (dm.dataset_key == dataset_key) return &dm;
  }
  return nullptr;
}

MaskAssignmentResult assign_masks(const std::vector<SysdbCoverageRecord>& coverages,
                                  const ProjectionFn& projection) {
  MaskAssignmentResult res;
  if (coverages.empty()) return res;

  struct Prepared {
    std::size_t original_index{0};
    const SysdbCoverageRecord* record{nullptr};
    EffMin eff_min;
    MaskPolygon projected_poly;
    std::vector<Triangle> tris;
    Box2 box;
    double area{0.0};
  };

  std::vector<Prepared> sorted;
  sorted.reserve(coverages.size());

  // Track first-appearance dataset_key order from input.
  std::vector<std::string> dataset_order;
  std::set<std::string> seen_datasets;

  for (std::size_t i = 0; i < coverages.size(); ++i) {
    const auto& rec = coverages[i];
    if (seen_datasets.insert(rec.key).second) {
      dataset_order.push_back(rec.key);
    }

    Prepared p;
    p.original_index = i;
    p.record = &rec;
    p.eff_min = effective_min_scale(rec);

    std::vector<Ring> raw_rings = rec.polygon;
    if (raw_rings.empty()) {
      raw_rings = bounds_to_polygon(rec.bounds);
    }
    if (!raw_rings.empty()) {
      p.projected_poly = build_projected_mask_polygon(raw_rings, projection);
      if (!p.projected_poly.rings.empty()) {
        p.tris = triangulate_polygon_with_holes(p.projected_poly.rings, {}, 1e-18);
        p.area = total_tris_area(p.tris);
        if (p.area <= 1e-18) {
          p.tris.clear();
          p.projected_poly.rings.clear();
          p.area = 0.0;
        } else {
          p.box = compute_tris_box(p.tris);
        }
      }
    }
    sorted.push_back(std::move(p));
  }

  // Sort smallest-to-largest scale:
  // (eff_min descending [missing/+inf first], key ascending, source_rank ascending, original_index ascending)
  std::sort(sorted.begin(), sorted.end(), [](const Prepared& a, const Prepared& b) {
    if (a.eff_min.smaller_scale_than(b.eff_min)) return true;
    if (b.eff_min.smaller_scale_than(a.eff_min)) return false;
    return std::make_tuple(a.record->key, source_rank(a.record->source), a.original_index) <
           std::make_tuple(b.record->key, source_rank(b.record->source), b.original_index);
  });

  // Track obscuring coverage sorted indices per dataset_key for deterministic deduplicated union.
  std::map<std::string, std::set<std::size_t>> dataset_obs_sorted_indices;

  res.coverage_masks.reserve(sorted.size());
  for (std::size_t i = 0; i < sorted.size(); ++i) {
    const auto& cov = sorted[i];
    AssignedCoverageMask acm;
    acm.record = *cov.record;
    acm.original_index = cov.original_index;

    if (cov.area > 1e-18) {
      for (std::size_t j = 0; j < sorted.size(); ++j) {
        const auto& obs = sorted[j];
        if (obs.original_index == cov.original_index) continue;
        if (!cov.eff_min.smaller_scale_than(obs.eff_min)) continue;
        if (obs.area <= 1e-18) continue;
        if (!boxes_overlap(cov.box, obs.box)) continue;

        const double ref_area = std::min(cov.area, obs.area);
        const double area_eps = std::max(1e-15, ref_area * 1e-12);
        const double piece_eps = area_eps * 1e-2;
        const double inter = triangles_intersection_area(cov.tris, obs.tris, piece_eps);
        if (inter > area_eps) {
          acm.mask.polygons.push_back(obs.projected_poly);
          dataset_obs_sorted_indices[cov.record->key].insert(j);
        }
      }
    }
    res.coverage_masks.push_back(std::move(acm));
  }

  res.dataset_masks.reserve(dataset_order.size());
  for (const auto& key : dataset_order) {
    DatasetMask dm;
    dm.dataset_key = key;
    const auto it = dataset_obs_sorted_indices.find(key);
    if (it != dataset_obs_sorted_indices.end()) {
      for (std::size_t obs_sorted_idx : it->second) {
        dm.mask.polygons.push_back(sorted[obs_sorted_idx].projected_poly);
      }
    }
    res.dataset_masks.push_back(std::move(dm));
  }

  return res;
}

MaskAssignmentResult assign_masks(const DatasetSelectionResult& selection,
                                  const ProjectionFn& projection) {
  std::vector<SysdbCoverageRecord> recs;
  recs.reserve(selection.coverages.size());
  for (const auto& sc : selection.coverages) {
    recs.push_back(sc.record);
  }
  return assign_masks(recs, projection);
}

bool mask_contains_point(const CoverageMask& mask, Point projected_point) {
  const Vec2 p{projected_point.lon, projected_point.lat};
  if (!is_finite_vec(p)) return false;

  for (const auto& mp : mask.polygons) {
    if (mp.rings.empty()) continue;
    const auto outer = project_and_clean_ring(mp.rings[0], {});
    if (outer.size() < 3) continue;
    const int out_cls = point_in_ring_classify(p, outer);
    if (out_cls == 0) continue;

    bool inside_hole = false;
    for (std::size_t i = 1; i < mp.rings.size(); ++i) {
      const auto hole = project_and_clean_ring(mp.rings[i], {});
      if (hole.size() < 3) continue;
      if (point_in_ring_classify(p, hole) == 2) {  // strictly inside interior hole
        inside_hole = true;
        break;
      }
    }
    if (!inside_hole) return true;
  }
  return false;
}

double mask_union_area(const CoverageMask& mask) {
  if (mask.polygons.empty()) return 0.0;

  std::vector<std::vector<Triangle>> all_tris;
  std::vector<Box2> all_boxes;
  all_tris.reserve(mask.polygons.size());
  all_boxes.reserve(mask.polygons.size());

  double max_poly_area = 0.0;
  for (const auto& mp : mask.polygons) {
    if (mp.rings.empty()) continue;
    auto tris = triangulate_polygon_with_holes(mp.rings, {}, 1e-18);
    if (tris.empty()) continue;
    const double a = total_tris_area(tris);
    if (a <= 1e-18) continue;
    max_poly_area = std::max(max_poly_area, a);
    all_boxes.push_back(compute_tris_box(tris));
    all_tris.push_back(std::move(tris));
  }
  if (all_tris.empty()) return 0.0;

  const double piece_eps = std::max(1e-17, max_poly_area * 1e-14);
  return triangles_union_area(all_tris, all_boxes, piece_eps);
}

}  // namespace s100
