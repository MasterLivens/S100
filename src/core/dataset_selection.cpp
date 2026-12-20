#include "s100/dataset_selection.hpp"
#include "planar_poly_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <tuple>
#include <utility>

namespace s100 {
namespace {

const std::array<ScaleBandSpec, 15> kScaleBands{{
    {1, std::nullopt, 10000000ULL},
    {2, 10000000ULL, 3500000ULL},
    {3, 3500000ULL, 1500000ULL},
    {4, 1500000ULL, 700000ULL},
    {5, 700000ULL, 350000ULL},
    {6, 350000ULL, 180000ULL},
    {7, 180000ULL, 90000ULL},
    {8, 90000ULL, 45000ULL},
    {9, 45000ULL, 22000ULL},
    {10, 22000ULL, 12000ULL},
    {11, 12000ULL, 8000ULL},
    {12, 8000ULL, 4000ULL},
    {13, 4000ULL, 3000ULL},
    {14, 3000ULL, 2000ULL},
    {15, 2000ULL, 1000ULL},
}};

}  // namespace

const std::array<ScaleBandSpec, 15>& annex_e_scale_bands() { return kScaleBands; }

int get_scale_band(std::uint64_t msvs_denom) {
  if (msvs_denom == 0) return 0;
  if (msvs_denom >= 10000000ULL) return 1;
  for (std::size_t i = 1; i < kScaleBands.size(); ++i) {
    const auto& b = kScaleBands[i];
    if (msvs_denom >= b.opt_denom && msvs_denom < *b.min_denom) {
      return b.index;
    }
  }
  return 15;
}

std::vector<int> scale_bands(std::optional<std::uint64_t> minimum_display_scale,
                             std::optional<std::uint64_t> optimum_display_scale) {
  std::vector<int> out;
  if (!optimum_display_scale.has_value() || *optimum_display_scale == 0) {
    return out;
  }
  const std::uint64_t opt = *optimum_display_scale;
  const bool has_min = minimum_display_scale.has_value() && *minimum_display_scale > 0;
  if (has_min && *minimum_display_scale <= opt) {
    return out;
  }

  if (!has_min || *minimum_display_scale > 10000000ULL) {
    out.push_back(1);
  }

  for (std::size_t i = 1; i < kScaleBands.size(); ++i) {
    const auto& b = kScaleBands[i];
    const std::uint64_t hi =
        has_min ? std::min(*minimum_display_scale, *b.min_denom) : *b.min_denom;
    const std::uint64_t lo = std::max(opt, b.opt_denom);
    if (hi > lo) {
      out.push_back(b.index);
    }
  }
  return out;
}

std::vector<int> scale_bands(const SysdbCoverageRecord& record) {
  return scale_bands(record.minimum_display_scale, record.optimum_display_scale);
}

DatasetSelectionResult select_data_coverages(const std::vector<SysdbCoverageRecord>& candidates,
                                             std::uint64_t msvs_denom,
                                             const std::vector<Ring>& viewport_polygon,
                                             const ProjectionFn& projection) {
  using namespace detail;
  DatasetSelectionResult res;
  const int initial_band = get_scale_band(msvs_denom);
  if (initial_band == 0) return res;

  const auto vp_tris = triangulate_polygon_with_holes(viewport_polygon, projection, 1e-18);
  std::vector<ConvexPoly> remaining;
  remaining.reserve(vp_tris.size());
  for (const auto& t : vp_tris) {
    std::vector<Vec2> pts{t.a, t.b, t.c};
    remaining.push_back({std::move(pts), t.box});
  }
  const double initial_area = total_area(remaining);
  if (initial_area <= 1e-18) return res;

  const double area_eps = std::max(1e-15, initial_area * 1e-12);
  const double piece_eps = area_eps * 1e-2;
  res.initial_band = initial_band;

  struct PreparedCandidate {
    std::size_t original_index{0};
    const SysdbCoverageRecord* record{nullptr};
    std::vector<int> bands;
    std::vector<Triangle> tris;
    Box2 box;
    bool selected{false};
  };

  std::vector<PreparedCandidate> prepared;
  prepared.reserve(candidates.size());

  for (std::size_t i = 0; i < candidates.size(); ++i) {
    const auto& rec = candidates[i];
    auto bands = scale_bands(rec);
    if (bands.empty()) continue;

    std::vector<Ring> poly_rings = rec.polygon;
    if (poly_rings.empty()) {
      poly_rings = bounds_to_polygon(rec.bounds);
    }
    if (poly_rings.empty()) continue;

    auto tris = triangulate_polygon_with_holes(poly_rings, projection, piece_eps);
    if (tris.empty()) continue;

    PreparedCandidate pc;
    pc.original_index = i;
    pc.record = &rec;
    pc.bands = std::move(bands);
    pc.box = compute_tris_box(tris);
    pc.tris = std::move(tris);
    prepared.push_back(std::move(pc));
  }

  std::sort(prepared.begin(), prepared.end(),
            [](const PreparedCandidate& a, const PreparedCandidate& b) {
              const auto ka = std::make_tuple(a.record->key, source_rank(a.record->source),
                                              a.original_index);
              const auto kb = std::make_tuple(b.record->key, source_rank(b.record->source),
                                              b.original_index);
              return ka < kb;
            });

  std::set<std::string> seen_keys;
  double rem_area = initial_area;

  for (int band = initial_band; band >= 1 && rem_area > area_eps; --band) {
    for (auto& cand : prepared) {
      if (rem_area <= area_eps) break;
      if (cand.selected) continue;
      if (!std::binary_search(cand.bands.begin(), cand.bands.end(), band)) continue;

      bool any_box_hit = false;
      for (const auto& p : remaining) {
        if (boxes_overlap(p.box, cand.box)) {
          any_box_hit = true;
          break;
        }
      }
      if (!any_box_hit) continue;

      std::vector<ConvexPoly> trial = remaining;
      const double inter = subtract_triangles(trial, cand.tris, piece_eps);
      if (inter > area_eps) {
        remaining = std::move(trial);
        rem_area = total_area(remaining);
        cand.selected = true;
        res.coverages.push_back({*cand.record, band, band < initial_band});
        if (seen_keys.insert(cand.record->key).second) {
          res.dataset_keys.push_back(cand.record->key);
        }
      }
    }
  }

  res.viewport_fully_covered = (rem_area <= area_eps);
  return res;
}

DatasetSelectionResult select_data_coverages(const std::vector<SysdbCoverageRecord>& candidates,
                                             std::uint64_t msvs_denom,
                                             const Bounds& viewport,
                                             const ProjectionFn& projection) {
  return select_data_coverages(candidates, msvs_denom, detail::bounds_to_polygon(viewport),
                               projection);
}

DatasetSelectionResult select_datasets_for_viewport(const SystemDatabase& db,
                                                    const Bounds& viewport,
                                                    std::uint64_t msvs_denom,
                                                    const ProjectionFn& projection) {
  return select_datasets_for_viewport(db, detail::bounds_to_polygon(viewport), msvs_denom,
                                      projection);
}

DatasetSelectionResult select_datasets_for_viewport(const SystemDatabase& db,
                                                    const std::vector<Ring>& viewport_polygon,
                                                    std::uint64_t msvs_denom,
                                                    const ProjectionFn& projection) {
  std::vector<SysdbCoverageRecord> enc_primary;
  for (const auto& rec : db.coverages()) {
    if (rec.product == ProductId::S101 && rec.primary) {
      enc_primary.push_back(rec);
    }
  }
  return select_data_coverages(enc_primary, msvs_denom, viewport_polygon, projection);
}

}  // namespace s100
