#pragma once

#include "s100/dataset_selection.hpp"
#include "s100/sysdb.hpp"
#include "s100/types.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace s100 {

/** Projected planar polygon footprint with exterior ring (`rings[0]`) and optional interior holes
 *  (`rings[1..]`). Coordinates are already transformed by `ProjectionFn` (WGS84 identity by default). */
struct MaskPolygon {
  std::vector<Ring> rings;
};

/** Obscuring mask represented as a deterministic list of projected `MaskPolygon` footprints whose
 *  geometric union defines the masked region. */
struct CoverageMask {
  std::vector<MaskPolygon> polygons;
  bool empty() const { return polygons.empty(); }
};

/** Per-coverage mask output from S-98 Annex E `AssignMasks`. */
struct AssignedCoverageMask {
  SysdbCoverageRecord record;
  std::size_t original_index{0};
  CoverageMask mask;
};

/** Per-dataset mask output from S-98 Annex E `AssignMasks` (union across all coverages of `dataset_key`). */
struct DatasetMask {
  std::string dataset_key;
  CoverageMask mask;
};

/** Result of S-98 Annex E `AssignMasks`. */
struct MaskAssignmentResult {
  /** Sorted smallest-to-largest scale: (eff_min descending [missing/+inf first], key ascending,
   *  source_rank ascending, original_index ascending). */
  std::vector<AssignedCoverageMask> coverage_masks;
  /** Deterministic first-appearance `dataset_key` order. */
  std::vector<DatasetMask> dataset_masks;

  const DatasetMask* find_dataset_mask(const std::string& dataset_key) const;
};

/** S-98 Ed 2.0.0 Annex E `AssignMasks` over a list of selected coverage records.
 *  Omits the unused Annex E `viewport` parameter and does not clip masks to a viewport. */
MaskAssignmentResult assign_masks(const std::vector<SysdbCoverageRecord>& coverages,
                                  const ProjectionFn& projection = {});

/** S-98 Ed 2.0.0 Annex E `AssignMasks` directly consuming `DatasetSelectionResult`. */
MaskAssignmentResult assign_masks(const DatasetSelectionResult& selection,
                                  const ProjectionFn& projection = {});

/** Exact union point-in-mask query: returns true iff `projected_point` lies inside the solid area
 *  (inside exterior ring and not strictly inside any interior hole) of at least one `MaskPolygon`. */
bool mask_contains_point(const CoverageMask& mask, Point projected_point);

/** Exact planar area of the geometric union of `mask.polygons`, accounting for overlaps and
 *  subtracting interior holes. */
double mask_union_area(const CoverageMask& mask);

}  // namespace s100
