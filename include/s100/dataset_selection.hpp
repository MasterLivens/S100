#pragma once

#include "s100/sysdb.hpp"
#include "s100/types.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace s100 {

/** S-98 Ed 2.0.0 Annex E Table 11 scale band specification.
 *  `min_denom` is std::nullopt for Band 1 (1:infinity). Larger denominator = smaller scale. */
struct ScaleBandSpec {
  int index{0};
  std::optional<std::uint64_t> min_denom;
  std::uint64_t opt_denom{0};
};

/** The 15 S-98 Annex E Table 11 scale bands, ordered 1..15. */
const std::array<ScaleBandSpec, 15>& annex_e_scale_bands();

/** S-98 Annex E GetScaleBand(scale) with boundary fix at 1:10,000,000:
 *  - msvs_denom == 0 -> 0 (invalid)
 *  - msvs_denom >= 10,000,000 -> 1
 *  - index 2..15 -> opt_denom <= msvs_denom < min_denom
 *  - 0 < msvs_denom < 2,000 (including <= 1,000) -> 15 */
int get_scale_band(std::uint64_t msvs_denom);

/** S-98 Annex E scaleBands(dataCoverage): returns sorted ascending band indices (1..15)
 *  whose scale interval has positive-width overlap with (min_denom, opt_denom].
 *  Missing/zero opt_denom or inverted (min_denom <= opt_denom) returns empty. */
std::vector<int> scale_bands(std::optional<std::uint64_t> minimum_display_scale,
                             std::optional<std::uint64_t> optimum_display_scale);

/** Convenience overload reading minimum_display_scale and optimum_display_scale from `record`. */
std::vector<int> scale_bands(const SysdbCoverageRecord& record);

/** Optional 2D projection callback from WGS84 (lon, lat) to planar (x=lon, y=lat).
 *  An empty std::function uses the identity projection. */
using ProjectionFn = std::function<Point(Point)>;

/** One selected coverage record with its Annex E band provenance. */
struct SelectedCoverage {
  SysdbCoverageRecord record;
  int matched_band{0};
  bool is_fallback{false};
};

/** Result of S-98 Annex E SelectDataCoverages. */
struct DatasetSelectionResult {
  int initial_band{0};
  bool viewport_fully_covered{false};
  std::vector<SelectedCoverage> coverages;
  std::vector<std::string> dataset_keys;  // deduplicated in first-selected order
};

/** S-98 Annex E SelectDataCoverages over an arbitrary candidate list and rectangular viewport. */
DatasetSelectionResult select_data_coverages(const std::vector<SysdbCoverageRecord>& candidates,
                                             std::uint64_t msvs_denom,
                                             const Bounds& viewport,
                                             const ProjectionFn& projection = {});

/** S-98 Annex E SelectDataCoverages over an arbitrary candidate list and polygon viewport
 *  (first ring exterior, optional subsequent rings interior holes). */
DatasetSelectionResult select_data_coverages(const std::vector<SysdbCoverageRecord>& candidates,
                                             std::uint64_t msvs_denom,
                                             const std::vector<Ring>& viewport_polygon,
                                             const ProjectionFn& projection = {});

/** Read-only SystemDatabase entry point: filters `db.coverages()` to S-101 primary records
 *  and runs `select_data_coverages`. */
DatasetSelectionResult select_datasets_for_viewport(const SystemDatabase& db,
                                                    const Bounds& viewport,
                                                    std::uint64_t msvs_denom,
                                                    const ProjectionFn& projection = {});

/** Read-only SystemDatabase entry point for a polygon viewport (S-101 primary records). */
DatasetSelectionResult select_datasets_for_viewport(const SystemDatabase& db,
                                                    const std::vector<Ring>& viewport_polygon,
                                                    std::uint64_t msvs_denom,
                                                    const ProjectionFn& projection = {});

}  // namespace s100
