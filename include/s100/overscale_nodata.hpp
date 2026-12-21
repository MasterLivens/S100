#pragma once

#include "s100/dataset_selection.hpp"
#include "s100/types.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

/** S-98 §12.4 overscale factor evaluation at ownship (if on screen) or viewport center. */
struct OverscaleFactorInfo {
  bool is_overscale{false};
  double raw_factor{0.0};
  std::string label;        // e.g. "X1.3", "X2", "X1.1" (empty when !is_overscale)
  std::string dataset_key;  // governing coverage's dataset_key (empty if none)
  std::uint64_t opt_denom{0};
  std::uint64_t msvs_denom{0};
  Point sample_point{};
  bool used_ownship{false};
};

/** S-98 §12.4 stage 3.b fallback coverage qualifying for OVERSC01 pattern. */
struct OverscalePatternItem {
  std::string dataset_key;
  std::size_t coverage_index{0};
  std::vector<Ring> rings;
  std::uint64_t max_scale_denom{0};
};

/** S-98 §12.4 chart scale boundary participating coverage (|opt_band_a - opt_band_b| > 3). */
struct ScaleBoundaryItem {
  std::string dataset_key;
  std::size_t coverage_index{0};
  int opt_band{0};
  std::vector<Ring> rings;
};

/** Combined S-98 §12.4–§12.5 overscale, OVERSC01, scale boundary & no-data evaluation result. */
struct OverscaleNoDataResult {
  bool has_no_data{false};
  OverscaleFactorInfo overscale;
  std::vector<OverscalePatternItem> overscale_patterns;
  std::vector<ScaleBoundaryItem> scale_boundaries;
};

/** Format S-98 §12.4 overscale factor label:
 *  - returns "" when msvs_denom == 0 or opt_denom <= msvs_denom
 *  - otherwise rounds (opt_denom / msvs_denom) to 1 decimal place, clamped >= 1.1
 *  - strips ".0" for whole integers (e.g. "X2", "X1.3", "X1.1"). */
std::string format_overscale_label(std::uint64_t opt_denom, std::uint64_t msvs_denom);

/** Evaluate S-98 §12.4–§12.5 indications from an Annex E `DatasetSelectionResult`. */
OverscaleNoDataResult evaluate_overscale_nodata(
    const DatasetSelectionResult& selection,
    const Bounds& viewport,
    std::uint64_t msvs_denom,
    std::optional<Point> ownship_pos = std::nullopt);

}  // namespace s100
