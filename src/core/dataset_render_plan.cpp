#include "s100/dataset_render_plan.hpp"

#include "s100/draw_order.hpp"
#include "s100/scale_filter.hpp"
#include "s100/viewing_group_filter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>

namespace s100 {
namespace {

std::string_view trim_ascii(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) {
    s.remove_prefix(1);
  }
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) {
    s.remove_suffix(1);
  }
  return s;
}

bool parse_finite_double(std::string_view sv, double& out) {
  sv = trim_ascii(sv);
  if (sv.empty()) return false;
  std::string tmp(sv);
  char* end = nullptr;
  const double v = std::strtod(tmp.c_str(), &end);
  if (end != tmp.c_str() + tmp.size() || !std::isfinite(v)) return false;
  out = v;
  return true;
}

enum class AugmentedPointParse { NotPresent, GeographicPoint, NonGeographicOrInvalid };

// Parses "AugmentedPoint:<crs>,<lon>,<lat>", "AugmentedPoint:<crs>,Point:<lon>,<lat>",
// or standalone "Point:<lon>,<lat>" entries in di.augmented.
AugmentedPointParse parse_augmented_point(const std::vector<std::string>& augmented, Point& out_pt) {
  for (const auto& raw : augmented) {
    const std::string_view entry = trim_ascii(raw);
    if (entry.rfind("AugmentedPoint:", 0) == 0) {
      std::string_view rest = trim_ascii(entry.substr(15));
      const auto c1 = rest.find(',');
      if (c1 == std::string_view::npos) return AugmentedPointParse::NonGeographicOrInvalid;
      const std::string_view crs = trim_ascii(rest.substr(0, c1));
      if (crs != "GeographicCRS") return AugmentedPointParse::NonGeographicOrInvalid;

      std::string_view coords = trim_ascii(rest.substr(c1 + 1));
      if (coords.rfind("Point:", 0) == 0) {
        coords = trim_ascii(coords.substr(6));
      }
      const auto c2 = coords.find(',');
      if (c2 == std::string_view::npos) return AugmentedPointParse::NonGeographicOrInvalid;
      double lon = 0.0;
      double lat = 0.0;
      if (!parse_finite_double(coords.substr(0, c2), lon) ||
          !parse_finite_double(coords.substr(c2 + 1), lat)) {
        return AugmentedPointParse::NonGeographicOrInvalid;
      }
      out_pt = Point{lon, lat};
      return AugmentedPointParse::GeographicPoint;
    }
    if (entry.rfind("Point:", 0) == 0) {
      std::string_view coords = trim_ascii(entry.substr(6));
      const auto c1 = coords.find(',');
      if (c1 == std::string_view::npos) return AugmentedPointParse::NonGeographicOrInvalid;
      double lon = 0.0;
      double lat = 0.0;
      if (!parse_finite_double(coords.substr(0, c1), lon) ||
          !parse_finite_double(coords.substr(c1 + 1), lat)) {
        return AugmentedPointParse::NonGeographicOrInvalid;
      }
      out_pt = Point{lon, lat};
      return AugmentedPointParse::GeographicPoint;
    }
  }
  return AugmentedPointParse::NotPresent;
}

Point apply_projection(const ProjectionFn& proj, Point p) {
  return proj ? proj(p) : p;
}

}  // namespace

int annex_e_instruction_kind_rank(DrawingInstruction::Kind kind) {
  switch (kind) {
    case DrawingInstruction::Kind::Null: return 0;
    case DrawingInstruction::Kind::Area: return 1;
    case DrawingInstruction::Kind::Coverage: return 2;
    case DrawingInstruction::Kind::Line: return 3;
    case DrawingInstruction::Kind::Point: return 4;
    case DrawingInstruction::Kind::Arrow: return 5;
    case DrawingInstruction::Kind::Text: return 6;
  }
  return 6;
}

const CoverageMask* ChartRenderPlan::mask_for(const PlannedRenderInstruction& item) const {
  if (!item.apply_mask || !item.mask_index.has_value()) return nullptr;
  const std::size_t idx = *item.mask_index;
  if (idx >= dataset_masks.size()) return nullptr;
  const CoverageMask& m = dataset_masks[idx].mask;
  return m.empty() ? nullptr : &m;
}

ChartRenderPlan build_chart_render_plan(const std::vector<RenderDatasetInput>& datasets,
                                        const MaskAssignmentResult& masks,
                                        const RenderPlanOptions& options) {
  ChartRenderPlan plan;
  plan.dataset_masks = masks.dataset_masks;

  std::unordered_map<std::string, std::size_t> mask_index_by_key;
  mask_index_by_key.reserve(plan.dataset_masks.size());
  for (std::size_t i = 0; i < plan.dataset_masks.size(); ++i) {
    mask_index_by_key.emplace(plan.dataset_masks[i].dataset_key, i);
  }

  for (std::size_t ds_idx = 0; ds_idx < datasets.size(); ++ds_idx) {
    const auto& input = datasets[ds_idx];
    plan.input_instruction_count += input.instructions.size();

    std::optional<std::size_t> mask_idx;
    const CoverageMask* mask_ptr = nullptr;
    if (const auto it = mask_index_by_key.find(input.dataset_key); it != mask_index_by_key.end()) {
      mask_idx = it->second;
      mask_ptr = &plan.dataset_masks[it->second].mask;
    }
    const bool has_non_empty_mask = (mask_ptr != nullptr && !mask_ptr->empty());

    // Index dataset features by feature.id once per dataset when Dataset* is provided.
    std::unordered_map<std::uint64_t, const Geometry*> feature_geom_by_id;
    if (input.dataset != nullptr) {
      feature_geom_by_id.reserve(input.dataset->features.size());
      for (const auto& f : input.dataset->features) {
        feature_geom_by_id.emplace(f.id, &f.geometry);
      }
    }

    const auto culled_date_features =
        collect_culled_date_features(input.instructions, options.viewing_date);

    for (std::size_t instr_idx = 0; instr_idx < input.instructions.size(); ++instr_idx) {
      const auto& di = input.instructions[instr_idx];

      // Active instruction filtering (ViewingGroup + SCAMIN/SCAMAX + S-98 §12.9 Date-Dependent).
      if (!visible_by_viewing_group(di, options.hidden_viewing_groups) ||
          (options.view_scale_denom > 0 &&
           !visible_at_scale(di, options.view_scale_denom, options.ignore_scale_minimum)) ||
          !instruction_visible_at_viewing_date(di, options.viewing_date, culled_date_features)) {
        ++plan.filtered_inactive_count;
        continue;
      }

      PlannedRenderInstruction item;
      item.dataset_key = input.dataset_key;
      item.dataset_order_index = ds_idx;
      item.instruction_order_index = instr_idx;
      item.instruction = di;

      // Step (a): AugmentedPoint takes precedence.
      Point aug_pt{};
      const AugmentedPointParse aug_res = parse_augmented_point(di.augmented, aug_pt);
      if (aug_res == AugmentedPointParse::GeographicPoint) {
        const Point proj_pt = apply_projection(options.projection, aug_pt);
        if (has_non_empty_mask && mask_contains_point(*mask_ptr, proj_pt)) {
          ++plan.culled_point_count;
          continue;
        }
        item.is_point = true;
        item.apply_mask = false;
        item.mask_index = std::nullopt;
        item.visible_points.push_back(Point3{aug_pt.lon, aug_pt.lat, 0.0});
        plan.instructions.push_back(std::move(item));
        continue;
      }
      if (aug_res == AugmentedPointParse::NonGeographicOrInvalid) {
        item.is_point = false;
        item.apply_mask = has_non_empty_mask;
        item.mask_index = has_non_empty_mask ? mask_idx : std::nullopt;
        plan.instructions.push_back(std::move(item));
        continue;
      }

      // Step (b): Resolve geometry via di.geometries -> geometry_lookup -> Dataset*.
      std::vector<const Geometry*> geom_ptrs;
      Geometry looked_up_geom;
      if (!di.geometries.empty()) {
        geom_ptrs.reserve(di.geometries.size());
        for (const auto& g : di.geometries) geom_ptrs.push_back(&g);
      } else if (input.geometry_lookup) {
        if (auto g = input.geometry_lookup(di.feature_id); g.has_value()) {
          looked_up_geom = std::move(*g);
          geom_ptrs.push_back(&looked_up_geom);
        }
      } else if (!feature_geom_by_id.empty()) {
        if (const auto it = feature_geom_by_id.find(di.feature_id); it != feature_geom_by_id.end()) {
          geom_ptrs.push_back(it->second);
        }
      }

      // Step (c): Classify Point / MultiPoint vs non-point.
      bool all_point_like = !geom_ptrs.empty();
      bool is_multipoint_like = (geom_ptrs.size() > 1);
      std::vector<Point3> pts;
      for (const Geometry* g : geom_ptrs) {
        if (g->kind == GeometryKind::Point) {
          pts.push_back(Point3{g->point.lon, g->point.lat, 0.0});
        } else if (g->kind == GeometryKind::MultiPoint) {
          is_multipoint_like = true;
          for (const auto& p3 : g->multipoint) pts.push_back(p3);
        } else {
          all_point_like = false;
          break;
        }
      }

      if (all_point_like && !pts.empty()) {
        if (!is_multipoint_like && pts.size() == 1) {
          const Point proj_pt = apply_projection(options.projection, Point{pts[0].lon, pts[0].lat});
          if (has_non_empty_mask && mask_contains_point(*mask_ptr, proj_pt)) {
            ++plan.culled_point_count;
            continue;
          }
          item.is_point = true;
          item.apply_mask = false;
          item.mask_index = std::nullopt;
          item.visible_points.push_back(pts[0]);
          plan.instructions.push_back(std::move(item));
          continue;
        }

        // MultiPoint (or multiple Point geometries): evaluate each point individually.
        std::vector<Point3> unmasked;
        unmasked.reserve(pts.size());
        for (const auto& p3 : pts) {
          const Point proj_pt = apply_projection(options.projection, Point{p3.lon, p3.lat});
          if (!(has_non_empty_mask && mask_contains_point(*mask_ptr, proj_pt))) {
            unmasked.push_back(p3);
          }
        }
        if (unmasked.empty()) {
          ++plan.culled_point_count;
          continue;
        }
        if (unmasked.size() < pts.size()) {
          ++plan.partially_culled_multipoint_count;
        }
        item.is_point = true;
        item.apply_mask = false;
        item.mask_index = std::nullopt;
        item.visible_points = std::move(unmasked);
        plan.instructions.push_back(std::move(item));
        continue;
      }

      // Non-point or unresolved geometry: never culled; bind dataset mask when non-empty.
      item.is_point = false;
      item.apply_mask = has_non_empty_mask;
      item.mask_index = has_non_empty_mask ? mask_idx : std::nullopt;
      plan.instructions.push_back(std::move(item));
    }
  }

  // Global Annex E sort:
  // (display_plane_rank, drawing_priority, annex_e_instruction_kind_rank, dataset_order_index, instruction_order_index)
  std::sort(plan.instructions.begin(), plan.instructions.end(),
            [&](const PlannedRenderInstruction& a, const PlannedRenderInstruction& b) {
              const auto ka = std::make_tuple(
                  display_plane_rank(a.instruction.display_plane, options.pc_planes),
                  a.instruction.drawing_priority,
                  annex_e_instruction_kind_rank(a.instruction.kind),
                  a.dataset_order_index,
                  a.instruction_order_index);
              const auto kb = std::make_tuple(
                  display_plane_rank(b.instruction.display_plane, options.pc_planes),
                  b.instruction.drawing_priority,
                  annex_e_instruction_kind_rank(b.instruction.kind),
                  b.dataset_order_index,
                  b.instruction_order_index);
              return ka < kb;
            });

  return plan;
}

}  // namespace s100
