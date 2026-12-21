#pragma once

#include "s100/dataset.hpp"
#include "s100/dataset_masks.hpp"
#include "s100/date_dependent.hpp"
#include "s100/drawing_instructions.hpp"
#include "s100/types.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace s100 {

/** S-98 Ed 2.0.0 Annex E same-priority instruction kind tie-breaker rank:
 *  Null(0) < Area(1) < Coverage(2) < Line(3) < Point(4) < Arrow(5) < Text(6). */
int annex_e_instruction_kind_rank(DrawingInstruction::Kind kind);

using GeometryLookupFn = std::function<std::optional<Geometry>(std::uint64_t feature_id)>;

/** Input bundle for one selected dataset passed to `build_chart_render_plan`. */
struct RenderDatasetInput {
  std::string dataset_key;
  DrawingInstructions instructions;
  const Dataset* dataset{nullptr};
  GeometryLookupFn geometry_lookup;
};

/** Options controlling active filtering, plane ranking, and projection in `build_chart_render_plan`. */
struct RenderPlanOptions {
  std::set<std::string> hidden_viewing_groups;
  long view_scale_denom{0};  // <= 0 disables SCAMIN/SCAMAX filtering
  bool ignore_scale_minimum{false};
  const std::map<std::string, int>* pc_planes{nullptr};
  ProjectionFn projection;  // empty = WGS84 identity
  ViewingDateSpec viewing_date{};  // default Disabled (no temporal filtering)
};

/** One surviving active drawing instruction in global S-98 Annex E draw order. */
struct PlannedRenderInstruction {
  std::string dataset_key;
  std::size_t dataset_order_index{0};
  std::size_t instruction_order_index{0};
  DrawingInstruction instruction;
  bool is_point{false};
  bool apply_mask{false};
  std::optional<std::size_t> mask_index;
  std::vector<Point3> visible_points;
};

/** Output of S-98 Ed 2.0.0 Annex E `RenderChartImage` / `RenderInstruction` planning. */
struct ChartRenderPlan {
  std::vector<PlannedRenderInstruction> instructions;
  std::vector<DatasetMask> dataset_masks;

  std::size_t input_instruction_count{0};
  std::size_t filtered_inactive_count{0};
  std::size_t culled_point_count{0};
  std::size_t partially_culled_multipoint_count{0};

  /** Returns the dataset's `CoverageMask` to apply when rendering `item`, or `nullptr` when
   *  `!item.apply_mask` or the bound mask is empty. */
  const CoverageMask* mask_for(const PlannedRenderInstruction& item) const;
};

/** Build a deterministic, globally-sorted, mask-culled & mask-bound S-98 Annex E render plan
 *  across all selected datasets. */
ChartRenderPlan build_chart_render_plan(const std::vector<RenderDatasetInput>& datasets,
                                        const MaskAssignmentResult& masks,
                                        const RenderPlanOptions& options = {});

}  // namespace s100
